// Sound and behaviour checks for GreasyCratez Tribalz. It runs the real plugin class, not a copy of its loop.
//
//   probe                 all checks (PASS / FAIL lines, exit code = failures);  --part N = only that part
//   probe --level I N     measures every Nth pattern from I (tools/level.py turns that into trims)
//   probe --wav DIR I N   renders the factory patterns, two rounds each
#include "mpc_plugin.h"
#include "../src/gc_preset_report.h"
#undef GC_PLUGIN_ENTRY
#define GC_PLUGIN_ENTRY(x)
#include "../src/Voice.h"
#include "../src/Bank.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#define private public                 // the checks look at the clock and the lamps too
#include "../src/Tribalz.cpp"
#undef private

using mpc::MidiEvent;
typedef std::vector<float> Buf;
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

struct Rig
{
    struct Open : Tribalz { using mpc::Plugin::stateLoadPending_; };
    std::unique_ptr<Open> p{new Open()};
    int block = 128; double sr = 44100, bpm = 120, ppq = 0; bool playing = false; std::function<int()> sizes;
    std::vector<MidiEvent> q; Buf L, R;
    Rig() { p->internalSetSampleRate(sr); p->internalSetBlockSize(512); p->internalResume(); }
    void put(int i, float v) { p->set(i, v); }
    void press(int i) { p->set(i, p->get(i) < 0.5f ? 1.0f : 0.0f); runN(block); }       // a key: any change is a press
    void prog(int i) { p->beginLoad(); p->keepSettings(); p->setProgram(i); p->giveSettingsBack(); p->endLoad(i); runN(block); }
    void on(int n, int v = 100, int ch = 0) { q.push_back(MidiEvent::noteOn(ch, n, v)); }
    void off(int n, int ch = 0) { q.push_back(MidiEvent::noteOff(ch, n)); }
    void run(double sec) { runN((long)(sec * sr)); }
    void beats(double b) { runN((long)std::llround(b * 60 / bpm * sr)); }
    void runN(long n)
    {
        while (n > 0)
        {
            const int k = (int)std::min<long>(n, sizes ? sizes() : block);
            const size_t at = L.size(); L.resize(at + (size_t)k); R.resize(at + (size_t)k);
            float* o[2] = {&L[at], &R[at]};
            mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = k; c.sampleRate = sr;
            c.midi = q.data(); c.numMidiEvents = (int)q.size();
            c.transport.valid = true; c.transport.playing = playing; c.transport.bpm = bpm; c.transport.tempoValid = true; c.transport.ppqValid = true; c.transport.ppqPos = ppq;
            if (p->stateLoadPending_.exchange(false)) p->reset();
            p->process(c);
            if (playing) ppq += k * bpm / 60 / sr;
            q.clear(); n -= k;
        }
    }
    void clear() { L.clear(); R.clear(); }
    std::vector<uint8_t> save() { return p->internalSaveState(); }
    void load(const std::vector<uint8_t>& d) { p->beginLoad(); p->internalLoadState(d.data(), d.size()); p->endLoad(-1); }
    Step at(int part, int i) { return p->pat().get(part, i); }
    int lamp(int part, int k) { return p->getInt((part ? p_p2_l1 : p_p1_l1) + k); }
    std::string text(int i) { std::string s; if (!p->formatValue(i, p->get(i), s)) s = p->param(i).display(p->get(i)); return s; }
    // An empty pattern with a plain click of a sound on part 1
    void bare()
    {
        prog(40);
        for (int o : {0, kPart}) { put(p_p1_cut + o, 100); put(p_p1_res + o, 0); put(p_p1_eg + o, 0); put(p_p1_rel + o, 0); put(p_p1_osc1 + o, 1); put(p_p1_bal + o, -100); put(p_p1_lev + o, 80); }
        run(0.05);
    }
    void steps(int part, std::initializer_list<int> at, int gate = 0) { for (int i : at) { Step s; s.on = true; s.note = 72; s.gate = gate; p->pat().put(part, i, s); } }
};
static double rms(const Buf& b, size_t a = 0, size_t e = (size_t)-1)
{ e = std::min(e, b.size()); double s = 0; for (size_t i = a; i < e; ++i) s += (double)b[i] * b[i]; return std::sqrt(s / std::max<size_t>(1, e - a)); }
static double peak(const Buf& b) { double m = 0; for (float x : b) m = std::max(m, (double)std::fabs(x)); return m; }
static double db(double x) { return 20 * std::log10(std::max(1e-9, x)); }
static bool finite(const Buf& b) { for (float x : b) if (!std::isfinite(x)) return false; return true; }

static std::vector<double> spectrum(const Buf& b, size_t at, size_t n = 32768)      // magnitudes, Blackman-Harris
{
    std::vector<std::complex<double>> a(n);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = 2 * M_PI * i / n, w = 0.35875 - 0.48829 * cos(t) + 0.14128 * cos(2 * t) - 0.01168 * cos(3 * t);
        a[i] = (at + i < b.size() ? b[at + i] : 0) * w;
    }
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const std::complex<double> wl = std::polar(1.0, -2 * M_PI / len);
        for (size_t i = 0; i < n; i += len) { std::complex<double> w = 1; for (size_t k = 0; k < len / 2; ++k, w *= wl) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; } }
    }
    std::vector<double> m(n / 2); for (size_t i = 0; i < n / 2; ++i) m[i] = std::abs(a[i]); return m;
}
static double centroid(const Buf& b, size_t at, size_t n = 8192)
{ auto m = spectrum(b, at, n); double s = 0, t = 0; for (size_t i = 2; i < m.size(); ++i) { s += m[i] * i; t += m[i]; } return t > 0 ? s / t * 44100 / n : 0; }
static double peakHz(const Buf& b, size_t at, double sr = 44100)
{ const size_t n = 32768; auto m = spectrum(b, at, n); size_t k = 2; for (size_t i = 2; i + 1 < m.size(); ++i) if (m[i] > m[k]) k = i;
  const double a = std::log(m[k - 1] + 1e-12), c = std::log(m[k] + 1e-12), d = std::log(m[k + 1] + 1e-12); return (k + 0.5 * (a - d) / (a - 2 * c + d)) * sr / n; }

