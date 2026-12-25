// Voice.h - the sound of one part of Tribalz, a monophonic synthesizer:
//
//   OSC 1 --+--------------> balance --> low-pass filter --> amp --> distortion --> level, pan --> effect --> out
//           `-> OSC mod --> OSC 2 --^        ^
//                                      decay envelope (either way)
//
// The oscillators, the filter and the distortion run at twice the sample rate. OSC mod always changes OSC 2:
//   Ring  OSC 1 times OSC 2        Sync  OSC 1 restarts OSC 2        Deci  OSC 1 sampled at a rate set by OSC 2's pitch
// Every jump in a waveform is rounded off by the area it would alias with (polyBLEP), also where sync or Deci makes it.
//
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tb {

inline float lim(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float tanhish(float x) { x = lim(x, -3.0f, 3.0f); const float q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }
inline float semis(float s) { return std::exp2(s * (1.0f / 12.0f)); }
inline float sine(float ph) { ph -= std::floor(ph); const float x = ph < 0.5f ? 4 * ph * (2 - 4 * ph) : -4 * (ph - 0.5f) * (2 - 4 * (ph - 0.5f));      // parabola, then
                              return 0.225f * (x * std::fabs(x) - x) + x; }                                                                      // one correction

struct Rng
{
    uint32_t s = 0x9e3779b9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bi() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }
};

// All three start at the same point of their cycle with the same sign, so two oscillators in tune never cancel each other's bass.
inline float naive(int wave, float ph)
{
    if (wave == 0) return 1.0f - 2.0f * ph;
    if (wave == 1) return ph < 0.5f ? 1.0f : -1.0f;
    return ph < 0.25f ? 4 * ph : (ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4);
}

struct Oscillator
{
    float ph = 0, prev = 0, fix = 0, held = 0;       // prev: the last sample, kept back so a jump can still round it
    void jump(float d, float f)                    // a step of d, f samples ago (0..1)
    {
        prev += 0.5f * d * f * f;
        fix -= 0.5f * d * (1 - f) * (1 - f);
    }
    void walk(int wave, float inc, float span, float after)      // moves on by span samples; after = samples left behind that
    {
        const float go = inc * span, was = ph;
        ph += go;
        if (wave == 1 && was < 0.5f && ph >= 0.5f) jump(-2, after + (ph - 0.5f) / inc);
        if (ph >= 1.0f)
        {
            ph -= 1.0f;
            const float f = after + ph / inc;
            if (wave == 0 || wave == 1) jump(2, f);
            if (wave == 1 && ph >= 0.5f) jump(-2, after + (ph - 0.5f) / inc);
        }
    }
    float out(float v) { const float o = prev; prev = v + fix; fix = 0; return o; }
    // f = how long ago OSC 1 wrapped, in samples; below 0 = it did not
    float tick(int wave, float inc, float sync = -1)
    {
        if (sync < 0) walk(wave, inc, 1, 0);
        else
        {
            walk(wave, inc, 1 - sync, sync);
            jump(naive(wave, 0) - naive(wave, ph), sync);
            ph = 0;
            walk(wave, inc, sync, 0);
        }
        return out(naive(wave, ph));
    }
    float sample(float inc, float in)                            // Deci: takes a new value each time its own clock comes round
    {
        ph += inc;
        if (ph >= 1.0f)
        {
            ph -= std::floor(ph);
            jump(in - held, lim(ph / inc, 0, 1));
            held = in;
        }
        return out(held);
    }
};

// Half-band low-pass that halves the sample rate: two chains of all-passes (the well known 12th order polyphase design).
struct Halver
{
    float x[2][6] = {}, y[2][6] = {};
    static float chain(const float* a, float* xs, float* ys, float v)
    {
        for (int i = 0; i < 6; ++i) { const float o = xs[i] + a[i] * (v - ys[i]); xs[i] = v; ys[i] = o; v = o; }
        return v;
    }
    float operator()(float first, float second)
    {
        static const float a[6] = {0.036681502f, 0.274631759f, 0.561098970f, 0.769741834f, 0.892260818f, 0.962094548f};
        static const float b[6] = {0.136547625f, 0.423138617f, 0.677540050f, 0.839889625f, 0.931541960f, 0.987816371f};
        return 0.5f * (chain(a, x[0], y[0], second) + chain(b, x[1], y[1], first));
    }
};

// Four low-pass stages with feedback, solved without a delay in the loop; it whistles by itself near the top of Resonance.
struct Filter
{
    float s[4] = {}, g = 0.1f;
    float run(float in, float gTo, float step, float k)
    {
        g += (gTo - g) * step;
        const float r = 1.0f / (1.0f + g), G = g * r, G2 = G * G;
        const float S = r * (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]);
        const float y4 = (G2 * G2 * in + S) / (1.0f + k * G2 * G2);
        float u = 2.0f * tanhish((in * (1.0f + 0.32f * k) - k * y4) * 0.5f);          // resonance thins the bass, as it should, but not to nothing
        for (float& z : s) { const float v = (u - z) * G; u = v + z; z = u + v; }
        return u;
    }
};

