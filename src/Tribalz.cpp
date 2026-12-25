// Tribalz - a two-part analog modeling groove synthesizer with a step sequencer, for MPC standalones.
//
//   sequencer (64 steps a part) --+
//   MIDI notes, step keys --------+--> part 1: Voice.h --+
//                                 `--> part 2: Voice.h --+--> metronome --> volume --> soft limit --> out
//
// Who does what:
//   Bank.h      64 patterns, now and as written; the song
//   Voice.h     the sound of one part
//   this file   the clock, the sequencer, recording, every key of the panel, the display and the lamps
//
// One rule keeps the threads apart: everything happens in process(). It compares every parameter with the value it saw last; a
// difference is a hand on the panel, a Q-Link or automation. A key is a press whenever its value changes. While the host's
// thread loads a project or a program (guard_ is odd) nothing is compared. What the engine changes itself goes back to the
// host through a small queue, a few values a block (setValue / tellHost).
//
// SPDX-License-Identifier: MIT
#include "mpc_plugin.h"
#include "gc_preset_report.h"
#include "Bank.h"
#include "Voice.h"
#include <string>

using namespace tb;

namespace {
constexpr float kGateLen[kGates] = {0.25f, 0.5f, 0.75f, 1, 1.5f, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
constexpr int kRollHits[kRolls] = {1, 2, 3, 4, 6, 8};
constexpr float kTimeLen[kTimes] = {0.25f, 1 / 3.0f, 0.5f, 2 / 3.0f, 0.75f, 1, 4 / 3.0f, 1.5f, 2, 2.5f, 3, 4, 5, 6, 7, 8};
constexpr float kLfoBeats[] = {32, 16, 8, 4, 2, 1, 0.75f, 0.5f, 1 / 3.0f, 0.25f, 1 / 6.0f, 0.125f};
constexpr const char* kLfoText[] = {"8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8 D", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"};
constexpr int kLfoRates = 12, kLowNote = 24, kHighNote = 96, kFirstKey = 45;         // the step keys start at A2, like the print: A to C
constexpr int kLive = p_d1;                                                          // parameters from here on are lamps
enum KnobIndex { Porta, Bal, Ofs, Fine, Cut, Res, Eg, Dec, Lev, Drv, Dep, Time };
enum LaneIndex { LPitch, LGate, LAccent, LSlide, LRoll, LChance };
enum Mode { MPattern, MSong, MGlobal, MMidi };
enum Extra { XNone, XSwing, XMove, XWrite, XTrans, XLength };                       // what the dial turns instead of the lit row
// the read-out's text: a parameter, a step, or one of these
enum Say { SPattern, SParam, SStep, SItem, SWords };
constexpr const char* kWords[] = {"", "Written", "Protected", "Copied", "Pasted", "Nothing to paste", "Motion cleared", "Part cleared", "Random part",
                                  "Undone", "Reloaded", "Write: dial, then WRITE", "Rest", "Tie", "Nothing to undo", "Move the part: dial", "Step recording",
                                  "Realtime recording", "The song is empty"};
enum Word { WNone, WWritten, WProtected, WCopied, WPasted, WNoCopy, WNoMotion, WCleared, WRandom, WUndone, WReloaded, WWrite, WRest, WTie, WNoUndo, WMove, WStepRec,
            WLiveRec, WNoSong };
const char* noteName(int n, char* b, size_t size)
{
    static const char* const k[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    std::snprintf(b, size, "%s%d", k[((n % 12) + 12) % 12], n / 12 - 1);
    return b;
}
}  // namespace

class Tribalz : public mpc::Plugin
{
public:
    Tribalz() : mpc::Plugin(makeInfo())
    {
        declare(*this);
        bank_.init(*this);
        for (int i = 0; i < Count; ++i) soundOf_[i] = -1;
        for (int s = 0; s < kSoundCount; ++s) soundOf_[kSound[s]] = s;
        for (int i = 0; i < kFactoryCount; ++i)
        {
            std::vector<float> v;
            for (int q = 0; q < numParams(); ++q) v.push_back(param(q).def);
            for (int s = 0; s < kSoundCount; ++s) v[(size_t)kSound[s]] = param(kSound[s]).toPlain(bank_.now[i].sound[s].load());
            v[p_pattern] = (float)(i + 1);
            addProgram(kFactory[i].name, v);
        }
        for (int s = 0; s < kSoundCount; ++s) setNormalised(kSound[s], bank_.now[0].sound[s].load());
        prepare(44100, 512);
        takeAll();
    }
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Tribalz"; i.vendor = "GreasyCratez"; i.uniqueId = MPC_FOURCC('T', 'r', 'b', 'z');
        i.version = 100; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2;                       // 0.1.0
        return i;
    }

    // ---- the host's thread ------------------------------------------------------------------------------------------------
    void prepare(double sr, int) override
    {
        sr_ = mpc::clamp(sr, 8000.0, 192000.0);
        for (Voice& v : voice_) v.fx.size(sr_);
        fresh_.store(true);
    }
    void reset() override { fresh_.store(true); }
    void saveExtraState(std::vector<uint8_t>& out) override { bank_.save(*this, out); }
    void loadExtraState(const uint8_t* d, size_t n) override { bank_.load(*this, d, n); }
    // Around effSetChunk and effSetProgram (see the entry at the end). A program is a pattern: it changes the pattern and its
    // sound, never the notes you made, the transport or the settings.
    void beginLoad() { guard_.fetch_add(1, std::memory_order_acq_rel); }
    void endLoad(int program)
    {
        if (program >= 0) picked_.store(program, std::memory_order_relaxed);
        else loaded_.store(true, std::memory_order_relaxed);
        guard_.fetch_add(1, std::memory_order_acq_rel);
    }
    void keepSettings() { kept_.resize((size_t)Count); for (int i = 0; i < Count; ++i) kept_[(size_t)i] = getNormalised(i); }
    void giveSettingsBack() { for (int i = 0; i < Count; ++i) if (soundOf_[i] < 0 && i != p_pattern) setNormalised(i, kept_[(size_t)i]); }

    bool formatValue(int i, float v, std::string& out) override
    {
        char b[64] = "";
        const int n = (int)std::lround(v);
        if (i == p_info) { readOut(b, sizeof b); out = b; return true; }
        if (i >= kLive) { out.clear(); return true; }
        if (i == p_pattern) { patternName(n - 1, b, sizeof b); out = b; return true; }
        if (i == p_tempo) { if (n <= 19) out = "MPC"; else { std::snprintf(b, sizeof b, "%d BPM", n); out = b; } return true; }
        if (i == p_dial) { itemText(itemNow_.load(), b, sizeof b); out = b; return true; }
        if (i == p_row) { itemName(item(getInt(p_mode), n - 1), b, sizeof b); out = b; return true; }
        if (i >= p_sf1 && i < p_sf1 + 16) { songText(getInt(p_slane), fromSong(getInt(p_slane), v), b, sizeof b); out = b; return true; }
        for (int p = 0; p < 2; ++p)
        {
            const int q = i - p * kPart;
            if (q >= p_p1_f1 && q < p_p1_f1 + 16) { laneText(getInt(p_p1_lane + p * kPart), v, b, sizeof b); out = b; return true; }
            if (q == p_p1_bal)
            {
                if (n == 0) out = "Center"; else { std::snprintf(b, sizeof b, "OSC%d %d%%", n < 0 ? 1 : 2, 50 + std::abs(n) / 2); out = b; }
                return true;
            }
            if (q == p_p1_ofs) { std::snprintf(b, sizeof b, "%+d st", n); out = n ? b : "0 st"; return true; }
            if (q == p_p1_fine || q == p_p1_eg || q == p_p1_ldep) { std::snprintf(b, sizeof b, n ? "%+d%s%s" : "%d%s%s", n, q == p_p1_fine ? " " : "", kUnit[i]); out = b; return true; }
            if (q == p_p1_dec) { seconds(decaySec(v * 0.01f), b, sizeof b); out = b; return true; }
            if (q == p_p1_att) { seconds(attackSec(v * 0.01f), b, sizeof b); out = b; return true; }
            if (q == p_p1_rel) { seconds(releaseSec(v * 0.01f), b, sizeof b); out = b; return true; }
            if (q == p_p1_time)
            {
                if (getInt(p_p1_fx + p * kPart) == 0) std::snprintf(b, sizeof b, "%s step%s", kTimeText[timeIndex(v * 0.01f)], timeIndex(v * 0.01f) == 5 ? "" : "s");
                else hertz(sweepHz(v * 0.01f), b, sizeof b);
                out = b; return true;
            }
            if (q == p_p1_lrate)
            {
                if (getBool(p_p1_lsync + p * kPart)) out = kLfoText[lfoIndex(v * 0.01f)]; else { hertz(lfoHz(v * 0.01f), b, sizeof b); out = b; }
                return true;
            }
            if (q == p_p1_pan) { if (n == 0) out = "Center"; else { std::snprintf(b, sizeof b, "%s %d", n < 0 ? "Left" : "Right", std::abs(n)); out = b; } return true; }
        }
        if (kUnit[i][0])
        {
            out = param(i).display(v);
            if (kUnit[i][0] != '%') out += " ";
            out += kUnit[i];
            return true;
        }
        return false;
    }

    // ---- the audio thread ---------------------------------------------------------------------------------------------------
    void process(mpc::ProcessContext& c) override
    {
        if (fresh_.exchange(false)) { for (Voice& v : voice_) v.clear(); for (Live& l : live_) l.n = 0; for (long& t : tapLeft_) t = 0; click_ = 0; }
        const unsigned g = guard_.load(std::memory_order_acquire);
        if (!(g & 1))
        {
            if (g != seen_) { seen_ = g; afterLoad(); }
            scan(g);
        }
        transport(c.transport, c.numFrames);
        float* L = c.outputs[0];
        float* R = c.numOutputs > 1 ? c.outputs[1] : nullptr;
        float l[2][32], r[2][32], most = 0;
        const float vol = v_[p_volume] * 0.01f, volTo = vol * vol * 1.5625f, volStep = 1 - std::exp(-1 / (0.01f * (float)sr_));
        int i = 0, m = 0;
        while (i < c.numFrames)
        {
            while (m < c.numMidiEvents && c.midi[m].sampleOffset <= i) midi(c.midi[m++]);
            int n = std::min(16, c.numFrames - i);
            if (m < c.numMidiEvents) n = std::min(n, c.midi[m].sampleOffset - i);
            if (run_) n = std::min(n, untilEvent(n));
            if (run_ && n <= 0) n = 1;
            for (int p = 0; p < 2; ++p)
            {
                Tone t; float cutMod, glide;
                tone(p, n, t, cutMod, glide);
                voice_[p].run(l[p], r[p], n, t, sr_, cutMod, glide);
                if (tapLeft_[p] > 0 && (tapLeft_[p] -= n) <= 0) liveOff(p, tapNote_[p]);
            }
            for (int k = 0; k < n; ++k)
            {
                volNow_ += (volTo - volNow_) * volStep;
                float a = l[0][k] + l[1][k], b = r[0][k] + r[1][k];
                if (click_ > 0) { const float s = 0.35f * sine(clickPh_) * click_; clickPh_ += clickHz_ / (float)sr_; click_ -= 1 / (0.03f * (float)sr_); a += s; b += s; }
                a = roof(a * volNow_); b = roof(b * volNow_);
                if (!(std::fabs(a) < 8) || !(std::fabs(b) < 8)) { a = b = 0; for (Voice& v : voice_) v.clear(); }
                most = std::max(most, std::max(std::fabs(a), std::fabs(b)));
                L[i + k] = a; if (R) R[i + k] = b;
            }
            if (run_) { pos_ += inc_ * n; due(); beatClick(); }
            i += n;
        }
        if (most > 0.97f) peakLeft_ = 0.18f;
        const float dt = (float)(c.numFrames / sr_);
        peakLeft_ -= dt; sayLeft_ -= dt; clock_ += dt; tickLeft_ -= dt; quiet_ -= dt;
        if (settle_ && quiet_ <= 0)                      // a project never opens running: its PLAY, REC and Shift keys go up once the host may be told
        {
            settle_ = false;
            if (!run_) setValue(p_play, 0);
            for (int k : {p_rec, p_shift, p_tkey}) setValue(k, 0);
        }
        if (tickLeft_ <= 0) { tickLeft_ = 0.012f; panel(); }
        tellHost(dt);
    }

private:
    struct Live { uint8_t note[16], vel[16]; int n = 0; };

    // ---- plain numbers from knobs -------------------------------------------------------------------------------------------
    static float decaySec(float x) { return 0.01f * std::pow(1000.0f, x); }
    static float attackSec(float x) { return 0.0007f * std::pow(3000.0f, x); }
    static float releaseSec(float x) { return 0.002f * std::pow(2500.0f, x); }
    static float sweepHz(float x) { return 0.2f * std::pow(25000.0f, x); }
    static float lfoHz(float x) { return 0.05f * std::pow(600.0f, x); }
    static int lfoIndex(float x) { return mpc::clamp((int)std::lround(x * (kLfoRates - 1)), 0, kLfoRates - 1); }
    static int timeIndex(float x) { return mpc::clamp((int)std::lround(x * (kTimes - 1)), 0, kTimes - 1); }
    static float roof(float x) { const float a = std::fabs(x); return a < 0.7f ? x : std::copysign(0.7f + 0.3f * tanhish((a - 0.7f) / 0.3f), x); }
    static void seconds(float s, char* b, size_t n) { if (s < 0.0995f) std::snprintf(b, n, "%.1f ms", (double)s * 1000); else if (s < 0.9995f) std::snprintf(b, n, "%.0f ms", (double)s * 1000); else std::snprintf(b, n, "%.1f s", (double)s); }
    static void hertz(float h, char* b, size_t n) { if (h < 10) std::snprintf(b, n, "%.2f Hz", (double)h); else if (h < 1000) std::snprintf(b, n, "%.0f Hz", (double)h); else std::snprintf(b, n, "%.1f kHz", (double)h * 0.001); }

    // ---- parameters: what a hand changed, and what the engine changes itself ------------------------------------------------
    int iv(int i) const { return (int)std::lround(v_[i]); }
    bool bv(int i) const { return v_[i] >= 0.5f; }
    void takeAll() { for (int i = 0; i < Count; ++i) { norm_[i] = getNormalised(i); v_[i] = param(i).toPlain(norm_[i]); } }
    void setNorm(int i, float n)
    {
        n = mpc::clamp(n, 0.0f, 1.0f);
        if (n == norm_[i]) return;
        setNormalised(i, n);
        norm_[i] = n; v_[i] = param(i).toPlain(n);
        if (!dirty_[i]) { dirty_[i] = true; ++dirtyCount_; }
    }
    void setValue(int i, float plain) { setNorm(i, param(i).toNormalised(plain)); }
    void tellHost(float dt)
    {
        budget_ = std::min(48.0f, budget_ + 300 * dt);                 // at most 300 a second, 8 a block, silent for 2 s after a load
        if (quiet_ > 0 || dirtyCount_ == 0) return;
        for (int seen = 0, sent = 0; seen < Count && sent < 8 && dirtyCount_ > 0 && budget_ >= 1; ++seen)
        {
            tell_ = tell_ + 1 < Count ? tell_ + 1 : 0;
            if (!dirty_[tell_]) continue;
            dirty_[tell_] = false; --dirtyCount_; ++sent; budget_ -= 1;
            notifyHostParameterChanged(tell_);
        }
    }
    void scan(unsigned g)
    {
        int moved[kLive], n = 0;
        for (int i = 0; i < kLive; ++i) { const float x = getNormalised(i); if (x != norm_[i]) { moved[n] = i; seenAt_[n++] = x; } }
        if (n == 0 || guard_.load(std::memory_order_acquire) != g) return;           // a load began in the middle: these are not hands
        for (int k = 0; k < n; ++k)
        {
            const int i = moved[k];
            norm_[i] = seenAt_[k]; v_[i] = param(i).toPlain(seenAt_[k]);
            changed(i);
        }
    }
    void afterLoad()
    {
        const int program = picked_.exchange(-1);
        if (loaded_.exchange(false))
        {
            takeAll();
            halt(true);
            cur_ = iv(p_pattern) - 1; queued_ = -1; extra_ = XNone; copied_ = undoOf_ = -1; quiet_ = 2; settle_ = true;
        }
        if (program >= 0)
        {
            takeAll();
            take(cur_);                                 // the old pattern plays on to its end if the sequencer runs
            choose(program);
        }
        refresh_ = dialStale_ = true;
        tickLeft_ = program >= 0 ? 0 : 0.05f;           // faders and lamps follow in this very block, before the knobs are reported to the MPC
        relen();
    }

    // ---- patterns -----------------------------------------------------------------------------------------------------------
    Pattern& pat() { return bank_.now[cur_]; }
    float soundOf(int pattern, int prm) const { return param(prm).toPlain(bank_.now[pattern].sound[soundOf_[prm]].load(std::memory_order_relaxed)); }
    static double stepBeats(int scale) { return scale == 0 ? 0.25 : scale == 1 ? 0.125 : 1.0 / 3; }
    static int perBar(int scale) { return scale == 2 ? 12 : 16; }
    static int playedSteps(int len, int scale) { const int bars = (len + 15) / 16, spb = perBar(scale); return (bars - 1) * spb + std::min(spb, len - 16 * (bars - 1)); }
    int stepAt(long n, int p) const { const int k = (int)(((n % count_[p]) + count_[p]) % count_[p]); return (k / spb_) * 16 + k % spb_; }
    void relen()
    {
        scale_ = iv(p_scale); spb_ = perBar(scale_);
        for (int p = 0; p < 2; ++p) count_[p] = playedSteps(iv(p_p1_len + p * kPart), scale_);
        const int longest = std::max(count_[0], count_[1]);
        if (longest != longest_) { longest_ = longest; bound_ = (std::floor(std::max(0.0, pos_) / longest_) + 1) * longest_; }
        stepBeats_ = stepBeats(scale_);
        inc_ = bpm_ / 60 / sr_ / stepBeats_;
    }
    void take(int i)                                    // the pattern's sound goes to the knobs
    {
        cur_ = i;
        for (int s = 0; s < kSoundCount; ++s) setNorm(kSound[s], bank_.now[i].sound[s].load(std::memory_order_relaxed));
        touched_[0] = touched_[1] = -1; refresh_ = dialStale_ = true;
        for (auto& h : hot_) for (int& x : h) x = 0;
        relen();
    }
    void choose(int i)                                  // from a key, the dial, a program: at once, or at the end of the pattern
    {
        i = mpc::clamp(i, 0, kPatterns - 1);
        setValue(p_pattern, (float)(i + 1)); setValue(p_bank, (float)(i / 16 + 1));
        if (run_ && pos_ > 0.01 && i != cur_) { queued_ = i; }
        else if (i != cur_ || !run_) { queued_ = -1; take(i); if (run_) again(); }
        else queued_ = -1;
        say(SPattern, 0); dialStale_ = true;
    }
    void keepSound(int i) { pat().sound[soundOf_[i]].store(norm_[i], std::memory_order_relaxed); }
    void setSound(int i, float plain) { setValue(i, plain); keepSound(i); }
    void keepUndo() { undo_.copy(pat()); undoOf_ = cur_; }
    bool locked() { if (!bv(p_protect)) return false; words(WProtected); return true; }

    // ---- the clock ----------------------------------------------------------------------------------------------------------
    double swingAt(long n) const { return (n & 1) ? (v_[p_swing] - 50) * 0.02 : 0; }
    double timeOf(long n) const { return (double)n + swingAt(n); }
    void transport(const mpc::Transport& t, int frames)
    {
        const bool host = t.valid && t.playing, own = iv(p_tempo) > 19, withHost = iv(p_start) == 0;
        const double bpm = own ? v_[p_tempo] : mpc::clamp(t.tempoValid && t.bpm > 1 ? t.bpm : 120.0, 20.0, 300.0);
        bpm_ = bpm; inc_ = bpm_ / 60 / sr_ / stepBeats_;
        if (host != host_)
        {
            host_ = host; follows_ = false;
            if (withHost)
            {
                if (host) { setValue(p_play, 1); start(true); }
                else if (run_) { setValue(p_play, 0); halt(false); }
            }
        }
        const bool lock = run_ && host && !own && t.ppqValid && std::fabs(t.ppqPos) < 1e8;
        if (!lock) { follows_ = false; if (run_ && line_) lineUp(); return; }
        const double want = (t.ppqPos - anchor_) / stepBeats_;
        if (!follows_ || std::fabs(want - pos_) > 0.25 + 2 * inc_ * frames) { follows_ = true; seek(t.ppqPos); }
        else pos_ = want;
    }
    // Finds the place of a song position: in the song, or in a pattern that began at 0
    void seek(double ppq)
    {
        anchor_ = 0; rep_ = 0;
        if (bv(p_song) && songReady())
        {
            double all = 0;
            const int slots = songSlots();
            for (int i = 0; i < slots; ++i) all += slotBeats(i);
            double at = ppq > 0 && all > 0 ? std::fmod(ppq, all) : 0, base = ppq - at;
            if (ppq < 0) base = 0;
            for (int i = 0; i < slots; ++i)
            {
                const double one = slotBeats(i) / bank_.song[i].repeats.load();
                for (int k = 0; k < bank_.song[i].repeats.load(); ++k)
                {
                    if (at < one - 1e-7) { slot_ = i; rep_ = k; anchor_ = base; goto found; }
                    at -= one; base += one;
                }
            }
            slot_ = 0; anchor_ = ppq;
        found:
            sing();
        }
        else if (queued_ >= 0) { const int q = queued_; queued_ = -1; take(q); }
        pos_ = (ppq - anchor_) / stepBeats_;
        lineUp();
    }
    void lineUp()                                       // after a jump: which steps come next
    {
        line_ = false;
        for (int p = 0; p < 2; ++p)
        {
            next_[p] = (long)std::floor(std::max(0.0, pos_));
            while (timeOf(next_[p]) < pos_ - 1e-6) ++next_[p];
            rolls_[p] = 0; skip_[p] = -1;
            if (live_[p].n == 0) voice_[p].gate = false;
            off_[p] = -1;
        }
        bound_ = (std::floor(std::max(0.0, pos_) / longest_ + 1e-9) + 1) * longest_;
        beat_ = (long)std::ceil(beats() - 1e-6) - 1;
        due();
    }
    double beats() const { return anchor_ + pos_ * stepBeats_; }
    void start(bool top)
    {
        run_ = true;
        if (top) { pos_ = 0; anchor_ = 0; }
        if (pos_ <= 0 && bv(p_song) && songReady()) { slot_ = top ? 0 : songFrom(); rep_ = 0; sing(); }
        follows_ = false; line_ = true;                  // transport() lines it up with the MPC, or from where it stands
        relen();
        if (bv(p_rec)) words(WLiveRec);
    }
    void again() { anchor_ += pos_ * stepBeats_; pos_ = 0; lineUp(); }      // step 1, now
    void halt(bool top)
    {
        run_ = false; follows_ = false; restart_ = false;
        for (int p = 0; p < 2; ++p) { if (live_[p].n == 0) voice_[p].gate = false; off_[p] = -1; rolls_[p] = 0; for (int& h : hot_[p]) h = 0; }
        if (top) { pos_ = 0; anchor_ = 0; next_[0] = next_[1] = 0; bound_ = longest_; at_[0] = at_[1] = -1; }
        if (queued_ >= 0) { const int q = queued_; queued_ = -1; take(q); }
    }
    int untilEvent(int n) const
    {
        double t = bound_;
        for (int p = 0; p < 2; ++p)
        {
            t = std::min(t, timeOf(next_[p]));
            if (off_[p] >= 0) t = std::min(t, off_[p]);
            if (rolls_[p] > 0) t = std::min(t, rollAt_[p]);
        }
        const double s = (t - pos_) / inc_;
        return s >= n ? n : std::max(1, (int)std::ceil(s - 1e-6));
    }
    void due()                                          // everything whose time has come, in order
    {
        const double now = pos_ + 1e-7;
        for (int guard = 0; guard < 64; ++guard)
        {
            bool any = false;
            for (int p = 0; p < 2; ++p) if (off_[p] >= 0 && off_[p] <= now) { off_[p] = -1; if (live_[p].n == 0) voice_[p].gate = false; any = true; }
            if (bound_ <= now) { turn(); return due(); }
            for (int p = 0; p < 2; ++p)
            {
                if (rolls_[p] > 0 && rollAt_[p] <= now) { hit(p); any = true; }
                if (timeOf(next_[p]) <= now)
                {
                    if (restart_) { restart_ = false; const double n = (double)next_[p]; anchor_ += n * stepBeats_; pos_ -= n; next_[0] = next_[1] = 0; bound_ = longest_; return due(); }
                    step(p, next_[p]++); any = true;
                }
            }
            if (!any) return;
        }
    }
    void turn()                                         // the end of a pattern
    {
        int go = -1;
        if (bv(p_song) && songReady())
        {
            if (++rep_ >= bank_.song[slot_].repeats.load()) { rep_ = 0; slot_ = (slot_ + 1) % kSong; if (slot_ >= songSlots()) slot_ = 0; go = bank_.song[slot_].pattern.load() - 1; }
        }
        else { go = queued_; queued_ = -1; }
        if (go < 0) { bound_ += longest_; return; }
        const double end = bound_;
        anchor_ += end * stepBeats_; pos_ -= end;
        for (int p = 0; p < 2; ++p) { next_[p] = 0; rolls_[p] = 0; if (off_[p] >= 0) off_[p] = std::max(0.0, off_[p] - end); }
        const double was = stepBeats_;
        if (bv(p_song)) sing(); else { take(go); setValue(p_pattern, (float)(go + 1)); }
        pos_ *= was / stepBeats_;
        bound_ = longest_;
    }
    void beatClick()
    {
        const long b = (long)std::floor(beats() + 1e-7);
        if (b == beat_) return;
        beat_ = b; beatAge_ = clock_;
        const int m = iv(p_metro);
        if (m == 2 || (m == 1 && bv(p_rec))) { click_ = 1; clickPh_ = 0; clickHz_ = b % 4 == 0 ? 1760.0f : 1175.0f; }
    }

    // ---- the song -----------------------------------------------------------------------------------------------------------
    int songSlots() const { int n = 0; while (n < kSong && bank_.song[n].pattern.load(std::memory_order_relaxed) > 0) ++n; return n; }
    bool songReady() const { return bank_.song[0].pattern.load(std::memory_order_relaxed) > 0; }
    int songFrom() const { const int s = iv(p_songpos) - 1; return s < songSlots() ? s : 0; }
    double slotBeats(int i) const
    {
        const int q = bank_.song[i].pattern.load() - 1, sc = (int)std::lround(soundOf(q, p_scale));
        return bank_.song[i].repeats.load() * stepBeats(sc) *
               std::max(playedSteps((int)std::lround(soundOf(q, p_p1_len)), sc), playedSteps((int)std::lround(soundOf(q, p_p2_len)), sc));
    }
    void sing()                                         // the slot's pattern and pitch
    {
        const int q = bank_.song[slot_].pattern.load() - 1;
        if (q >= 0 && q != cur_) take(q);
        setValue(p_pattern, (float)(cur_ + 1));
        songOfs_ = bank_.song[slot_].ofs.load();
    }

    // ---- the sequencer ------------------------------------------------------------------------------------------------------
    void step(int p, long n)
    {
        const int i = stepAt(n, p), o = p * kPart; const Step s = pat().get(p, i);
        at_[p] = i;
        if (bv(p_rec))                                  // a knob moved while recording: its place, on every step for one round
            for (int k = 0; k < kKnobs; ++k) if (hot_[p][k] > 0) { --hot_[p][k]; pat().setMotion(p, k, i, 1 + (int)std::lround(norm_[p_p1_porta + k + o] * 127)); refresh_ = true; }
        if (!s.on) return;
        for (int k = 0; k < kKnobs; ++k) if (const int m = pat().motion(p, k, i)) held_[p][k] = m; else held_[p][k] = 0;
        if (n == skip_[p]) { skip_[p] = -1; return; }   // it was just played by hand
        if (s.chance < 10 && rng_.uni() * 10 >= (float)s.chance) return;
        if (bv(p_p1_mute + o) || live_[p].n > 0) return;
        const float len = kGateLen[s.gate];
        double end = len >= 1 ? timeOf(n + (long)len) + (len - std::floor(len)) : timeOf(n) + len;
        const Step after = pat().get(p, stepAt(n + 1, p));
        if (after.on && after.slide && len >= 0.5f && end < timeOf(n + 1) + 0.05) end = timeOf(n + 1) + 0.05;      // hold on for a slide
        const int note = mpc::clamp(s.note + iv(p_trans) + (bv(p_song) ? songOfs_ : 0), 0, 127);
        const float acc = (float)s.accent * (1 / 15.0f) * v_[p_p1_acc + o] * 0.01f;
        accent_[p] = acc;
        const int hits = kRollHits[s.roll];
        const bool tied = voice_[p].gate && hits == 1;
        slide_[p] = s.slide;
        voice_[p].note((float)note, 0.8f + 0.55f * acc, tied, v_[p_p1_porta + o] < 0.5f && !s.slide);
        if (!tied) strike(p);
        off_[p] = end; rolls_[p] = 0;
        if (hits > 1)
        {
            rollGap_[p] = 1.0 / hits; rolls_[p] = hits - 1; rollAt_[p] = timeOf(n) + rollGap_[p];
            off_[p] = timeOf(n) + rollGap_[p] * std::min(0.7f, len);
        }
    }
    void hit(int p)                                     // the rest of a roll
    {
        --rolls_[p];
        Voice& v = voice_[p]; v.gate = true; v.env = 1; strike(p);
        off_[p] = rollAt_[p] + rollGap_[p] * 0.6; rollAt_[p] += rollGap_[p];
    }
    void strike(int p) { if (bv(p_p1_lkey + p * kPart)) lfo_[p] = 0; }

    // ---- notes played by hand -----------------------------------------------------------------------------------------------
    void midi(const mpc::MidiEvent& e)
    {
        const int ch = e.data[0] & 15, mode = iv(p_keys);
        if (e.isPitchBend() || e.isController())
        {
            for (int p = 0; p < 2; ++p)
            {
                if (mode == 4 && ch != iv(p ? p_ch2 : p_ch1) - 1) continue;
                if (e.isPitchBend()) bend_[p] = (float)e.pitchBend() / 8192.0f;
                else if (e.controller() == 1) wheel_[p] = (float)e.controllerValue() / 127.0f;
                else if (e.isAllNotesOff()) { live_[p].n = 0; voice_[p].gate = false; off_[p] = -1; }
            }
            return;
        }
        const bool on = e.isNoteOn();
        if (!on && !e.isNoteOff()) return;
        const int n = e.note();
        if (mode == 5) { if (on) { setSound(p_trans, (float)mpc::clamp(n - 60, -24, 24)); say(SParam, p_trans); } return; }
        if (mode == 6) { if (on && n >= 36 && n < 36 + kPatterns) choose(n - 36); return; }
        for (int p = 0; p < 2; ++p)
        {
            const bool mine = mode == 0 ? (n >= 60) == (p == 1) : mode == 1 ? p == 0 : mode == 2 ? p == 1 : mode == 3 || ch == iv(p ? p_ch2 : p_ch1) - 1;
            if (!on) liveOff(p, n);                     // wherever it was played, so no note can hang after a change of mode
            else if (mine) { if (tapLeft_[p] > 0) { tapLeft_[p] = 0; liveOff(p, tapNote_[p]); } liveOn(p, n, e.velocity()); }
        }
    }
    void liveOn(int p, int n, int vel)
    {
        Live& l = live_[p]; const int o = p * kPart;
        liveCut(l, n);
        if (l.n == 16) liveCut(l, l.note[0]);
        l.note[l.n] = (uint8_t)n; l.vel[l.n++] = (uint8_t)vel;
        recordOn(p, n, vel);
        off_[p] = -1; rolls_[p] = 0; slide_[p] = false; accent_[p] = 0;
        const bool legato = l.n > 1;
        const float a = v_[p_velo] * 0.01f;
        voice_[p].note((float)n, 0.8f * (1 - a + a * (float)vel * (1.25f / 127)), legato, v_[p_p1_porta + o] < 0.5f || voice_[p].silent());
        if (!legato) strike(p);
    }
    static void liveCut(Live& l, int n) { int k = 0; for (int i = 0; i < l.n; ++i) if (l.note[i] != n) { l.note[k] = l.note[i]; l.vel[k++] = l.vel[i]; } l.n = k; }
    void liveOff(int p, int n)
    {
        Live& l = live_[p]; const int was = l.n;
        liveCut(l, n);
        if (l.n == was) return;
        recordOff(p, n);
        if (l.n > 0) { if ((int)std::lround(voice_[p].goal) == n) voice_[p].note(l.note[l.n - 1], voice_[p].vel, true, v_[p_p1_porta + p * kPart] < 0.5f); }
        else voice_[p].gate = false;
    }
    void tapNote(int p, int n, float sec)               // from a step key or the dial: a touch has no end, so the note is as long as this
    {
        n = mpc::clamp(n, 0, 127);
        if (tapLeft_[p] > 0) { tapLeft_[p] = 0; liveOff(p, tapNote_[p]); }
        tapNote_[p] = n; tapLeft_[p] = (long)(sec * sr_);
        liveOn(p, n, 100);
    }
    static int accentOf(int vel) { return vel <= 100 ? 0 : std::min(15, (vel - 100) * 15 / 24); }
    void recordOn(int p, int n, int vel)
    {
        if (!bv(p_rec) || quietly_) return;
        Step s; s.on = true; s.note = mpc::clamp(n - iv(p_trans), 0, 127); s.accent = accentOf(vel); s.gate = 2;
        if (run_)
        {
            const long k = std::max(0L, (long)std::floor(pos_ + 0.5));
            const int i = stepAt(k, p);
            pat().put(p, i, s);
            if (k >= next_[p]) skip_[p] = k;
            recStep_[p] = i; recNote_[p] = n; recFrom_[p] = pos_;
        }
        else
        {
            pat().put(p, wrap(p, cursor_), s); part_ = p; lastRec_ = wrap(p, cursor_); recLen_ = 1;
            sel_ = lastRec_; say(SStep, 0); advance(p);
        }
        refresh_ = true;
    }
    void recordOff(int p, int n)
    {
        if (recStep_[p] < 0 || recNote_[p] != n) return;
        if (bv(p_rec) && run_)
        {
            Step s = pat().get(p, recStep_[p]); const float len = (float)(pos_ - recFrom_[p]);
            int best = 0;
            for (int g = 0; g < kGates; ++g) if (std::fabs(kGateLen[g] - len) < std::fabs(kGateLen[best] - len)) best = g;
            s.gate = best; pat().put(p, recStep_[p], s); refresh_ = true;
        }
        recStep_[p] = -1;
    }
    int wrap(int p, int i) const { const int len = iv(p_p1_len + p * kPart); return ((i % len) + len) % len; }
    void advance(int p)
    {
        cursor_ = wrap(p, cursor_ + 1);
        while (cursor_ % 16 >= spb_) cursor_ = wrap(p, cursor_ + 1);          // twelve steps to a bar in triplets
        setValue(p_view, (float)(cursor_ / 16 + 1));
    }
    bool stepRec() const { return bv(p_rec) && !run_; }

    // ---- the sound of a part, for the next n samples ------------------------------------------------------------------------
    void tone(int p, int n, Tone& t, float& cutMod, float& glide)
    {
        const int o = p * kPart; float e[kKnobs];
        const int motion = iv(p_p1_mot + o), here = at_[p];
        for (int k = 0; k < kKnobs; ++k)
        {
            e[k] = norm_[p_p1_porta + k + o];
            if (motion == 0 || !run_ || here < 0 || hot_[p][k] > 0) continue;
            if (motion == 2) { if (held_[p][k]) e[k] = (float)(held_[p][k] - 1) * (1 / 127.0f); continue; }
            const int a = pat().motion(p, k, here);
            if (!a) continue;
            int b = pat().motion(p, k, stepAt(next_[p], p)); if (!b) b = a;
            const float f = lim((float)(pos_ - (double)(next_[p] - 1)), 0, 1);
            e[k] = ((float)a - 1 + (float)(b - a) * f) * (1 / 127.0f);
        }
        const float fs = (float)sr_;
        // LFO
        const int to = iv(p_p1_ldest + o), shape = iv(p_p1_lwave + o);
        const float rate = v_[p_p1_lrate + o] * 0.01f, depth = lim(v_[p_p1_ldep + o] * 0.01f + (v_[p_p1_ldep + o] < 0 ? -wheel_[p] : wheel_[p]), -1, 1);
        const float was = lfo_[p];
        if (bv(p_p1_lsync + o))
        {
            const float len = kLfoBeats[lfoIndex(rate)];
            if (run_ && !bv(p_p1_lkey + o)) { const double q = beats() / len; lfo_[p] = (float)(q - std::floor(q)); }
            else lfo_[p] += (float)(bpm_ / 60 / sr_) * (float)n / len;
        }
        else lfo_[p] += lfoHz(rate) * (float)n / fs;
        if (lfo_[p] >= 1) lfo_[p] -= std::floor(lfo_[p]);
        if (lfo_[p] < was || lfo_[p] == 0) dice_[p] = rng_.bi();
        const float x = lfo_[p];
        const float raw = shape == 0 ? naive(2, x) : shape == 1 ? 2 * x - 1 : shape == 2 ? 1 - 2 * x : shape == 3 ? (x < 0.5f ? 1.0f : -1.0f) : dice_[p];
        lfoOut_[p] += (raw - lfoOut_[p]) * (1 - std::exp(-(float)n / (0.0015f * fs)));
        const float m = lfoOut_[p] * depth;

        const float por = e[Porta], tau = std::max(slide_[p] ? 0.022f : 0.0f, 0.5f * por * por);
        glide = tau <= 0 ? 1 : 1 - std::exp(-(float)n / (tau * fs));
        const float off = v_[p_tune] * 0.01f + bend_[p] * v_[p_bend] + (to == 0 ? m * std::fabs(depth) * 12 : 0);
        t.w1 = iv(p_p1_osc1 + o); t.w2 = iv(p_p1_osc2 + o); t.mod = iv(p_p1_mod + o);
        t.hz = 440 * semis(voice_[p].pitch - 69 + off);
        t.ratio = semis(std::round(-12 + 60 * e[Ofs]) + (-50 + 100 * e[Fine]) * 0.01f + (to == 1 ? m * 24 : 0));
        t.bal = lim(e[Bal] + (to == 2 ? 0.5f * m : 0), 0, 1);
        t.cut = e[Cut]; t.res = lim(e[Res] + (to == 4 ? 0.5f * m : 0), 0, 1);
        t.eg = 2 * e[Eg] - 1;
        t.decay = std::exp(-5.0f / (decaySec(e[Dec]) * fs));
        cutMod = (to == 3 ? m * 4 : 0) + accent_[p] * 1.6f * voice_[p].env;
        t.attack = 1 - std::exp(-1.0f / (attackSec(v_[p_p1_att + o] * 0.01f) * fs));
        t.release = 1 - std::exp(-1.0f / (releaseSec(v_[p_p1_rel + o] * 0.01f) * fs));
        t.gain = 0.85f * e[Lev] * e[Lev] * (to == 5 ? 1 - std::fabs(depth) * (0.5f - 0.5f * (depth < 0 ? -lfoOut_[p] : lfoOut_[p])) : 1) * (bv(p_p1_mute + o) && live_[p].n == 0 ? 0.0f : 1.0f);
        t.dist = bv(p_p1_dist + o); t.drive = e[Drv];
        const float pan = lim(v_[p_p1_pan + o] * 0.01f + (to == 6 ? m : 0), -1, 1);
        t.panL = std::sqrt(1 - pan); t.panR = std::sqrt(1 + pan);
        t.depth = e[Dep]; t.chorus = iv(p_p1_fx + o) == 1;
        t.rate = sweepHz(e[Time]);
        t.delay = (float)(kTimeLen[timeIndex(e[Time])] * stepBeats_ * 60 / bpm_ * sr_);
    }

    // ---- hands on the panel ---------------------------------------------------------------------------------------------------
    void changed(int i)
    {
        if (soundOf_[i] >= 0)
        {
            keepSound(i);
            if (i == p_scale || i == p_p1_len || i == p_p2_len) { relen(); if (i == p_scale && run_) { follows_ = false; if (!host_) lineUp(); } refresh_ = true; }
            for (int p = 0; p < 2; ++p)
            {
                const int k = i - p_p1_porta - p * kPart;
                if (k < 0 || k >= kPart) continue;
                touched_[p] = i; part_ = p;
                if (k < kKnobs && bv(p_rec) && run_)
                {
                    if (hot_[p][k] == 0) hot_[p][k] = count_[p];
                    if (iv(p_p1_mot + p * kPart) == 0) setSound(p_p1_mot + p * kPart, 1);
                }
            }
            say(SParam, i);
            dialStale_ = true;
            return;
        }
        if (i >= p_sf1 && i < p_sf1 + 16) return songFader(i - p_sf1);
        if (i >= p_sk1 && i < p_sk1 + 16) { setValue(p_songpos, (float)((iv(p_sview) - 1) * 16 + i - p_sk1 + 1)); if (iv(p_mode) != MSong) setValue(p_mode, MSong); extra_ = XNone; dialStale_ = true; return say(SItem, 0); }
        for (int p = 0; p < 2; ++p)
        {
            const int q = i - p * kPart, o = p * kPart;
            if (q < p_p1_porta || q >= p_p1_porta + kPart) continue;
            part_ = p;
            if (q >= p_p1_s1 && q < p_p1_s1 + 16) return stepKey(p, q - p_p1_s1);
            if (q >= p_p1_f1 && q < p_p1_f1 + 16) return fader(p, q - p_p1_f1);
            const int cyc = q == p_p1_k1 ? p_p1_osc1 : q == p_p1_k2 ? p_p1_osc2 : q == p_p1_km ? p_p1_mod : q == p_p1_kq ? p_p1_mot : q == p_p1_kf ? p_p1_fx : -1;
            if (cyc >= 0)                               // OSC1, OSC2, OSC Mod, Motion Seq, Type Select: the next choice
            {
                const int c = cyc + o;
                setSound(c, (float)((iv(c) + 1) % ((int)param(c).max + 1)));
                touched_[p] = c;
                return say(SParam, c);
            }
            if (q == p_p1_lane) refresh_ = true;
            return say(SParam, i);
        }
        switch (i)
        {
        case p_pattern: choose(iv(i) - 1); break;
        case p_dial: turnDial(); break;
        case p_mode: case p_row: leaveExtra(); dialStale_ = true; say(SItem, 0); break;
        case p_up: case p_down:
            leaveExtra();
            setValue(p_row, (float)((iv(p_row) - 1 + (i == p_up ? 4 : 1)) % 5 + 1));
            dialStale_ = true; say(SItem, 0); break;
        case p_play: if (bv(i)) start(false); else halt(false); break;
        case p_stop: setValue(p_play, 0); if (bv(p_rec)) setValue(p_rec, 0); halt(true); cursor_ = 0; break;
        case p_rec: if (bv(i)) { if (run_) words(WLiveRec); else { words(WStepRec); cursor_ = (iv(p_view) - 1) * 16; sel_ = cursor_; } } break;
        case p_tap: tapKey(); break;
        case p_tkey:
            if (stepRec()) { setValue(p_tkey, 0); tie(); }
            else if (bv(i)) { setValue(p_patset, 0); setValue(p_keyb, 0); setValue(p_shift, 0); extra_ = XTrans; dialStale_ = true; say(SParam, p_trans); }
            else leaveExtra();
            break;
        case p_patset: if (bv(i)) { setValue(p_tkey, 0); setValue(p_keyb, 0); setValue(p_shift, 0); setValue(p_bank, (float)(cur_ / 16 + 1)); } say(SPattern, 0); break;
        case p_keyb: if (bv(i)) { setValue(p_tkey, 0); setValue(p_patset, 0); } break;
        case p_write: writeKey(); break;
        case p_left: case p_right: select(i == p_right ? 1 : -1); break;
        case p_view: refresh_ = true; break;
        case p_sview: case p_slane: refresh_ = true; break;
        case p_song: if (bv(i) && !songReady()) { setValue(i, 0); words(WNoSong); break; } follows_ = false; slot_ = (songFrom() + kSong - 1) % kSong; rep_ = 99; songOfs_ = 0; dialStale_ = true; break;
        case p_songpos: dialStale_ = true; break;
        case p_shift: break;
        default: say(SParam, i); dialStale_ = true; break;
        }
    }
    void leaveExtra() { extra_ = XNone; }
    void select(int d)
    {
        if (bv(p_patset)) return setValue(p_bank, (float)mpc::clamp(iv(p_bank) + d, 1, 4));
        if (bv(p_keyb) || bv(p_tkey)) { setValue(p_octave, (float)mpc::clamp(iv(p_octave) + d, -3, 3)); return say(SParam, p_octave); }
        setValue(p_view, (float)mpc::clamp(iv(p_view) + d, 1, 4)); setValue(p_sview, v_[p_view]);
        if (stepRec()) cursor_ = (iv(p_view) - 1) * 16;
        refresh_ = true;
    }
    void stepKey(int p, int k)
    {
        const int i = (iv(p_view) - 1) * 16 + k;
        if (bv(p_shift)) { setValue(p_shift, 0); return function(p, k); }
        if (bv(p_patset))
        {
            const int q = (iv(p_bank) - 1) * 16 + k;
            if (extra_ == XWrite) { target_ = q; dialStale_ = true; return say(SItem, 0); }
            return choose(q);
        }
        if (bv(p_tkey)) { setSound(p_trans, (float)mpc::clamp(k - 3 + 12 * iv(p_octave), -24, 24)); dialStale_ = true; return say(SParam, p_trans); }
        if (bv(p_keyb)) return tapNote(p, kFirstKey + k + 12 * iv(p_octave), (float)(0.9 * stepBeats_ * 60 / bpm_));
        sel_ = i; dialStale_ = true;
        if (stepRec()) { cursor_ = i; return say(SStep, 0); }
        const int row = iv(p_row) - 1;
        if (iv(p_mode) == MPattern && extra_ == XNone && (row == 2 || row == 3)) return say(SStep, 0);      // Gate Time and Pitch pick a step
        Step s = pat().get(p, i); s.on = !s.on; pat().put(p, i, s);
        say(SStep, 0);
    }
    void tapKey()
    {
        if (stepRec()) { Step s = pat().get(part_, wrap(part_, cursor_)); s.on = false; pat().put(part_, wrap(part_, cursor_), s); refresh_ = true; words(WRest); return advance(part_); }
        if (iv(p_tempo) <= 19) { if (run_) restart_ = true; return; }          // the MPC has the tempo: step 1 on the next step
        const double gap = clock_ - lastTap_; lastTap_ = clock_;
        if (gap < 0.2 || gap > 2.5) { taps_ = 0; return; }
        tapSum_ = taps_ ? tapSum_ * 0.6 + gap * 0.4 : gap; ++taps_;
        setValue(p_tempo, (float)std::lround(mpc::clamp(60 / tapSum_, 20.0, 300.0))); dialStale_ = true; say(SParam, p_tempo);
    }
    void tie()
    {
        if (lastRec_ < 0) return;
        Step s = pat().get(part_, lastRec_); ++recLen_;
        for (int g = 0; g < kGates; ++g) if (kGateLen[g] <= (float)recLen_ + 0.01f) s.gate = g;
        pat().put(part_, lastRec_, s);
        const int c = wrap(part_, cursor_); Step e = pat().get(part_, c); e.on = false; pat().put(part_, c, e);
        refresh_ = true; words(WTie); advance(part_);
    }
    void writeKey()
    {
        if (locked()) return;
        if (extra_ != XWrite) { extra_ = XWrite; target_ = cur_; dialStale_ = true; return words(WWrite); }
        extra_ = XNone; dialStale_ = true;
        bank_.written[target_].copy(pat());
        if (target_ != cur_) { bank_.now[target_].copy(pat()); choose(target_); }
        words(WWritten);
    }
    void function(int p, int k)                         // Shift and a step key: what is printed under the keys
    {
        if (k < 4) { for (int q = 0; q < 2; ++q) setSound(p_p1_len + q * kPart, (float)(16 * (k + 1))); relen(); refresh_ = true; return say(SParam, p_p1_len + p * kPart); }
        if (k < 7) { setSound(p_scale, (float)(k - 4)); relen(); follows_ = false; if (run_ && !host_) lineUp(); return say(SParam, p_scale); }
        if (k == 7) { extra_ = XSwing; dialStale_ = true; return say(SParam, p_swing); }
        if (k == 9) { copy_.copyPart(0, pat(), p); copied_ = 1; for (int s = 0; s < kPart; ++s) copySound_[s] = norm_[p_p1_porta + p * kPart + s]; return words(WCopied); }
        if (locked()) return;
        switch (k)
        {
        case 8: keepUndo(); extra_ = XMove; moved_ = 0; movePart_ = p; dialStale_ = true; return words(WMove);
        case 10: keepUndo(); for (int m = 0; m < kKnobs; ++m) for (int s = 0; s < kSteps; ++s) pat().setMotion(p, m, s, 0); words(WNoMotion); break;
        case 11: keepUndo(); for (int s = 0; s < kSteps; ++s) pat().put(p, s, Step()); for (int m = 0; m < kKnobs; ++m) for (int s = 0; s < kSteps; ++s) pat().setMotion(p, m, s, 0);
            words(WCleared); break;
        case 12:
            if (copied_ < 0) return words(WNoCopy);
            keepUndo(); pat().copyPart(p, copy_, 0);
            for (int s = 0; s < kPart; ++s) { const int i = p_p1_porta + p * kPart + s; if (soundOf_[i] >= 0) { setNorm(i, copySound_[s]); keepSound(i); } }
            relen(); words(WPasted); break;
        case 13: keepUndo(); random(p); words(WRandom); break;
        case 14:
            if (undoOf_ != cur_) return words(WNoUndo);
            spare_.copy(pat()); pat().copy(undo_); undo_.copy(spare_); take(cur_); words(WUndone); break;
        case 15: keepUndo(); pat().copy(bank_.written[cur_]); take(cur_); words(WReloaded); break;
        default: break;
        }
        refresh_ = true;
    }
    void random(int p)
    {
        static const int scale[] = {0, 3, 5, 7, 10, 12, 15};
        const int root = p == 0 ? 36 : 48, len = iv(p_p1_len + p * kPart);
        for (int i = 0; i < len; ++i)
        {
            Step s; const bool strong = i % 4 == 0;
            if (i >= 16 && rng_.uni() < 0.7f) { s = pat().get(p, i - 16); pat().put(p, i, s); continue; }          // later bars mostly repeat the first
            s.on = rng_.uni() < (strong ? 0.8f : i % 2 ? 0.42f : 0.55f);
            s.note = root + (strong && rng_.uni() < 0.6f ? 0 : scale[rng_.next() % 7]);
            s.gate = (int)(rng_.next() % 4); s.accent = rng_.uni() < 0.25f ? 12 : 0; s.slide = rng_.uni() < 0.14f;
            s.roll = rng_.uni() < 0.05f ? 1 + (int)(rng_.next() % 3) : 0;
            pat().put(p, i, s);
        }
    }
    void rotate(int p, int d)
    {
        const int len = iv(p_p1_len + p * kPart); uint32_t s[kSteps]; uint8_t m[kSteps];
        for (int i = 0; i < len; ++i) s[i] = pat().step[p][i].load(std::memory_order_relaxed);
        for (int i = 0; i < len; ++i) pat().step[p][(((i + d) % len) + len) % len].store(s[i], std::memory_order_relaxed);
        for (int k = 0; k < kKnobs; ++k)
        {
            for (int i = 0; i < len; ++i) m[i] = (uint8_t)pat().motion(p, k, i);
            for (int i = 0; i < len; ++i) pat().setMotion(p, k, (((i + d) % len) + len) % len, m[i]);
        }
        refresh_ = true;
    }

    // ---- the faders of the STEPS and SONG pages -------------------------------------------------------------------------------
    static float laneOf(const Pattern& a, int p, int lane, int i)
    {
        const Step s = a.get(p, i);
        switch (lane)
        {
        case LPitch: return lim((float)(s.note - kLowNote) / (kHighNote - kLowNote), 0, 1);
        case LGate: return (float)s.gate / (kGates - 1);
        case LAccent: return (float)s.accent / 15;
        case LSlide: return s.slide ? 1.0f : 0.0f;
        case LRoll: return (float)s.roll / (kRolls - 1);
        case LChance: return (float)(s.chance - 1) / 9;
        default: return (float)a.motion(p, lane - kStepLanes, i) / 128;
        }
    }
    void fader(int p, int k)
    {
        const int lane = iv(p_p1_lane + p * kPart), i = (iv(p_view) - 1) * 16 + k; const float x = v_[p_p1_f1 + p * kPart + k];
        Step s = pat().get(p, i); const int note = s.note;
        switch (lane)
        {
        case LPitch: s.note = kLowNote + (int)std::lround(x * (kHighNote - kLowNote)); break;
        case LGate: s.gate = (int)std::lround(x * (kGates - 1)); break;
        case LAccent: s.accent = (int)std::lround(x * 15); break;
        case LSlide: s.slide = x >= 0.5f; break;
        case LRoll: s.roll = (int)std::lround(x * (kRolls - 1)); break;
        case LChance: s.chance = 1 + (int)std::lround(x * 9); break;
        default:
            pat().setMotion(p, lane - kStepLanes, i, (int)std::lround(x * 128));
            if (x > 0 && iv(p_p1_mot + p * kPart) == 0) setSound(p_p1_mot + p * kPart, 1);
            break;
        }
        pat().put(p, i, s);
        sel_ = i; dialStale_ = true; say(SParam, p_p1_f1 + p * kPart + k);
        if (lane == LPitch && s.note != note && !run_) hear(p, s.note);
    }
    void hear(int p, int note) { quietly_ = true; tapNote(p, note + iv(p_trans), 0.16f); quietly_ = false; }       // a taste of a step's note while stopped
    void laneText(int lane, float x, char* b, size_t n) const
    {
        switch (lane)
        {
        case LPitch: noteName(kLowNote + (int)std::lround(x * (kHighNote - kLowNote)), b, n); break;
        case LGate: std::snprintf(b, n, "%s", kGateText[(int)std::lround(x * (kGates - 1))]); break;
        case LAccent: std::snprintf(b, n, "%d", (int)std::lround(x * 15)); break;
        case LSlide: std::snprintf(b, n, "%s", x >= 0.5f ? "Slide" : "-"); break;
        case LRoll: std::snprintf(b, n, "x%s", kRollText[(int)std::lround(x * (kRolls - 1))]); break;
        case LChance: std::snprintf(b, n, "%d%%", 10 + 10 * (int)std::lround(x * 9)); break;
        default: { const int m = (int)std::lround(x * 128); if (m == 0) std::snprintf(b, n, "-"); else std::snprintf(b, n, "%d", m - 1); }
        }
    }
    static float toSong(const Slot& s, int lane) { return lane == 0 ? s.pattern.load() / 64.0f : lane == 1 ? (s.repeats.load() - 1) / 15.0f : (s.ofs.load() + 24) / 48.0f; }
    static int fromSong(int lane, float x) { return lane == 0 ? (int)std::lround(x * 64) : lane == 1 ? 1 + (int)std::lround(x * 15) : (int)std::lround(x * 48) - 24; }
    void setSlot(int i, int lane, float x)
    {
        Slot& s = bank_.song[i]; const int v = fromSong(lane, x);
        if (lane == 0) s.pattern = (uint8_t)v; else if (lane == 1) s.repeats = (uint8_t)v; else s.ofs = (int8_t)v;
    }
    void songFader(int k)
    {
        const int i = (iv(p_sview) - 1) * 16 + k;
        setSlot(i, iv(p_slane), v_[p_sf1 + k]);
        setValue(p_songpos, (float)(i + 1)); dialStale_ = true; say(SParam, p_sf1 + k);
    }
    static void songText(int lane, int v, char* b, size_t n)
    {
        if (lane == 0) { if (v == 0) std::snprintf(b, n, "End"); else std::snprintf(b, n, "%c.%02d", "AbCd"[(v - 1) / 16], (v - 1) % 16 + 1); }
        else if (lane == 1) std::snprintf(b, n, "x%d", v);
        else std::snprintf(b, n, v ? "%+d" : "%d", v);
    }

    // ---- the dial: it turns the lit row of the lit column, or what a key asked for ----------------------------------------------
    // An item is a parameter, or minus one of these
    enum { INone = -1, IGate = -2, IPitch = -3, ICursor = -4, ISlotPattern = -5, ISlotRepeats = -6, ISlotOfs = -7, IMove = -8, ITarget = -9 };
    static int item(int mode, int row)
    {
        static const int table[4][5] = {{p_pattern, p_tempo, IGate, IPitch, ICursor}, {p_song, p_songpos, ISlotPattern, ISlotRepeats, ISlotOfs},
                                        {p_metro, p_tune, p_start, p_protect, p_follow}, {p_keys, p_ch1, p_ch2, p_velo, p_bend}};
        return table[mpc::clamp(mode, 0, 3)][mpc::clamp(row, 0, 4)];
    }
    int nowItem() const
    {
        switch (extra_) { case XSwing: return p_swing; case XMove: return IMove; case XWrite: return ITarget; case XTrans: return p_trans; default: break; }
        return item(iv(p_mode), iv(p_row) - 1);
    }
    float itemNorm(int it)
    {
        const Step s = pat().get(part_, sel_); const Slot& t = bank_.song[iv(p_songpos) - 1];
        switch (it)
        {
        case IGate: return (float)s.gate / (kGates - 1);
        case IPitch: return laneOf(pat(), part_, LPitch, sel_);
        case ICursor: return (float)cursor_ / 63;
        case ISlotPattern: return toSong(t, 0);
        case ISlotRepeats: return toSong(t, 1);
        case ISlotOfs: return toSong(t, 2);
        case IMove: return (float)(moved_ + 16) / 32;
        case ITarget: return (float)target_ / 63;
        default: return it >= 0 ? norm_[it] : 0;
        }
    }
    void turnDial()
    {
        const int it = nowItem(); const float x = norm_[p_dial];
        Step s = pat().get(part_, sel_);
        const int slot = iv(p_songpos) - 1;
        switch (it)
        {
        case IGate: s.gate = (int)std::lround(x * (kGates - 1)); s.on = true; pat().put(part_, sel_, s); refresh_ = true; break;
        case IPitch:
        {
            const int n = kLowNote + (int)std::lround(x * (kHighNote - kLowNote));
            if (n != s.note && !run_) hear(part_, n);
            s.note = n; s.on = true; pat().put(part_, sel_, s); refresh_ = true; break;
        }
        case ICursor: cursor_ = wrap(part_, (int)std::lround(x * 63)); sel_ = cursor_; setValue(p_view, (float)(cursor_ / 16 + 1)); refresh_ = true; break;
        case ISlotPattern: setSlot(slot, 0, x); refresh_ = true; break;
        case ISlotRepeats: setSlot(slot, 1, x); refresh_ = true; break;
        case ISlotOfs: setSlot(slot, 2, x); refresh_ = true; break;
        case IMove: { const int d = (int)std::lround(x * 32) - 16; rotate(movePart_, d - moved_); moved_ = d; break; }
        case ITarget: target_ = (int)std::lround(x * 63); break;
        default:
            if (it >= 0)
            {
                const float was = v_[it], to = param(it).toPlain(x);
                if (to == was) break;
                setValue(it, to); changed(it); dialStale_ = false;
            }
        }
        say(it == IGate || it == IPitch ? SStep : SItem, 0);
    }
    void itemName(int it, char* b, size_t n) const
    {
        const char* t = it == IGate ? "Gate Time" : it == IPitch ? "Pitch" : it == ICursor ? "Step Rec" : it == ISlotPattern ? "Song Pattern" : it == ISlotRepeats ? "Repeats"
                        : it == ISlotOfs ? "Pitch Ofs" : it == IMove ? "Move" : it == ITarget ? "Write to" : it >= 0 ? param(it).name.c_str() : "";
        std::snprintf(b, n, "%s", t);
    }
    void itemText(int it, char* b, size_t n) const       // from any thread: the shared copies only
    {
        const int s = shownStep_.load(std::memory_order_relaxed), v = shownItem_.load(std::memory_order_relaxed);
        switch (it)
        {
        case IGate: std::snprintf(b, n, "%s", kGateText[Step((uint32_t)s).gate]); break;
        case IPitch: noteName(Step((uint32_t)s).note, b, n); break;
        case ICursor: std::snprintf(b, n, "%d", v + 1); break;
        case ISlotPattern: songText(0, v, b, n); break;
        case ISlotRepeats: songText(1, v, b, n); break;
        case ISlotOfs: songText(2, v, b, n); break;
        case IMove: std::snprintf(b, n, v ? "%+d" : "%d", v); break;
        case ITarget: std::snprintf(b, n, "%c.%02d", "AbCd"[v / 16 & 3], v % 16 + 1); break;
        default:
            if (it >= 0) { std::string t; const float x = get(it); if (!const_cast<Tribalz*>(this)->formatValue(it, x, t)) t = param(it).display(x); std::snprintf(b, n, "%s", t.c_str()); }
        }
    }

    // ---- the read-outs ----------------------------------------------------------------------------------------------------------
    void say(int kind, int a) { sayKind_ = kind; sayWhat_ = a; sayLeft_ = kind == SPattern ? 0 : 2.2f; sayNew_ = true; }
    void words(int w) { say(SWords, w); }
    void patternName(int i, char* b, size_t n) const
    {
        i = mpc::clamp(i, 0, kPatterns - 1);
        std::snprintf(b, n, "%c.%02d %s", "AbCd"[i / 16], i % 16 + 1, i < kFactoryCount ? kFactory[i].name : "Empty");
    }
    void readOut(char* b, size_t n) const                // the text of the small window, on the host's thread
    {
        char t[40], u[40];
        const int said = said_.load(std::memory_order_relaxed), kind = said >> 16, what = said & 0xffff;
        if (kind == SParam && what < Count)
        {
            std::string v; const float x = get(what);
            if (!const_cast<Tribalz*>(this)->formatValue(what, x, v)) v = param(what).display(x);
            const std::string& name = param(what).name;
            for (int p = 0; p < 2; ++p)                 // a fader says what it stands for
                if (what >= p_p1_f1 + p * kPart && what < p_p1_f1 + p * kPart + 16)
                {
                    std::snprintf(b, n, "Step %d %s %s", (getInt(p_view) - 1) * 16 + what - p_p1_f1 - p * kPart + 1, param(p_p1_lane).choices[(size_t)getInt(p_p1_lane + p * kPart)].c_str(), v.c_str());
                    return;
                }
            if (what >= p_sf1 && what < p_sf1 + 16) { std::snprintf(b, n, "Song %d %s %s", (getInt(p_sview) - 1) * 16 + what - p_sf1 + 1, param(p_slane).choices[(size_t)getInt(p_slane)].c_str(), v.c_str()); return; }
            std::snprintf(b, n, "%s  %s", name.c_str(), v.c_str());
        }
        else if (kind == SStep)
        {
            const Step s((uint32_t)shownStep_.load(std::memory_order_relaxed)); const int at = shownAt_.load(std::memory_order_relaxed);
            if (!s.on) std::snprintf(b, n, "P%d Step %d  off", at / 64 + 1, at % 64 + 1);
            else std::snprintf(b, n, "P%d Step %d  %s  gate %s", at / 64 + 1, at % 64 + 1, noteName(s.note, t, sizeof t), kGateText[s.gate]);
        }
        else if (kind == SItem) { const int it = itemNow_.load(); itemName(it, t, sizeof t); itemText(it, u, sizeof u); std::snprintf(b, n, "%s  %s", t, u); }
        else if (kind == SWords) std::snprintf(b, n, "%s", kWords[what]);
        else patternName(shownItem2_.load(std::memory_order_relaxed), b, n);
    }
    static int seg(char c, bool dot = false)
    {
        if (dot) for (int i = 0; kSegDots[i]; ++i) if (kSegDots[i] == c) return (int)std::strlen(kSegChars) + i;
        for (int i = 0; kSegChars[i]; ++i) if (kSegChars[i] == c) return i;
        return 0;
    }
    void digits(char a, char b, char c, bool dot = false) { setValue(p_d1, (float)seg(a, dot)); setValue(p_d2, (float)seg(b)); setValue(p_d3, (float)seg(c)); }
    void number(int v)
    {
        const int a = std::min(999, std::abs(v)); char t[8];
        std::snprintf(t, sizeof t, "%3d", a);
        if (v < 0) t[a >= 10 ? 0 : 1] = '-';
        digits(t[0], t[1], t[2]);
    }
    void patternDigits(int i) { digits("AbCd"[i / 16], (char)('0' + (i % 16 + 1) / 10), (char)('0' + (i % 16 + 1) % 10), true); }
    void noteDigits(int n) { static const char* const k = "CCddEFFGGAAb"; static const char* const s = "010100101010"; digits(k[n % 12], ' ', (char)('0' + mpc::clamp(n / 12 - 1, 0, 9)), s[n % 12] == '1'); }
    void gateDigits(int g)
    {
        static const char* const k[kGates] = {"1-4", "1-2", "3-4", "  1", "15 ", "  2", "  3", "  4", "  6", "  8", " 12", " 16", " 24", " 32", " 48", " 64"};
        digits(k[g][0], k[g][1], k[g][2], g == 4);
    }
    void itemDigits(int it)
    {
        const Step s = pat().get(part_, sel_); const int v = shownItem_.load(std::memory_order_relaxed);
        switch (it)
        {
        case IGate: return gateDigits(s.gate);
        case IPitch: return noteDigits(s.note);
        case ICursor: return digits('S', (char)('0' + (v + 1) / 10), (char)('0' + (v + 1) % 10), true);
        case ISlotPattern: if (v == 0) return digits('E', 'n', 'd'); return patternDigits(v - 1);
        case ITarget: if (blink()) return patternDigits(v); return digits(' ', ' ', ' ');
        default: if (it >= 0) return paramDigits(it); return number(v);
        }
    }
    void paramDigits(int i)
    {
        if (i == p_pattern) return patternDigits(queued_ >= 0 && blink() ? queued_ : cur_);
        if (i == p_tempo) { if (iv(i) <= 19) return digits('S', 'y', 'n'); return number(iv(i)); }
        for (int p = 0; p < 2; ++p)
        {
            const int f = i - p_p1_f1 - p * kPart;
            if (f < 0 || f >= 16) continue;
            const int lane = iv(p_p1_lane + p * kPart), at = (iv(p_view) - 1) * 16 + f; const Step s = pat().get(p, at);
            if (lane == LPitch) return noteDigits(s.note);
            if (lane == LGate) return gateDigits(s.gate);
            if (lane == LSlide) return s.slide ? digits('o', 'n', ' ') : digits('o', 'F', 'F');
            if (lane == LAccent) return number(s.accent);
            if (lane == LRoll) return number(kRollHits[s.roll]);
            if (lane == LChance) return number(s.chance * 10);
            const int m = pat().motion(p, lane - kStepLanes, at);
            if (m == 0) return digits('o', 'F', 'F');
            return number(m - 1);
        }
        const mpc::Param& q = param(i);
        if (q.kind == mpc::Param::Kind::Bool) return bv(i) ? digits('o', 'n', ' ') : digits('o', 'F', 'F');
        if (q.kind == mpc::Param::Kind::Choice) return number(iv(i) + 1);
        if (q.kind == mpc::Param::Kind::Int || q.min < 0) return number(iv(i));
        number((int)std::lround(norm_[i] * 127));       // like the instrument this one is modelled on: 0 to 127
    }
    bool blink() const { return std::fmod(clock_, 0.4) < 0.22; }

    void panel()                                        // about 80 times a second: faders, dial, digits, lamps
    {
        const int it = nowItem(), slot = iv(p_songpos) - 1;
        if (bv(p_follow) && run_ && !bv(p_rec) && at_[0] >= 0 && at_[0] / 16 + 1 != iv(p_view)) { setValue(p_view, (float)(at_[0] / 16 + 1)); refresh_ = true; }
        // shared copies for the text
        const uint32_t st = pat().step[part_][sel_].load(std::memory_order_relaxed);
        int iv2 = 0;
        switch (it)
        {
        case ICursor: iv2 = cursor_; break;
        case ISlotPattern: iv2 = bank_.song[slot].pattern.load(); break;
        case ISlotRepeats: iv2 = bank_.song[slot].repeats.load(); break;
        case ISlotOfs: iv2 = bank_.song[slot].ofs.load(); break;
        case IMove: iv2 = moved_; break;
        case ITarget: iv2 = target_; break;
        default: break;
        }
        bool text = sayNew_ || itemNow_.exchange(it) != it || shownItem_.exchange(iv2) != iv2 || shownStep_.exchange((int)st) != (int)st;
        shownAt_.store(part_ * 64 + sel_);
        text |= shownItem2_.exchange(cur_) != cur_;
        if (refresh_)
        {
            refresh_ = false;
            const int v = (iv(p_view) - 1) * 16, sv = (iv(p_sview) - 1) * 16;
            for (int p = 0; p < 2; ++p) for (int k = 0; k < 16; ++k) setNorm(p_p1_f1 + p * kPart + k, laneOf(pat(), p, iv(p_p1_lane + p * kPart), v + k));
            for (int k = 0; k < 16; ++k) setNorm(p_sf1 + k, toSong(bank_.song[sv + k], iv(p_slane)));
            dialStale_ = true;
        }
        if (dialStale_) { dialStale_ = false; setNorm(p_dial, itemNorm(it)); }

        // the small window falls back to the pattern's name, the digits to the dial's item
        const bool still = sayLeft_ <= 0 && extra_ != XWrite && extra_ != XMove;
        const int said = still ? (stepRec() ? SStep << 16 : SPattern << 16) : (sayKind_ << 16 | sayWhat_);
        if (said_.exchange(said) != said) text = true;
        sayNew_ = false;
        if (text) setValue(p_info, (float)((iv(p_info) + 1) % 1000));
        if (sayLeft_ > 0 && sayKind_ == SParam) paramDigits(sayWhat_);
        else if (stepRec() && extra_ == XNone) digits('S', (char)('0' + (cursor_ + 1) / 10), (char)('0' + (cursor_ + 1) % 10), true);
        else itemDigits(it);

        // lamps
        const int bar = iv(p_view), now = run_ && at_[part_] >= 0 ? at_[part_] / 16 + 1 : 0;
        const int shown = bv(p_patset) ? iv(p_bank) : bar;
        setValue(p_bars, (float)(now * 5 + shown));
        setValue(p_peak, peakLeft_ > 0 ? 1.0f : 0.0f);
        setValue(p_beat, run_ && clock_ - beatAge_ < 0.09 ? 1.0f : 0.0f);
        setValue(p_wlamp, extra_ == XWrite && blink() ? 1.0f : 0.0f);
        for (int p = 0; p < 2; ++p)
        {
            const int o = p * kPart, t = touched_[p];
            setValue(p ? p_p2_orig : p_p1_orig, t >= 0 && std::fabs(norm_[t] - bank_.written[cur_].sound[soundOf_[t]].load(std::memory_order_relaxed)) < 0.006f ? 1.0f : 0.0f);
            for (int k = 0; k < 16; ++k) setValue((p ? p_p2_l1 : p_p1_l1) + k, (float)keyLamp(p, k, (bar - 1) * 16 + k, o));
        }
        const int sv = (iv(p_sview) - 1) * 16, slots = songSlots();
        for (int k = 0; k < 16; ++k)
        {
            const int i = sv + k; int f = i < slots ? 1 : 0;
            if (bv(p_song) && run_ && i == slot_) f = 2; else if (i == slot) f = 3;
            setValue(p_sl1 + k, (float)f);
        }
    }
    int keyLamp(int p, int k, int i, int o)              // 0 dark, 1 lit, 2 playing, 3 soft
    {
        if (bv(p_shift)) return k < 4 ? (iv(p_p1_len + o) == 16 * (k + 1) ? 1 : 3) : k < 7 ? (iv(p_scale) == k - 4 ? 1 : 3) : 3;
        if (bv(p_patset))
        {
            const int q = (iv(p_bank) - 1) * 16 + k;
            if (extra_ == XWrite) return q == target_ && blink() ? 2 : 0;
            return q == cur_ ? 2 : q == queued_ && blink() ? 1 : 0;
        }
        if (bv(p_tkey)) return k - 3 + 12 * iv(p_octave) == iv(p_trans) ? 2 : 0;
        if (bv(p_keyb)) return voice_[p].gate && (int)std::lround(voice_[p].goal) == kFirstKey + k + 12 * iv(p_octave) ? 2 : 0;
        const bool on = pat().get(p, i).on;
        if (run_ && at_[p] == i) return on ? 2 : 3;
        const int row = iv(p_row) - 1;
        const bool pick = stepRec() ? i == cursor_ : p == part_ && i == sel_ && iv(p_mode) == MPattern && extra_ == XNone && (row == 2 || row == 3);
        if (pick && blink()) return on ? 2 : 3;
        return on ? 1 : 0;
    }

    // ---- state --------------------------------------------------------------------------------------------------------------------
    Bank bank_; Pattern undo_, copy_, spare_; Voice voice_[2]; Rng rng_;
    std::vector<float> kept_;                           // host thread
    std::atomic<unsigned> guard_{0}; std::atomic<int> picked_{-1}; std::atomic<bool> loaded_{false}, fresh_{true};
    std::atomic<int> said_{0}, itemNow_{p_pattern}, shownItem_{0}, shownItem2_{0}, shownStep_{0}, shownAt_{0};
    unsigned seen_ = 0;
    int soundOf_[Count]; float norm_[Count] = {}, v_[Count] = {}, seenAt_[kLive] = {}; bool dirty_[Count] = {}; int dirtyCount_ = 0, tell_ = 0;
    float budget_ = 0, quiet_ = 2, copySound_[kPart] = {};
    double sr_ = 44100, bpm_ = 120, inc_ = 0.001, stepBeats_ = 0.25, pos_ = 0, anchor_ = 0, bound_ = 16, clock_ = 0, beatAge_ = -1, lastTap_ = -9, tapSum_ = 0.5;
    bool run_ = false, host_ = false, follows_ = false, restart_ = false, refresh_ = true, dialStale_ = true, sayNew_ = true, quietly_ = false, line_ = false, settle_ = false;
    int scale_ = 0, spb_ = 16, count_[2] = {16, 16}, longest_ = 16, cur_ = 0, queued_ = -1, taps_ = 0;
    long next_[2] = {}, skip_[2] = {-1, -1}, beat_ = -1, tapLeft_[2] = {};
    double off_[2] = {-1, -1}, rollAt_[2] = {}, rollGap_[2] = {}, recFrom_[2] = {}; int rolls_[2] = {}, at_[2] = {-1, -1};
    int hot_[2][kKnobs] = {}, held_[2][kKnobs] = {}, recStep_[2] = {-1, -1}, recNote_[2] = {}, tapNote_[2] = {};
    bool slide_[2] = {}; float accent_[2] = {}, bend_[2] = {}, wheel_[2] = {}, lfo_[2] = {}, lfoOut_[2] = {}, dice_[2] = {};
    Live live_[2];
    int slot_ = 0, rep_ = 0, songOfs_ = 0;
    int extra_ = XNone, target_ = 0, moved_ = 0, movePart_ = 0, part_ = 0, sel_ = 0, cursor_ = 0, lastRec_ = -1, recLen_ = 1, copied_ = -1, undoOf_ = -1, touched_[2] = {-1, -1};
    int sayKind_ = SPattern, sayWhat_ = 0; float sayLeft_ = 0, peakLeft_ = 0, tickLeft_ = 0;
    float volNow_ = 1, click_ = 0, clickPh_ = 0, clickHz_ = 1175;
};

// The house's preset report, with the guard round the two calls in which the host's thread writes many parameters at once.
static VstIntPtr tribalzDispatcher(AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr value, void* ptr, float opt)
{
    typedef gc::PresetReporting<Tribalz> Reporting;
    auto* p = e != nullptr && e->object != nullptr ? static_cast<Tribalz*>(static_cast<mpc::Plugin*>(e->object)) : nullptr;
    const bool program = op == effSetProgram && p != nullptr && value >= 0 && value < p->numPrograms(), chunk = op == effSetChunk && p != nullptr;
    if (program || chunk) p->beginLoad();
    if (program) p->keepSettings();
    const VstIntPtr r = Reporting::dispatcher(e, op, index, value, ptr, opt);
    if (program) p->giveSettingsBack();
    if (program || chunk) p->endLoad(program ? (int)value : -1);
    return r;
}
template <> inline AEffect* gc::PresetReporting<Tribalz>::create(audioMasterCallback host)
{
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    AEffect* e = mpc::detail::createEffect(new PresetReporting<Tribalz>(), host);
    if (e != nullptr) e->dispatcher = &tribalzDispatcher;
    return e;
}
GC_PLUGIN_ENTRY(Tribalz)
