/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The small building blocks of the drum voices: a noise source, filters (the TPT state variable filter, one-pole
 * low/high pass, a DC blocker), envelopes and the anti-aliased (ADAA) soft clipper. No JUCE. */
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace df
{
constexpr float PI = 3.14159265358979f;
constexpr float TAU = 6.28318530717959f;

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
/* a knob (0..1) to a value between lo and hi, exponentially (frequencies, times) */
inline float expMap(float x, float lo, float hi) { return lo * std::pow(hi / lo, clampf(x, 0.0f, 1.0f)); }
/* the coefficient of an exponential decay of time constant tau seconds */
inline float decayCoef(float tau, float sr) { return std::exp(-1.0f / std::max(1e-5f, tau * sr)); }

/* xorshift noise: white, -1..1; and a 0..1 random number */
struct Rng {
    uint32_t s = 0x9E3779B9u;
    explicit Rng(uint32_t seed = 0x9E3779B9u) : s(seed ? seed : 1u) {}
    uint32_t next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
};

/* the state variable filter (Zavalishin's TPT): low, band and high pass at once, stable while modulated */
struct Svf {
    float ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set(float fc, float q, float sr)
    {
        fc = clampf(fc, 10.0f, sr * 0.45f);
        g = std::tan(PI * fc / sr);
        k = 1.0f / std::max(0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = lp = bp = hp = 0; }
    void tick(float v0)
    {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }
};

struct OnePole {
    float z = 0, a = 0;
    void setLp(float fc, float sr) { a = std::exp(-TAU * clampf(fc, 1.0f, sr * 0.49f) / sr); }
    void reset() { z = 0; }
    float lp(float x) { return z = x + a * (z - x); }
    float hp(float x) { return x - lp(x); }
};

/* what still sounds of the hit before, when the new one starts its waves from rest: it goes on from its last sample and
 * fades out under the new hit within a few ms (1.4 ms to 1/e), so the retriggered drum does not jump to zero */
struct Carry {
    float last = 0, v = 0, k = 0.985f;
    void prepare(float sr) { k = decayCoef(0.0014f, sr); }
    void hit(bool sounding) { v = sounding ? last : 0.0f; }
    float tick(float y)
    {
        if (v != 0.0f) {
            y += v;
            v *= k;
            if (std::fabs(v) < 1e-6f)
                v = 0.0f;
        }
        return last = y;
    }
};

struct DcBlock {
    float x1 = 0, y1 = 0, r = 0.9995f;
    void set(float sr) { r = std::exp(-TAU * 12.0f / sr); }
    void reset() { x1 = y1 = 0; }
    float tick(float x)
    {
        float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};

/* an exponential decay with a tiny linear attack (no click at its start) */
struct Env {
    float v = 0, c = 0, att = 0, attInc = 1;
    void trigger(float tau, float sr, float level = 1.0f, float attackSec = 0.0003f)
    {
        /* retriggered while it still sounds: the attack starts from where it is (no click) */
        float cur = v * (att < 1.0f ? att : 1.0f);
        c = decayCoef(tau, sr);
        v = level;
        att = level > 0.0f ? clampf(cur / level, 0.0f, 1.0f) : 0.0f;
        attInc = 1.0f / std::max(1.0f, attackSec * sr);
    }
    void setTau(float tau, float sr) { c = decayCoef(tau, sr); }
    float tick()
    {
        float a = att < 1.0f ? (att += attInc, std::min(att, 1.0f)) : 1.0f;
        float o = v * a;
        v *= c;
        return o;
    }
    bool done() const { return v < 1e-5f; }
};

/* tanh soft clipping, first order anti-derivative anti-aliasing (the antiderivative of tanh: log cosh). In double:
 * at a high drive (x in the tens) log cosh is large and its difference over a tiny step lost all its digits in float -
 * the output crackled */
struct AdaaTanh {
    double x1 = 0, F1 = 0;
    static double lcosh(double x)
    {
        double a = std::fabs(x);
        return a > 12.0 ? a - 0.6931471805599453 + std::log1p(std::exp(-2.0 * a)) : std::log(std::cosh(x));
    }
    void reset() { x1 = 0, F1 = 0; }
    float tick(float xf)
    {
        double x = xf;
        double F = lcosh(x);
        double d = x - x1;
        double y = std::fabs(d) < 1e-6 ? std::tanh(0.5 * (x + x1)) : (F - F1) / d;
        x1 = x;
        F1 = F;
        return (float)y;
    }
};

/* a square wave with polyBLEP edges (the metal oscillators of the hats and cymbal) */
struct BlepSquare {
    float ph = 0, inc = 0;
    static float blep(float t, float dt)
    {
        if (t < dt) {
            t /= dt;
            return t + t - t * t - 1.0f;
        }
        if (t > 1.0f - dt) {
            t = (t - 1.0f) / dt;
            return t * t + t + t + 1.0f;
        }
        return 0.0f;
    }
    void set(float hz, float sr) { inc = clampf(hz / sr, 0.0f, 0.45f); }
    float tick()
    {
        float y = ph < 0.5f ? 1.0f : -1.0f;
        y += blep(ph, inc);
        float t2 = ph + 0.5f;
        if (t2 >= 1.0f)
            t2 -= 1.0f;
        y -= blep(t2, inc);
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        return y;
    }
};
} // namespace df