struct Tone                          // what a part's knobs come to, worked out every few samples
{
    int w1 = 0, w2 = 0, mod = 0; bool dist = false, chorus = false;
    float hz = 110, ratio = 1, bal = 0.5f, cut = 0.6f, res = 0, eg = 0, decay = 1, attack = 1, release = 1;
    float gain = 1, drive = 0, panL = 1, panR = 1, depth = 0;
    float delay = 10000, rate = 1;
};

struct Echo                          // one delay for each side; times change by a cross-fade, so they never pitch or click
{
    std::vector<float> b[2]; int mask = 0, w = 0; float now = 0, to = 0, fade = 1, damp[2] = {}, wet = 0, fb = 0, lfo = 0, rate = 1, sweep = 0, base = 400;
    void size(double sr) { int n = 1024; while (n < sr * 5.5) n *= 2; for (auto& v : b) v.assign((size_t)n, 0.0f); mask = n - 1; }
    void clear() { for (auto& v : b) std::fill(v.begin(), v.end(), 0.0f); damp[0] = damp[1] = 0; now = to; fade = 1; }
    float at(int c, float d) const
    {
        const int i = (int)d; const float f = d - (float)i;
        const float p = b[c][(size_t)((w - i) & mask)], q = b[c][(size_t)((w - i - 1) & mask)];
        return p + (q - p) * f;
    }
    void run(float* l, float* r, int n, const Tone& t, double sr)
    {
        const float fs = (float)sr, ease = 1 - std::exp(-(float)n / (0.02f * fs)), one = 1.0f / (float)n;
        const float wet0 = wet, fb0 = fb;
        if (t.chorus)
        {
            // Depth walks from a wide, slow chorus to a deep flanger with feedback; Time is how fast it moves, up into the audible range.
            const float d = t.depth;
            wet += ((d < 0.002f ? 0 : 0.35f + 0.35f * d) - wet) * ease;
            fb += (0.86f * d * d - fb) * ease;
            const float base1 = fs * (0.0125f - 0.0098f * d), most = std::min(0.75f * base1, fs * (0.0015f + 0.0008f * d));
            const float want = std::min(most, 0.35f * fs / std::max(0.2f, t.rate) * 0.1f + 0.6f);        // fast wobbles stay small, or they would only be noise
            sweep += (want - sweep) * ease; base += (base1 - base) * ease; rate += (t.rate - rate) * ease;
            const float inc = rate / fs;
            for (int i = 0; i < n; ++i)
            {
                const float k = (float)(i + 1) * one, wv = wet0 + (wet - wet0) * k, f = fb0 + (fb - fb0) * k;
                lfo += inc; if (lfo >= 1) lfo -= 1;
                const float a = at(0, base + sweep * sine(lfo)), c = at(1, base + sweep * sine(lfo + 0.25f));
                b[0][(size_t)w] = l[i] + tanhish(f * a); b[1][(size_t)w] = r[i] + tanhish(f * c);
                w = (w + 1) & mask;
                l[i] = l[i] * (1 - 0.35f * wv) + a * wv; r[i] = r[i] * (1 - 0.35f * wv) + c * wv;
            }
            now = to = 0;
            return;
        }
        wet += (t.depth * 0.85f - wet) * ease;
        fb += (t.depth * 0.88f - fb) * ease;
        const float want = lim(t.delay, 32, (float)(mask - 8));
        if (now < 1) { now = to = want; }
        const float step = 1.0f / (0.03f * fs), lp = 1 - std::exp(-6.2832f * 5200.0f / fs);
        for (int i = 0; i < n; ++i)
        {
            if (fade >= 1) { now = to; if (std::fabs(want - to) > 0.5f) { to = want; fade = 0; } }
            const float k = (float)(i + 1) * one, wv = wet0 + (wet - wet0) * k, f = fb0 + (fb - fb0) * k;
            float a = at(0, now), c = at(1, now);
            if (fade < 1) { a += (at(0, to) - a) * fade; c += (at(1, to) - c) * fade; fade += step; }
            damp[0] += (a - damp[0]) * lp; damp[1] += (c - damp[1]) * lp;
            b[0][(size_t)w] = 0.75f * l[i] + 0.25f * r[i] + tanhish(f * (0.4f * damp[0] + 0.6f * damp[1]));   // the repeats change sides
            b[1][(size_t)w] = 0.25f * l[i] + 0.75f * r[i] * 0.6f + tanhish(f * (0.6f * damp[0] + 0.4f * damp[1]));
            w = (w + 1) & mask;
            l[i] += wv * a; r[i] += wv * c;
        }
    }
};

