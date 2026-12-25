// Bank.h - 64 patterns (A.01 to d.16). A pattern is its sound (every knob of both parts), 64 steps for each part and a
// motion lane for each of a part's twelve knobs. Each pattern is kept twice: as it is now, and as it was last written with
// WRITE (at first: as it left the factory), so an edit is never lost with the project and can still be taken back.
//
// Everything is a relaxed atomic: the audio thread edits, the host's thread saves and loads.
//
// SPDX-License-Identifier: MIT
#pragma once
#include "tb_params.h"
#include "tb_factory.h"
#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

namespace tb {

constexpr int kSteps = 64, kPatterns = 64, kSong = 64;

// One step in 32 bits: on 1 | note 7 | gate 4 | accent 4 | slide 1 | roll 3 | chance 4 (0 = always, else tenths)
struct Step
{
    bool on = false, slide = false; int note = 48, gate = 2, accent = 0, roll = 0, chance = 10;
    Step() {}
    explicit Step(uint32_t v)
        : on((v & 1) != 0), slide(((v >> 16) & 1) != 0), note((v >> 1) & 127), gate((v >> 8) & 15), accent((v >> 12) & 15), roll((v >> 17) & 7), chance((v >> 20) & 15)
    { if (roll >= kRolls) roll = 0; if (chance < 1 || chance > 10) chance = 10; }
    uint32_t pack() const
    { return (uint32_t)on | (uint32_t)note << 1 | (uint32_t)gate << 8 | (uint32_t)accent << 12 | (uint32_t)slide << 16 | (uint32_t)roll << 17 | (uint32_t)chance << 20; }
};

struct Pattern
{
    std::atomic<float> sound[kSoundCount];                 // 0..1, in the order of kSound
    std::atomic<uint32_t> step[2][kSteps];
    std::atomic<uint8_t> move[2][kKnobs][kSteps];          // 0 = no motion on this step, else 1 + (0..127)
    Step get(int p, int i) const { return Step(step[p][i].load(std::memory_order_relaxed)); }
    void put(int p, int i, const Step& s) { step[p][i].store(s.pack(), std::memory_order_relaxed); }
    int motion(int p, int k, int i) const { return move[p][k][i].load(std::memory_order_relaxed); }
    void setMotion(int p, int k, int i, int v) { move[p][k][i].store((uint8_t)v, std::memory_order_relaxed); }
    void copyPart(int to, const Pattern& f, int from)
    {
        for (int i = 0; i < kSteps; ++i) step[to][i].store(f.step[from][i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        for (int k = 0; k < kKnobs; ++k) for (int i = 0; i < kSteps; ++i) setMotion(to, k, i, f.motion(from, k, i));
    }
    void copy(const Pattern& f)
    {
        for (int i = 0; i < kSoundCount; ++i) sound[i].store(f.sound[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        copyPart(0, f, 0); copyPart(1, f, 1);
    }
    bool same(const Pattern& f) const
    {
        for (int i = 0; i < kSoundCount; ++i) if (std::fabs(sound[i].load(std::memory_order_relaxed) - f.sound[i].load(std::memory_order_relaxed)) > 1e-6f) return false;
        for (int p = 0; p < 2; ++p)
        {
            for (int i = 0; i < kSteps; ++i) if (step[p][i].load(std::memory_order_relaxed) != f.step[p][i].load(std::memory_order_relaxed)) return false;
            for (int k = 0; k < kKnobs; ++k) for (int i = 0; i < kSteps; ++i) if (motion(p, k, i) != f.motion(p, k, i)) return false;
        }
        return true;
    }
};

struct Slot { std::atomic<uint8_t> pattern, repeats; std::atomic<int8_t> ofs; };      // pattern 0 = the song ends here

struct Bank
{
    std::unique_ptr<Pattern[]> now{new Pattern[kPatterns]}, written{new Pattern[kPatterns]};
    Slot song[kSong];

    // The factory's pattern i. plug: only for the parameters' ranges and defaults
    static void factory(const mpc::Plugin& plug, int i, Pattern& d)
    {
        for (int s = 0; s < kSoundCount; ++s) { const mpc::Param& q = plug.param(kSound[s]); d.sound[s].store(q.toNormalised(q.def), std::memory_order_relaxed); }
        for (int p = 0; p < 2; ++p)
        {
            for (int n = 0; n < kSteps; ++n) d.put(p, n, Step());
            for (int k = 0; k < kKnobs; ++k) for (int n = 0; n < kSteps; ++n) d.setMotion(p, k, n, 0);
        }
        if (i >= kFactoryCount) return;
        const Factory& f = kFactory[i];
        for (int n = 0; n < f.sets; ++n) d.sound[f.set[n].sound].store(plug.param(kSound[f.set[n].sound]).toNormalised(f.set[n].value), std::memory_order_relaxed);
        for (int n = 0; n < f.steps; ++n) d.step[f.step[n].part][f.step[n].at].store(f.step[n].bits, std::memory_order_relaxed);
        for (int n = 0; n < f.moves; ++n) for (int s = 0; s < kSteps; ++s) d.setMotion(f.move[n].part, f.move[n].knob, s, f.move[n].v[s]);
    }
    void init(const mpc::Plugin& plug)
    {
        for (int i = 0; i < kPatterns; ++i) { factory(plug, i, now[i]); written[i].copy(now[i]); }
        blankSong();
    }
    void blankSong()
    {
        for (int i = 0; i < kSong; ++i) { song[i].pattern = (uint8_t)(i < 4 ? i + 1 : 0); song[i].repeats = 2; song[i].ofs = 0; }
    }

    // ---- saving: only what differs from the factory ----
    // u8 version | song 64 x 3 | then per kept pattern: u8 1 + index (+128 = the written copy), body | u8 0
    static void put32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back((uint8_t)(v >> (8 * i))); }
    void save(const mpc::Plugin& plug, std::vector<uint8_t>& o) const
    {
        o.push_back(1);
        for (const Slot& s : song) { o.push_back(s.pattern.load()); o.push_back(s.repeats.load()); o.push_back((uint8_t)s.ofs.load()); }
        std::unique_ptr<Pattern> f(new Pattern);
        for (int i = 0; i < kPatterns; ++i)
        {
            factory(plug, i, *f);
            for (int w = 0; w < 2; ++w)
            {
                const Pattern& a = w ? written[i] : now[i];
                if (a.same(*f)) continue;
                o.push_back((uint8_t)(1 + i + 128 * w));
                for (const auto& v : a.sound) { const float x = v.load(); uint32_t u; std::memcpy(&u, &x, 4); put32(o, u); }
                for (int p = 0; p < 2; ++p)
                {
                    for (const auto& v : a.step[p]) { const uint32_t u = v.load(); o.push_back((uint8_t)u); o.push_back((uint8_t)(u >> 8)); o.push_back((uint8_t)(u >> 16)); }
                    uint32_t lanes = 0;
                    for (int k = 0; k < kKnobs; ++k) for (int n = 0; n < kSteps; ++n) if (a.motion(p, k, n)) lanes |= 1u << k;
                    o.push_back((uint8_t)lanes); o.push_back((uint8_t)(lanes >> 8));
                    for (int k = 0; k < kKnobs; ++k) if (lanes >> k & 1) for (int n = 0; n < kSteps; ++n) o.push_back((uint8_t)a.motion(p, k, n));
                }
            }
        }
        o.push_back(0);
    }
    void load(const mpc::Plugin& plug, const uint8_t* d, size_t n)
    {
        if (n < 1 + 3 * kSong || d[0] != 1) return;
        init(plug);
        size_t at = 1;
        for (Slot& s : song)
        {
            s.pattern = (uint8_t)std::min<int>(d[at], kPatterns); s.repeats = (uint8_t)std::max(1, std::min<int>(d[at + 1], 16));
            s.ofs = (int8_t)std::max(-24, std::min<int>((int8_t)d[at + 2], 24)); at += 3;
        }
        while (at < n && d[at] != 0)
        {
            const int id = (d[at] & 127) - 1; const bool w = (d[at] & 128) != 0; ++at;
            if (id < 0 || id >= kPatterns || at + 4 * kSoundCount > n) return;
            Pattern& a = w ? written[id] : now[id];
            for (auto& v : a.sound)
            {
                uint32_t u = 0; for (int i = 0; i < 4; ++i) u |= (uint32_t)d[at + (size_t)i] << (8 * i);
                float x; std::memcpy(&x, &u, 4); at += 4;
                v.store(x >= 0 && x <= 1 ? x : 0.0f);
            }
            for (int p = 0; p < 2; ++p)
            {
                if (at + 3 * kSteps + 2 > n) return;
                for (auto& v : a.step[p]) { v.store(Step((uint32_t)d[at] | (uint32_t)d[at + 1] << 8 | (uint32_t)d[at + 2] << 16).pack()); at += 3; }
                const uint32_t lanes = (uint32_t)d[at] | (uint32_t)d[at + 1] << 8; at += 2;
                for (int k = 0; k < kKnobs; ++k)
                {
                    if (!(lanes >> k & 1)) { for (int s = 0; s < kSteps; ++s) a.setMotion(p, k, s, 0); continue; }
                    if (at + kSteps > n) return;
                    for (int s = 0; s < kSteps; ++s) a.setMotion(p, k, s, std::min<int>(d[at++], 128));
                }
            }
        }
    }
};

}  // namespace tb