static void wav(const std::string& path, const Buf& L, const Buf& R)
{
    std::ofstream f(path, std::ios::binary);
    auto w4 = [&](uint32_t v) { f.write((char*)&v, 4); }; auto w2 = [&](uint16_t v) { f.write((char*)&v, 2); };
    const uint32_t n = (uint32_t)L.size() * 4;
    f.write("RIFF", 4); w4(36 + n); f.write("WAVEfmt ", 8); w4(16); w2(1); w2(2); w4(44100); w4(176400); w2(4); w2(16); f.write("data", 4); w4(n);
    for (size_t i = 0; i < L.size(); ++i) { w2((uint16_t)(int16_t)(clampf(L[i], -1, 1) * 32767)); w2((uint16_t)(int16_t)(clampf(R[i], -1, 1) * 32767)); }
}


static std::vector<double> onsets(const Buf& b, double sr, size_t from = 0, size_t silence = 300)          // times at which a sound starts after silence
{
    std::vector<double> t; size_t still = 1000;
    for (size_t i = from; i < b.size(); ++i) { if (std::fabs(b[i]) > 0.004f) { if (still > silence) t.push_back((double)(i - from) / sr); still = 0; } else ++still; }
    return t;
}
static double apart(const std::vector<double>& a, const std::vector<double>& b)       // the worst distance in ms, 999 when the counts differ
{ if (a.size() != b.size()) { std::printf("  (%zu onsets, %zu wanted)\n", a.size(), b.size()); return 999; } double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - b[i])); return m * 1000; }

static int fails = 0, only = 0;
static bool part(int n) { return only == 0 || only == n; }
constexpr int kParts = 13;
static void check(bool ok, const char* fmt, double a = 0, double b = 0)
{ char t[256]; std::snprintf(t, sizeof t, fmt, a, b); std::printf("%s: %s\n", ok ? "PASS" : "FAIL", t); if (!ok) ++fails; }


static double impure(const Buf& b, double f0)          // energy that is on no harmonic of f0, dB under the rest
{
    auto m = spectrum(b, 22050); double good = 0, bad = 0; f0 *= 32768 / 44100.0;
    for (size_t i = 20; i < 13400; ++i) { const double h = i / f0; if (std::fabs(h - std::round(h)) * f0 < 12) good += m[i] * m[i]; else bad += m[i] * m[i]; }
    return 10 * std::log10(bad / good);
}