struct Voice
{
    Oscillator o1, o2; Filter lp; Halver half; Rng noise; Echo fx;
    float env = 0, amp = 0, loud = 0, vel = 1, pitch = 57, goal = 57;            // goal: the note; pitch: where the glide is
    float wGain = 0, wL = 0.7f, wR = 0.7f, wBal = 0.5f, wDrive = 0, wDist = 0, wRing = 0, dcx = 0, dcy = 0;
    bool gate = false;
    void clear() { o1 = o2 = Oscillator(); lp = Filter(); half = Halver(); fx.clear(); env = amp = 0; gate = false; dcx = dcy = 0; }
    bool silent() const { return !gate && amp < 1e-5f; }
    // legato: the note before is still held, so only the pitch moves. jump: no glide
    void note(float n, float v, bool legato, bool jump)
    {
        goal = n; vel = v;
        if (jump) pitch = n;
        if (!legato) env = 1;
        gate = true;
    }
    // n <= 32 samples. glide = share of the way the pitch goes in this stretch
    void run(float* l, float* r, int n, const Tone& t, double sr, float cutMod, float glide)
    {
        pitch += (goal - pitch) * glide;
        const float fs = (float)sr, inv = 1.0f / (2.0f * fs), one = 1.0f / (float)n;
        const float i1 = lim(t.hz * inv, 1e-6f, 0.23f), i2 = lim(i1 * t.ratio, 1e-6f, 0.23f), clock = lim(i2 * 4, 1e-6f, 1.0f);
        const float e0 = env;
        env *= std::pow(t.decay, (float)n);
        // cut 0..1 = 20 Hz to 20 kHz; the envelope reaches eight octaves either way
        const float oct = lim(t.cut * 10.0f + t.eg * 8.0f * 0.5f * (e0 + env) + cutMod, -0.5f, 10.0f);
        const float fc = std::min(20.0f * std::exp2(oct), 0.42f * fs);
        const float gTo = std::tan(3.14159265f * fc * inv);
        const float k = 4.7f * t.res * (1.7f - 0.7f * t.res), slew = std::min(1.0f, 3.0f / (float)n);
        const float ease = 1 - std::exp(-(float)n / (0.004f * fs));
        const float g0 = wGain, b0 = wBal, dr0 = wDrive, ds0 = wDist;
        wGain += (t.gain * vel - wGain) * ease; wBal += (t.bal - wBal) * ease; wDrive += (t.drive - wDrive) * ease; wDist += ((t.dist ? 1.0f : 0.0f) - wDist) * ease;
        const float l0 = wL, r0 = wR; wL += (t.panL - wL) * ease; wR += (t.panR - wR) * ease;
        const float aim = gate ? 1.0f : 0.0f, speed = gate ? t.attack : t.release;
        for (int i = 0; i < n; ++i)
        {
            const float m = (float)(i + 1) * one, bal = b0 + (wBal - b0) * m;
            const float a1 = std::sqrt(1 - bal), a2 = std::sqrt(bal);          // equal power across the balance
            const float drv = dr0 + (wDrive - dr0) * m, dist = ds0 + (wDist - ds0) * m, push = 1 + 46 * drv * drv, back = 1.0f / (0.55f + 0.45f * std::sqrt(push));
            float two[2];
            amp += (aim - amp) * speed;
            for (float& out : two)
            {
                const float was = o1.ph;
                float x1;
                if (t.w1 == 3) { o1.ph += i1; if (o1.ph >= 1) o1.ph -= 1; x1 = noise.bi() * 0.9f; }
                else x1 = o1.tick(t.w1, i1);
                float x2;
                if (t.mod == 3) x2 = o2.sample(clock, x1);
                else x2 = o2.tick(t.w2, i2, t.mod == 2 && o1.ph < was ? lim(o1.ph / i1, 0, 1) : -1.0f);
                if (t.mod == 1) x2 *= x1 * 1.25f;
                const float y = lp.run(0.62f * (a1 * x1 + a2 * x2), gTo, slew, k) * amp;
                // Distortion: a lopsided soft clipper, its loudness held down as it is pushed
                const float d = (tanhish(y * push + 0.18f * drv) - 0.18f * drv) * back * 0.95f;
                out = y + (d - y) * dist;
            }
            float y = half(two[0], two[1]);
            const float hp = y - dcx + 0.9985f * dcy; dcx = y; dcy = hp; y = hp;                // no DC into the effect
            y *= g0 + (wGain - g0) * m;
            l[i] = y * (l0 + (wL - l0) * m); r[i] = y * (r0 + (wR - r0) * m);
        }
        if (amp < 1e-6f) amp = 0;
        loud = std::fabs(l[n - 1]);
        fx.run(l, r, n, t, sr);
    }
};

}  // namespace tb