struct HostCount { int last = -1; long all = 0, early = 0; bool open = false; static HostCount& it() { static HostCount h; return h; } };
static VstIntPtr countingHost(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float)
{ if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) { HostCount::it().last = i; ++HostCount::it().all; if (!HostCount::it().open) ++HostCount::it().early; } return 0; }

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    const int first = argc > 2 ? std::atoi(argv[2]) : 0;
    if (mode == "--state")                                                      // what the panel shows a moment into the first pattern, for the skin's pictures
    {
        Rig r; r.prog(first); r.put(p_p2_lane, 1); r.run(3); r.press(p_play); r.beats(2.03);
        std::printf("{\n");
        for (int i = 0; i < Count; ++i) std::printf(" \"%s\": %.4f, \"%s_text\": \"%s\"%s\n", r.p->param(i).id.c_str(), r.p->get(i), r.p->param(i).id.c_str(), r.text(i).c_str(), i + 1 < Count ? "," : "");
        std::printf("}\n");
        return 0;
    }
    if (mode == "--level")
    {
        for (int i = first; i < kFactoryCount; i += std::atoi(argv[3]))
        {
            Rig r; r.prog(i); r.clear(); r.press(p_play); r.beats(16);
            double best = 0;                                                    // the loudest second
            for (size_t a = 0; a + 44100 < r.L.size(); a += 11025) best = std::max(best, std::sqrt((std::pow(rms(r.L, a, a + 44100), 2) + std::pow(rms(r.R, a, a + 44100), 2)) / 2));
            double each[2];
            for (int k = 0; k < 2; ++k) { Rig m; m.prog(i); m.put(k ? p_p1_mute : p_p2_mute, 1); m.clear(); m.press(p_play); m.beats(16); double top = 0; for (size_t a = 0; a + 8820 < m.L.size(); a += 2205) top = std::max(top, std::sqrt((std::pow(rms(m.L, a, a + 8820), 2) + std::pow(rms(m.R, a, a + 8820), 2)) / 2)); each[k] = db(top); }
            std::printf("%s\t%.2f\t%.3f\t%.2f\t%.2f\t%.0f\t%+.1f\n", kFactory[i].name, db(best), std::max(peak(r.L), peak(r.R)), each[0], each[1], centroid(r.L, 22050, 16384), db(rms(r.L) / rms(r.R)));
        }
        return 0;
    }
    if (mode == "--wav")
    {
        for (int i = std::atoi(argv[3]); i < kFactoryCount; i += std::atoi(argv[4]))
        {
            Rig r; r.prog(i); r.clear(); r.press(p_play); r.beats(16); r.press(p_stop); r.run(1.5);
            char nm[300]; std::snprintf(nm, sizeof nm, "%s/%02d %s.wav", argv[2], i + 1, kFactory[i].name); wav(nm, r.L, r.R);
        }
        return 0;
    }
    if (mode == "--part") only = first;
    if (mode == "--parts") { std::printf("%d\n", kParts); return 0; }

    if (part(1))        // oscillators
    {
        double worst = 0;
        for (int w = 0; w < 3; ++w) for (int n : {33, 57, 69, 93})
        {
            Rig r; r.bare(); r.put(p_p1_osc1, (float)w); r.put(p_keys, 1); r.clear(); r.on(n); r.run(1.3);
            worst = std::max(worst, std::fabs(1200 * std::log2(peakHz(r.L, 16384) / (440.0 * std::pow(2.0, (n - 69) / 12.0)))));
        }
        check(worst < 1.5, "in tune over five octaves and three waves: worst %.2f cents", worst);
        for (int w = 0; w < 3; ++w)
        {
            Rig r; r.bare(); r.put(p_p1_osc1, (float)w); r.put(p_keys, 1); r.clear(); r.on(93); r.run(1.4);
            const double x = impure(r.L, 1760); check(x < -48, "wave %.0f at 1760 Hz: what is out of tune is %.1f dB down", w, x);
        }
        for (int ofs : {7, 19, 31})
        {
            Rig r; r.bare(); r.put(p_keys, 1); r.put(p_p1_bal, 100); r.put(p_p1_mod, 2); r.put(p_p1_osc2, 0); r.put(p_p1_ofs, (float)ofs); r.clear(); r.on(81); r.run(1.4);
            const double x = impure(r.L, 880); check(x < -36, "sync, OSC2 %.0f semitones up: all of it on OSC1's pitch, the rest %.1f dB down", ofs, x);
        }
        Rig g; g.bare(); g.put(p_keys, 1); g.put(p_p1_bal, 100); g.put(p_p1_mod, 1); g.put(p_p1_osc1, 2); g.put(p_p1_osc2, 2); g.put(p_p1_ofs, 7); g.put(p_p1_fine, 0); g.clear(); g.on(69); g.run(1.4);
        const double f = peakHz(g.L, 16384), up = 440 * std::pow(2.0, 7 / 12.0), lo = up - 440, hi = up + 440;
        check(std::min(std::fabs(f - lo), std::fabs(f - hi)) < 2, "ring modulation gives sum and difference: strongest at %.0f Hz (%.0f)", f, lo);
        double low = 99, high = -99;
        for (int ofs : {-12, 0, 12, 24, 36, 48}) { Rig d; d.bare(); d.put(p_keys, 1); d.put(p_p1_bal, 100); d.put(p_p1_mod, 3); d.put(p_p1_osc1, 0); d.put(p_p1_ofs, (float)ofs); d.clear(); d.on(45); d.run(1); const double x = db(rms(d.L, 11025)); low = std::min(low, x); high = std::max(high, x); }
        check(high - low < 9 && low > -40, "Deci sounds at every pitch: %.1f to %.1f dB", low, high);
        // both oscillators on one note must not take each other's bass away
        double thin = 99;
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b)
        {
            auto bass = [&](float bal) { Rig r; r.bare(); r.put(p_keys, 1); r.put(p_p1_osc1, (float)a); r.put(p_p1_osc2, (float)b); r.put(p_p1_fine, 0); r.put(p_p1_ofs, 0); r.put(p_p1_bal, bal); r.clear(); r.on(33); r.run(1.2);
                auto m = spectrum(r.L, 11025); double s = 0; for (int i = 36; i < 46; ++i) s += m[(size_t)i] * m[(size_t)i]; return 10 * std::log10(s); };
            thin = std::min(thin, bass(0) - std::max(bass(-100), bass(100)));
        }
        check(thin > -0.5, "two waves in unison keep their bass: %.1f dB against the stronger one", thin);
    }
    if (part(2))        // filter, envelope, distortion
    {
        auto level = [](float cut, float res, int note) { Rig r; r.bare(); r.put(p_keys, 1); r.put(p_p1_osc1, 2); r.put(p_p1_cut, cut); r.put(p_p1_res, res); r.clear(); r.on(note); r.run(1.0); auto m = spectrum(r.L, 11025); const double k = 440.0 * std::pow(2.0, (note - 69) / 12.0) * 32768 / 44100; double s = 0; for (int i = (int)k - 6; i < k + 6; ++i) s += m[(size_t)i] * m[(size_t)i]; return 10 * std::log10(s); };
        const double slope = level(45, 0, 93) - level(45, 0, 105);                // 453 Hz corner, an octave from 1760 to 3520 Hz
        check(slope > 19 && slope < 25, "the filter falls %.1f dB an octave", slope);
        double worst = 0, quiet = 99;
        for (float c : {30.0f, 45.0f, 60.0f, 75.0f, 90.0f})
        {
            Rig r; r.bare(); r.put(p_keys, 1); r.put(p_p1_osc1, 3); r.put(p_p1_cut, c); r.put(p_p1_res, 100); r.clear(); r.on(57); r.run(1.5);
            worst = std::max(worst, std::fabs(1200 * std::log2(peakHz(r.L, 22050) / (20 * std::exp2(c / 10))))); quiet = std::min(quiet, db(rms(r.L, 22050)));
            std::printf("      cutoff %.0f: %.1f Hz, %.1f dB\n", c, peakHz(r.L, 22050), db(rms(r.L, 22050)));
            if (!finite(r.L) || peak(r.L) > 1.01) check(false, "resonance at cutoff %.0f stays inside the rails", c);
        }
        check(worst < 60 && quiet > -30, "at full Resonance it whistles where Cutoff points: worst %.0f cents, quietest %.1f dB", worst, quiet);
        Rig a, b; for (Rig* r : {&a, &b}) { r->bare(); r->put(p_keys, 1); r->put(p_p1_osc1, 0); r->put(p_p1_cut, 45); r->put(p_p1_dec, 50); }
        a.put(p_p1_eg, 60); b.put(p_p1_eg, -60); a.clear(); b.clear(); a.on(45); b.on(45); a.run(1.5); b.run(1.5);
        check(centroid(a.L, 200, 4096) > 2 * centroid(a.L, 55000, 8192) && centroid(b.L, 200, 4096) < 0.8 * centroid(b.L, 55000, 8192), "EG Int up starts bright (%.0f Hz), down starts dark (%.0f Hz)", centroid(a.L, 200, 4096), centroid(b.L, 200, 4096));
        double lo = 99, hi = -99, dc = 0;
        for (float d : {0.0f, 25.0f, 50.0f, 75.0f, 100.0f}) { Rig r; r.bare(); r.put(p_keys, 1); r.put(p_p1_osc1, 0); r.put(p_p1_cut, 60); r.put(p_p1_dist, 1); r.put(p_p1_drv, d); r.clear(); r.on(45); r.run(1); const double x = db(rms(r.L, 11025)); lo = std::min(lo, x); hi = std::max(hi, x); double s = 0; for (size_t i = 22050; i < 44100; ++i) s += r.L[i]; dc = std::max(dc, std::fabs(s / 22050)); }
        check(hi - lo < 7 && dc < 0.01, "Drive keeps its loudness within %.1f dB, DC %.4f", hi - lo, dc);
        // clicks: a held low sine-like note cut off and on
        Rig c; c.bare(); c.put(p_keys, 1); c.put(p_p1_osc1, 2); c.put(p_p1_cut, 40); c.clear(); c.on(45); c.run(0.4); c.off(45); c.run(0.2);
        double jump = 0; for (size_t i = 1; i < c.L.size(); ++i) jump = std::max(jump, (double)std::fabs(c.L[i] - c.L[i - 1]));
        check(jump < 0.05 * 2 * std::max(0.1, peak(c.L)), "no click at the start or end of a note: largest step %.4f of peak %.2f", jump, peak(c.L));
    }
    if (part(3))        // the clock: sample-tight steps whatever the block size, alone and with the MPC
    {
        std::vector<double> want; for (int i = 0; i < 16; ++i) want.push_back(i * 0.125);
        double worst = 0, sync = 0;
        for (int b : {32, 64, 128, 441, 512, 0}) for (bool host : {false, true})
        {
            Rig r; r.bare(); r.steps(0, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}); if (b) r.block = b; else { static unsigned s = 7; r.sizes = [] { s = s * 1103515245 + 12345; return 32 + (int)(s >> 16) % 480; }; }
            r.clear();
            if (host) { r.playing = true; } else r.put(p_play, 1);
            r.runN(16 * 5512 + 2000);
            auto t = onsets(r.L, r.sr); const double first0 = t.empty() ? 0 : t[0]; if (t.size() > 16) t.resize(16);
            for (double& x : t) x -= first0;
            const double e = apart(t, want); (host ? sync : worst) = std::max(host ? sync : worst, e);
            if (first0 > 0.002) check(false, "the first step sounds at once: %.2f ms", first0 * 1000);
        }
        check(worst < 0.12, "steps by itself at 120 BPM, six block sizes: worst %.3f ms", worst);
        check(sync < 0.12, "steps with the MPC's transport: worst %.3f ms", sync);
        // the MPC starts in the middle of bar 5, loops back, and changes tempo
        Rig r; r.bare(); r.steps(0, {0, 4, 8, 12}); r.clear(); r.ppq = 17.5; r.playing = true; r.beats(2);
        auto t = onsets(r.L, r.sr); check(apart(t, {0.25, 0.75}) < 1.2, "started at 17.5 beats it plays beats 18 and 19: %.2f ms off", apart(t, {0.25, 0.75}));
        r.ppq = 4.25; r.clear(); r.beats(2); t = onsets(r.L, r.sr); check(apart(t, {0.375, 0.875}) < 1.2, "a loop back to 4.25 beats: %.2f ms off", apart(t, {0.375, 0.875}));
        Rig v; v.bare(); v.steps(0, {0, 4, 8, 12}); v.playing = true; v.beats(4); v.bpm = 90; v.clear(); v.beats(4 - 0.01); t = onsets(v.L, v.sr);
        check(t.size() == 4 && std::fabs(t[1] - t[0] - 60 / 90.0) < 0.001, "follows a new tempo: %.4f s a beat", t.size() > 1 ? t[1] - t[0] : 0);
        v.playing = false; v.run(0.1); v.clear(); v.run(1); check(peak(v.L) < 0.002 && !v.p->getBool(p_play), "stops with the MPC, and the PLAY key goes out (%.4f)", peak(v.L));
        Rig h; h.bare(); h.steps(0, {0, 4, 8, 12}); h.put(p_start, 1); h.playing = true; h.clear(); h.beats(2); const double silent = peak(h.L); h.put(p_play, 1); h.beats(0.3); h.clear(); h.ppq = 2.3; h.beats(1);
        check(silent < 0.001 && onsets(h.L, h.sr).size() == 1, "Start by hand: silent until PLAY (%.4f), then on the MPC's beat", silent);
        Rig o; o.bare(); o.steps(0, {0, 4, 8, 12}); o.put(p_tempo, 150); o.put(p_play, 1); o.clear(); o.run(1.55); t = onsets(o.L, o.sr); check(t.size() == 4 && std::fabs(t[1] - t[0] - 0.4) < 0.0005, "its own tempo of 150 BPM: %.4f s a beat", t.size() > 1 ? t[1] - t[0] : 0);
        // paused and resumed
        Rig z; z.bare(); z.steps(0, {0, 4, 8, 12}); z.put(p_play, 1); z.beats(1.5); z.put(p_play, 0); z.run(0.3); z.clear(); z.put(p_play, 1); z.beats(1); t = onsets(z.L, z.sr);
        check(t.size() == 1 && std::fabs(t[0] - 0.25) < 0.004, "PLAY again goes on where it paused: next beat after %.3f s", t.empty() ? -1 : t[0]);
    }
    if (part(4))        // swing, scales, lengths, gates, rolls, chance, slides
    {
        Rig s; s.bare(); s.steps(0, {0, 1, 2, 3}); s.put(p_swing, 66); s.clear(); s.put(p_play, 1); s.beats(1); auto t = onsets(s.L, s.sr);
        check(t.size() == 4 && std::fabs(t[1] - t[0] - 0.165) < 0.0005 && std::fabs(t[2] - t[0] - 0.25) < 0.0005, "swing 66%%: the second 16th after %.1f ms, the third after %.1f", t.size() > 1 ? (t[1] - t[0]) * 1000 : 0, t.size() > 2 ? (t[2] - t[0]) * 1000 : 0);
        Rig u; u.bare(); u.steps(0, {0, 1, 2, 11, 12, 15, 16}); u.put(p_p1_len, 32); u.put(p_p2_len, 32); u.put(p_scale, 2); u.clear(); u.put(p_play, 1); u.beats(5); t = onsets(u.L, u.sr);
        check(t.size() == 5 && std::fabs(t[1] - t[0] - 1 / 6.0) < 0.0005 && std::fabs(t[4] - t[0] - 2) < 0.0005, "triplets: twelve steps a bar, keys 13 to 16 rest (%.0f notes, bar 2 after %.3f s)", (double)t.size(), t.size() > 4 ? t[4] - t[0] : 0);
        Rig w; w.bare(); w.put(p_scale, 1); w.steps(0, {0, 1}); w.clear(); w.put(p_play, 1); w.beats(1); t = onsets(w.L, w.sr); check(t.size() == 2 && std::fabs(t[1] - t[0] - 0.0625) < 0.0005, "1/32 steps: %.2f ms", t.size() > 1 ? 1000 * (t[1] - t[0]) : 0);
        Rig l; l.bare(); l.steps(0, {0}); l.put(p_p1_len, 12); l.clear(); l.put(p_play, 1); l.beats(16); t = onsets(l.L, l.sr);
        check(t.size() == 6 && std::fabs(t[5] - t[0] - 7.5) < 0.001, "a part of 12 steps against 16 keeps its own round: %.0f notes in 4 bars, the last at %.2f s", (double)t.size(), t.empty() ? 0 : t.back() - t[0]);
        auto held = [](int gate) { Rig g; g.bare(); g.steps(0, {0}, gate); g.put(p_p1_len, 64); g.put(p_p2_len, 64); g.clear(); g.put(p_play, 1); g.beats(12); size_t n = 0; for (size_t i = 0; i < g.L.size(); ++i) if (std::fabs(g.L[i]) > 0.01f) n = i; return (double)n / 44100 / 0.125; };
        check(std::fabs(held(0) - 0.25) < 0.1 && std::fabs(held(3) - 1) < 0.1 && std::fabs(held(8) - 6) < 0.1 && std::fabs(held(11) - 16) < 0.1, "gate times: 1/4 lasts %.2f steps, 16 lasts %.2f", held(0), held(11));
        Rig x; x.bare(); Step q; q.on = true; q.note = 72; q.gate = 0; q.roll = 3; x.p->pat().put(0, 0, q); x.clear(); x.put(p_play, 1); x.beats(1); t = onsets(x.L, x.sr, 0, 120);
        check(t.size() == 4 && std::fabs(t[3] - t[0] - 0.09375) < 0.0005, "a roll of four: %.0f hits, the last after %.1f ms", (double)t.size(), t.size() > 3 ? 1000 * (t[3] - t[0]) : 0);
        Rig c; c.bare(); q.roll = 0; q.chance = 5; for (int i = 0; i < 16; ++i) c.p->pat().put(0, i, q); c.clear(); c.put(p_play, 1); c.beats(64); const double share = onsets(c.L, c.sr).size() / 256.0; check(share > 0.4 && share < 0.6, "a chance of 50%% plays %.0f%% of the time", share * 100);
        Rig y; y.bare(); y.put(p_p1_osc1, 2); { Step a; a.on = true; a.note = 45; a.gate = 2; y.p->pat().put(0, 0, a); a.note = 69; a.slide = true; a.gate = 3; y.p->pat().put(0, 1, a); }
        y.clear(); y.put(p_play, 1); y.beats(0.5); double gap = 9; for (size_t i = 5400; i + 200 < 5700; i += 20) gap = std::min(gap, peak(Buf(y.L.begin() + (long)i, y.L.begin() + (long)i + 420)));
        check(gap > 0.05, "a slide ties the two notes together: quietest %.3f", gap);
        Rig m; m.bare(); m.steps(0, {0}); m.steps(1, {4}); m.put(p_p1_mute, 1); m.clear(); m.put(p_play, 1); m.beats(2); t = onsets(m.L, m.sr); check(t.size() == 1 && t[0] > 0.45, "Mute silences one part only: first note at %.3f s", t.empty() ? 0 : t[0]);
    }
    if (part(5))        // patterns and programs
    {
        Rig r; r.bare(); r.steps(0, {0, 4}); r.put(p_pattern, 42); r.runN(256); r.put(p_p1_cut, 100); r.put(p_p1_eg, 0); r.put(p_p1_osc1, 1); r.put(p_p1_bal, -100); r.steps(0, {8, 12}); r.put(p_pattern, 41); r.runN(256);
        r.clear(); r.put(p_play, 1); r.beats(1); r.put(p_pattern, 42); r.beats(1); const int during = r.p->cur_; r.beats(2.01); const int after = r.p->cur_;
        check(during == 40 && after == 41 && r.at(0, 8).on && !r.at(0, 0).on, "a new pattern waits for the end of the one that plays (%.0f, then %.0f)", during + 1, after + 1);
        r.beats(3.9); auto t = onsets(r.L, r.sr); check(t.size() == 4 && std::fabs(t[2] - t[0] - 3) < 0.001, "and comes in on the beat: third note after %.4f s", t.size() > 2 ? t[2] - t[0] : 0);
        Rig e; e.prog(3); check(e.p->cur_ == 3 && std::fabs(e.p->get(p_p1_fine) - 9) < 0.01 && e.at(0, 2).on, "a program brings its pattern (cur %.0f)", e.p->cur_ + 1);
        const float cut0 = e.p->get(p_p1_cut); e.put(p_p1_cut, 77); e.press(p_p1_s1); const bool on = e.at(0, 0).on; e.put(p_volume, 33); e.prog(7); e.prog(3);
        check(on && e.at(0, 0).on && std::fabs(e.p->get(p_p1_cut) - 77) < 0.01 && std::fabs(e.p->get(p_volume) - 33) < 0.01, "an edited pattern keeps its edits when a program comes back: cutoff %.0f, volume %.0f", e.p->get(p_p1_cut), e.p->get(p_volume));
        e.press(p_shift); e.press(p_p1_s16); check(!e.at(0, 0).on && std::fabs(e.p->get(p_p1_cut) - cut0) < 0.01, "Reload Pattern takes them back: cutoff %.1f", e.p->get(p_p1_cut));
        Rig run; run.prog(0); run.put(p_play, 1); run.beats(1); run.prog(9); check(run.p->getBool(p_play) && run.p->run_ && run.p->cur_ == 0, "a program picked while it plays does not stop it (%.0f)", run.p->cur_ + 1); run.beats(15.1); check(run.p->cur_ == 9, "and follows at the end: pattern %.0f", run.p->cur_ + 1);
    }
    if (part(6))        // the saved project
    {
        Rig a; a.prog(5); for (int i : {1, 3, 6}) a.press(p_p1_s1 + i); a.put(p_p2_res, 91); a.put(p_p1_lane, 6 + Cut); a.runN(1024); a.put(p_p1_f1 + 2, 0.7f); a.runN(1024); a.put(p_sf1 + 1, 7 / 64.0f); a.runN(1024); a.put(p_volume, 61);
        a.put(p_pattern, 20); a.runN(512); a.press(p_p2_s5); a.put(p_pattern, 6); a.run(2.5);
        const auto d = a.save(); Rig b; b.load(d); b.run(2.5); const auto d2 = b.save();
        check(b.p->bank_.now[5].same(a.p->bank_.now[5]) && b.p->bank_.now[19].same(a.p->bank_.now[19]) && b.p->bank_.now[19].get(1, 4).on != Rig().p->bank_.now[19].get(1, 4).on && b.p->bank_.song[1].pattern.load() == 7, "edited patterns, motion and the song come back (%.0f bytes)", (double)d.size());
        a.clear(); b.clear(); a.p->rng_ = b.p->rng_ = Rng(); for (Rig* r : {&a, &b}) { r->p->fresh_ = true; r->put(p_play, 1); r->beats(16); }
        double diff = 0; for (size_t i = 0; i + 22050 < a.L.size(); i += 22050) diff = std::max(diff, std::fabs(db(rms(a.L, i, i + 22050)) - db(rms(b.L, i, i + 22050)))); check(diff < 2.5, "and sound the same: beat by beat within %.2f dB", diff);
        Rig e; const size_t fresh = e.save().size(); check(fresh < 9000, "a fresh project is %.0f bytes", (double)fresh);
        for (int i = 0; i < 64; ++i) { Pattern& q = e.p->bank_.now[i]; for (int s = 0; s < 64; ++s) { q.put(0, s, Step(e.p->rng_.next())); for (int k = 0; k < kKnobs; ++k) q.setMotion(1, k, s, 1 + (int)(e.p->rng_.next() % 128)); } e.p->bank_.written[i].copy(q); }
        const auto full = e.save(); Rig f; f.load(full); bool ok = true; for (int i = 0; i < 64; ++i) ok = ok && f.p->bank_.now[i].same(e.p->bank_.now[i]) && f.p->bank_.written[i].same(e.p->bank_.now[i]); check(ok, "64 full patterns, twice, come back too (%.0f kB)", full.size() / 1024.0);
        for (size_t cut : {(size_t)20, d.size() / 2, d.size() - 3}) { Rig g; g.load(std::vector<uint8_t>(d.begin(), d.begin() + (long)cut)); g.put(p_play, 1); g.run(0.3); if (!finite(g.L)) check(false, "a cut project is harmless (%.0f bytes)", (double)cut); }
        auto bad = d; for (size_t i = bad.size() - 600; i < bad.size(); ++i) bad[i] = (uint8_t)e.p->rng_.next(); Rig g; g.load(bad); g.put(p_play, 1); g.run(2); check(finite(g.L) && peak(g.L) <= 1.0, "a damaged project is harmless: peak %.2f", peak(g.L));
        Rig run; run.put(p_play, 1); run.run(1); const auto live = run.save(); Rig back; back.load(live); back.clear(); back.run(2.5); check(peak(back.L) < 0.001 && !back.p->getBool(p_play), "a project saved while it played opens stopped (%.4f)", peak(back.L));
    }
    if (part(7))        // recording
    {
        Rig r; r.bare(); r.press(p_rec); r.on(48, 127); r.runN(3000); r.off(48); r.runN(500); r.press(p_tap); r.on(51); r.runN(2000); r.off(51); r.runN(500); r.press(p_tkey); r.on(55); r.runN(500); r.off(55); r.runN(200);
        check(r.at(0, 0).on && r.at(0, 0).note == 48 && r.at(0, 0).accent == 15 && !r.at(0, 1).on && r.at(0, 2).note == 51 && r.at(0, 2).on && r.at(0, 2).gate == 5 && !r.at(0, 3).on && r.at(0, 4).on && r.at(0, 4).note == 55, "step recording: note, Rest, note, Tie, note (gate %.0f, cursor %.0f)", r.at(0, 2).gate, r.p->cursor_ + 1);
        Rig l; l.bare(); l.put(p_play, 1); l.put(p_rec, 1); l.beats(1.03); l.on(50); l.beats(0.5); l.off(50); l.beats(0.18); l.on(53); l.beats(0.1); l.off(53); l.beats(0.3);
        check(l.at(0, 4).on && l.at(0, 4).note == 50 && l.at(0, 4).gate == 5 && l.at(0, 7).on && l.at(0, 7).note == 53, "realtime recording lands on the nearest step: 5 (gate %.0f) and 8", l.at(0, 4).gate);
        Rig e; e.bare(); e.put(p_keys, 1); e.put(p_play, 1); e.put(p_rec, 1); e.beats(0.97); e.clear(); e.on(72); e.beats(0.02); e.off(72); e.beats(0.3); check(onsets(e.L, e.sr).size() == 1 && e.at(0, 4).on, "a note played just early is not heard twice (%.0f)", (double)onsets(e.L, e.sr).size());
        Rig m; m.bare(); m.steps(0, {0}, 11); m.put(p_play, 1); m.put(p_rec, 1); m.beats(0.5); for (int i = 0; i < 20; ++i) { m.put(p_p1_cut, 20 + 4.0f * i); m.beats(0.1); } m.beats(5); m.put(p_rec, 0); m.beats(0.5);
        int lanes = 0; for (int i = 0; i < 16; ++i) lanes += m.p->pat().motion(0, Cut, i) > 0; check(lanes == 16 && m.p->getInt(p_p1_mot) == 1, "a knob turned while recording fills its motion lane: %.0f steps, Motion Seq %.0f", lanes, m.p->getInt(p_p1_mot));
        m.put(p_p1_osc1, 0); m.clear(); m.put(p_stop, 1); m.runN(200); m.put(p_play, 1); m.beats(4); check(centroid(m.L, 26000, 4096) < 0.6 * centroid(m.L, 70000, 4096) || centroid(m.L, 26000, 4096) > 1.6 * centroid(m.L, 70000, 4096), "and plays back: %.0f Hz early, %.0f Hz late", centroid(m.L, 26000, 4096), centroid(m.L, 70000, 4096));
        Rig t; t.bare(); t.put(p_p1_mot, 2); t.steps(0, {0, 8}, 10); t.p->pat().setMotion(0, Cut, 0, 40); t.p->pat().setMotion(0, Cut, 3, 128); t.put(p_play, 1); t.beats(1); Tone tone; float cm, gl; t.p->tone(0, 16, tone, cm, gl); const float a = tone.cut; t.beats(1.2); t.p->tone(0, 16, tone, cm, gl); check(std::fabs(a - 39 / 127.0f) < 0.01f && std::fabs(tone.cut - 1) < 0.01f, "Trig Hold takes the value where a note starts and holds it: %.2f, then the knob's %.2f", a, tone.cut);
    }
    if (part(8))        // the panel
    {
        Rig r; r.bare(); r.press(p_p1_s3); r.run(0.03); check(r.at(0, 2).on && r.lamp(0, 2) == 1, "a step key switches its step on and lights (%.0f)", r.lamp(0, 2)); r.press(p_p1_s3); r.run(0.03); check(!r.at(0, 2).on && r.lamp(0, 2) == 0, "and off (%.0f)", r.lamp(0, 2));
        r.press(p_right); r.press(p_p2_s1); check(r.p->getInt(p_view) == 2 && r.at(1, 16).on, "Select shows bar %.0f", r.p->getInt(p_view)); r.press(p_left);
        r.press(p_shift); r.press(p_p1_s2); check(r.p->getInt(p_p1_len) == 32 && r.p->getInt(p_p2_len) == 32 && !r.p->getBool(p_shift), "Shift + 2: both parts %.0f steps, Shift goes out", r.p->getInt(p_p1_len));
        r.press(p_shift); r.press(p_p1_s7); check(r.p->getInt(p_scale) == 2, "Shift + 7: triplets (%.0f)", r.p->getInt(p_scale)); r.put(p_scale, 0); r.runN(200);
        r.press(p_shift); r.press(p_p1_s8); r.put(p_dial, 0.4f); r.runN(200); check(r.p->getInt(p_swing) == 60, "Shift + 8: the dial turns swing (%.0f)", r.p->getInt(p_swing));
        r.steps(0, {0, 5}); r.press(p_shift); r.press(p_p1_s9); r.put(p_dial, 18 / 32.0f); r.runN(200); check(r.at(0, 2).on && r.at(0, 7).on && !r.at(0, 0).on, "Shift + 9: the dial moves the part"); 
        r.press(p_shift); r.press(p_p1_s10); r.press(p_shift); r.press(p_p2_s13); check(r.at(1, 2).on && r.at(1, 7).on && !r.at(1, 16).on, "copy part 1, paste into part 2");
        r.press(p_shift); r.press(p_p2_s15); check(!r.at(1, 2).on && r.at(1, 16).on, "Undo"); r.press(p_shift); r.press(p_p2_s12); check(!r.at(1, 16).on, "Clear Part");
        r.press(p_shift); r.press(p_p1_s14); int n = 0; for (int i = 0; i < 32; ++i) n += r.at(0, i).on; check(n > 8, "Random part: %.0f notes", n);
        r.put(p_mode, 0); r.put(p_row, 4); r.runN(200); r.press(p_p1_s6); const bool was = r.at(0, 5).on; r.put(p_dial, (60 - 24) / 72.0f); r.runN(200); check(r.at(0, 5).on && r.at(0, 5).note == 60, "Pitch row: a key picks the step, the dial sets %.0f (it was %.0f)", r.at(0, 5).note, was);
        r.put(p_row, 3); r.runN(200); r.put(p_dial, 1.0f); r.runN(200); check(r.at(0, 5).gate == 15, "Gate row: the dial sets gate %.0f", r.at(0, 5).gate);
        r.press(p_down); r.press(p_down); r.press(p_down); check(r.p->getInt(p_row) == 1, "Row keys go round: %.0f", r.p->getInt(p_row));
        r.press(p_write); r.put(p_dial, 50 / 63.0f); r.runN(200); r.press(p_write); check(r.p->cur_ == 50 && r.p->bank_.now[50].get(0, 5).note == 60 && r.p->getInt(p_pattern) == 51, "WRITE to another place goes there: pattern %.0f", r.p->cur_ + 1);
        r.put(p_protect, 1); r.runN(200); r.press(p_shift); r.press(p_p1_s12); r.run(0.03); check(r.at(0, 5).on && r.text(p_info) == "Protected", "Protect stops Clear Part"); r.put(p_protect, 0); r.runN(200);
        r.press(p_patset); r.press(p_p1_s5); check(r.p->cur_ == 52, "Pattern Set: key 5 in bank d is pattern %.0f", r.p->cur_ + 1); r.press(p_left); r.press(p_p1_s1); check(r.p->cur_ == 32, "Select changes the bank: %.0f", r.p->cur_ + 1); r.press(p_patset);
        r.press(p_keyb); r.clear(); r.press(p_p1_s4); r.runN(2000); r.run(0.03); check(std::lround(r.p->voice_[0].goal) == 48 && r.lamp(0, 3) == 2, "Keyboard: key 4 plays C (note %.0f), its lamp %.0f", r.p->voice_[0].goal, r.lamp(0, 3)); r.run(1); check(!r.p->voice_[0].gate, "and ends by itself"); r.press(p_keyb);
        r.press(p_tkey); r.press(p_p1_s6); check(r.p->getInt(p_trans) == 2, "Transpose: key 6 is %.0f semitones", r.p->getInt(p_trans)); r.press(p_p1_s4); r.press(p_tkey);
        r.press(p_p1_k1); check(r.p->getInt(p_p1_osc1) == 1, "OSC1 goes to the next wave (%.0f)", r.p->getInt(p_p1_osc1));
        r.put(p_p1_lane, 0); r.run(0.05); r.put(p_p1_f1, 0.5f); r.run(0.05); check(r.at(0, 0).note == 60 && r.text(p_p1_f1) == "C4", "a pitch fader: note %.0f", r.at(0, 0).note);
        r.put(p_p1_cut, 63); r.run(0.05); check(r.text(p_info) == "P1 Cutoff  63%", "the read-out names what you turn"); std::printf("      \"%s\", then \"", r.text(p_info).c_str()); r.run(2.5); std::printf("%s\"\n", r.text(p_info).c_str());
        const std::string digits = std::string() + kSegChars[r.p->getInt(p_d2)] + kSegChars[r.p->getInt(p_d3)]; check(digits == "01" || digits == "10", "the digits fall back to the pattern");
        size_t longest = 0; std::string which; for (int i = 0; i < Count; ++i) for (float x = 0; x <= 1.0f; x += 0.01f) { const float v = r.p->param(i).toPlain(x); std::string s; if (!r.p->formatValue(i, v, s)) s = r.p->param(i).display(v); if (s.size() > longest) { longest = s.size(); which = s; } } check(longest <= 32, "value texts fit the host's 32 letters: longest %.0f", (double)longest); std::printf("      \"%s\"\n", which.c_str());
    }
    if (part(9))        // notes from outside
    {
        auto plays = [](int keys, int note, int ch) { Rig r; r.bare(); r.put(p_keys, (float)keys); r.runN(200); r.on(note, 100, ch); r.runN(400); return (r.p->voice_[0].gate ? 1 : 0) + (r.p->voice_[1].gate ? 2 : 0); };
        check(plays(0, 50, 0) == 1 && plays(0, 60, 0) == 2 && plays(1, 70, 0) == 1 && plays(2, 40, 0) == 2 && plays(3, 60, 0) == 3 && plays(4, 60, 0) == 1 && plays(4, 60, 1) == 2 && plays(4, 60, 5) == 0, "split, single parts, both, channels");
        Rig t; t.bare(); t.put(p_keys, 5); t.on(65); t.runN(500); check(t.p->getInt(p_trans) == 5 && !t.p->voice_[0].gate, "Transpose keys: %.0f semitones, no note", t.p->getInt(p_trans)); t.put(p_keys, 6); t.on(43); t.runN(500); check(t.p->cur_ == 7, "Pattern keys: pattern %.0f", t.p->cur_ + 1);
        Rig s; s.bare(); s.put(p_keys, 1); s.on(45); s.runN(500); s.on(57); s.runN(500); s.off(57); s.runN(500); const float back = s.p->voice_[0].goal; s.off(45); s.runN(500); check(back == 45 && !s.p->voice_[0].gate, "the last note wins, and the one before comes back (%.0f)", back);
        s.on(45); s.runN(300); s.put(p_keys, 2); s.runN(300); s.off(45); s.runN(300); check(!s.p->voice_[0].gate, "no note hangs when Keys changes");
        Rig p; p.bare(); p.steps(0, {0, 4, 8, 12}); p.put(p_keys, 1); p.put(p_play, 1); p.on(60); p.beats(2.1); const bool own = p.p->voice_[0].goal == 60; p.off(60); p.beats(1); check(own && p.p->voice_[0].goal == 72, "a held key takes the part over, the sequence comes back after it");
    }
    if (part(10))       // the song
    {
        Rig r; r.bare(); r.steps(0, {0}); r.put(p_pattern, 42); r.runN(300); r.steps(0, {0, 8}); r.put(p_p1_osc1, 1); r.put(p_p1_cut, 100); r.put(p_p1_eg, 0);
        for (int i = 0; i < 3; ++i) { r.p->bank_.song[i].pattern = (uint8_t)(i == 1 ? 42 : 41); r.p->bank_.song[i].repeats = (uint8_t)(i == 1 ? 1 : 2); r.p->bank_.song[i].ofs = (int8_t)(i * 5); } r.p->bank_.song[3].pattern = 0;
        r.put(p_song, 1); r.runN(200); std::vector<int> seen; r.put(p_play, 1); r.beats(0.1); for (int i = 0; i < 7; ++i) { r.beats(2); seen.push_back(r.p->cur_); r.beats(2); }
        check(seen == std::vector<int>({40, 40, 41, 40, 40, 40, 40}), "a song: 41 41 42 41 41 and round again"); check(r.p->slot_ == 1, "and on to the second place again (%.0f)", r.p->slot_ + 1);
        Rig h; h.load(r.save()); h.run(2.2); h.ppq = 9; h.playing = true; h.runN(600); check(h.p->cur_ == 41 && h.p->slot_ == 1 && h.p->songOfs_ == 5, "the MPC started in bar 3: place %.0f, pattern %.0f", h.p->slot_ + 1, h.p->cur_ + 1); h.ppq = 21; h.runN(600); check(h.p->slot_ == 0 && h.p->rep_ == 0, "bar 6 is the song's start again (place %.0f, round %.0f)", h.p->slot_ + 1, h.p->rep_ + 1);
    }
    if (part(11))       // every pattern
    {
        double lo = 99, hi = -99, top = 0, bal = 0, dc = 0; bool ok = true;
        for (int i = 0; i < kFactoryCount; ++i)
        {
            Rig r; r.prog(i); r.clear(); r.put(p_play, 1); r.beats(16); const double x = db(std::sqrt((std::pow(rms(r.L), 2) + std::pow(rms(r.R), 2)) / 2)); lo = std::min(lo, x); hi = std::max(hi, x); top = std::max({top, peak(r.L), peak(r.R)}); bal = std::max(bal, std::fabs(db(rms(r.L) / rms(r.R)))); ok = ok && finite(r.L) && finite(r.R);
            double s = 0; for (float v : r.L) s += v; dc = std::max(dc, std::fabs(s / r.L.size()));
        }
        check(ok && hi - lo < 7 && top <= 1.0, "all patterns play: %.1f to %.1f dB", lo, hi); check(bal < 3 && dc < 0.005, "left and right within %.1f dB, DC %.4f", bal, dc); check(top < 0.99, "peak %.2f", top);
        for (double sr : {48000.0, 96000.0}) { Rig r; r.sr = sr; r.p->internalSetSampleRate(sr); r.p->internalResume(); r.prog(1); r.put(p_play, 1); r.beats(4); check(finite(r.L) && db(rms(r.L)) > -40, "at %.0f Hz: %.1f dB", sr, db(rms(r.L))); }
    }
    if (part(12))       // hands everywhere at once, and what the host hears of it
    {
        Rng g; Rig r; r.sizes = [&g] { return 1 + (int)(g.next() % 512); }; bool ok = true; double top = 0;
        for (int i = 0; i < 6000; ++i)
        {
            for (int k = 0; k < 3; ++k) r.p->setNormalised((int)(g.next() % kLive), g.uni());
            if (g.next() % 3 == 0) r.on((int)(g.next() % 128), 1 + (int)(g.next() % 127), (int)(g.next() % 16));
            if (g.next() % 3 == 0) r.off((int)(g.next() % 128), (int)(g.next() % 16));
            if (g.next() % 40 == 0) r.playing = !r.playing;
            if (g.next() % 60 == 0) r.ppq = g.uni() * 400 - 4;
            if (g.next() % 50 == 0) r.bpm = 20 + 280 * g.uni();
            if (g.next() % 200 == 0) r.prog((int)(g.next() % kFactoryCount));
            if (g.next() % 300 == 0) { const auto d = r.save(); r.load(d); }
            r.runN(1 + (long)(g.next() % 700)); ok = ok && finite(r.L) && finite(r.R); top = std::max(top, peak(r.L)); r.clear();
        }
        check(ok && top <= 1.01, "6000 rounds of random hands, notes, jumps and loads: peak %.2f", top);
        AEffect* e = gc::PresetReporting<Tribalz>::create(countingHost); HostCount& h = HostCount::it();
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0); e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher(e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        float a[128], b[128]; float* o[2] = {a, b}; auto go = [&](double s) { for (long n = (long)(s * 44100 / 128); n > 0; --n) e->processReplacing(e, nullptr, o, 128); };
        e->dispatcher(e, effSetProgram, 0, 0, nullptr, 0); go(1.9); check(h.early == 0, "silent to the host for 2 s after opening (%.0f)", (double)h.early); h.open = true; go(1); h.all = 0; go(2); check(h.all == 0, "at rest it tells the host nothing (%.0f, last parameter %.0f)", (double)h.all, h.last);
        e->setParameter(e, p_play, 1); go(1); h.all = 0; go(4); check(h.all / 4.0 < 120, "while a pattern plays: %.0f values a second", h.all / 4.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(2100)); h.all = 0; e->dispatcher(e, effSetProgram, 0, 6, nullptr, 0); go(0.05); check(h.all > 200, "a program is reported at once (%.0f)", (double)h.all); e->dispatcher(e, effClose, 0, 0, nullptr, 0);
    }
    if (part(13))       // what it costs (alone)
    {
        double worst = 0; int which = 0;
        for (int i = 0; i < kFactoryCount; ++i)
        {
            Rig r; r.prog(i); r.put(p_play, 1); r.beats(1); r.clear(); const auto a = std::chrono::steady_clock::now(); r.beats(8);
            const double c = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count() / 4.0 * 100; if (c > worst) { worst = c; which = i; }
        }
        check(worst < 5, "costs at most %.2f%% of one core of this computer (pattern %.0f)", worst, which + 1);
    }
    return fails;
}
