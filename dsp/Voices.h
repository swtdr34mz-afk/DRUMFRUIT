/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The ten instruments, modelled on the DrumBrute Impact's analog circuits: each one a small synth voice that the
 * sequencer or a MIDI note starts (with its velocity, the accent and Color) and that reads its knobs live. The hats
 * are one voice, as on the Impact: a closed hat chokes the open one. Each voice has its own "component tolerance"
 * (a few tenths of a percent of tune and level, seeded) and a little drift from hit to hit, as analog drums do. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace df
{
struct Hit {
    float vel = 1.0f;     /* 0..1 */
    bool accent = false;
    bool color = false;
};

struct VoiceBase {
    float sr = 48000.0f;
    Rng rng;
    float tol = 1.0f, tolLevel = 1.0f;   /* the component tolerance: tune, level */
    float amp = 0.0f;                    /* this hit's loudness (velocity, accent) */
    bool on = false;
    void prepareBase(float s, uint32_t seed)
    {
        sr = s;
        rng = Rng(seed);
        tol = 1.0f + 0.006f * rng.bi();
        tolLevel = 1.0f + 0.03f * rng.bi();
    }
    /* the hit's loudness: the velocity (a soft curve, the Impact's pads are not very dynamic) and the accent */
    float hitAmp(const Hit &h, const float *p) const
    {
        float v = 0.55f + 0.45f * h.vel;
        if (h.accent)
            v *= 1.0f + 0.6f * p[P_ACCENT];
        return v * tolLevel;
    }
    /* a little drift from hit to hit (tune, in a ratio) */
    float drift() { return 1.0f + 0.0015f * rng.bi(); }
};

struct Kick : VoiceBase {
    float ph = 0, f0 = 50;
    Env amp1, sweep1, sweep2, click;
    OnePole clickHp, colorLp;
    AdaaTanh drive;
    bool col = false;
    float accSweep = 1.0f;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

struct Snare1 : VoiceBase {
    float ph1 = 0, ph2 = 0;
    Env body1, body2, snap, pitch;
    Svf noiseHp, noiseBp;
    bool col = false;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

struct Snare2 : VoiceBase {
    float ph = 0, t = 0, tail = 0.2f;
    Env env, filt, tickEnv;
    Svf lp, bp;
    OnePole hp;
    bool col = false;
    int burst = 0;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

struct Tom : VoiceBase {
    bool high = false;
    float ph = 0;
    Env env, pitch, strike;
    Svf strikeBp;
    bool col = false;
    void prepare(float s, uint32_t seed, bool hi);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

/* six square waves at inharmonic ratios: the metal of the cymbal and the hats */
struct Metal {
    BlepSquare sq[6];
    float base[6] = {};
    void prepare(float s, const float *hz, float scale, float sr);
    void retune(float ratio, float sr);
    float tick();
};

struct Cymbal : VoiceBase {
    Metal metal;
    Env env;
    Svf bp1, bp2, hp1, hp2;
    bool col = false;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

struct Cowbell : VoiceBase {
    BlepSquare a, b;
    Env fast, slow;
    Svf bp;
    OnePole lp;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};

/* the closed and the open hat: one voice */
struct Hats : VoiceBase {
    Metal metal;
    Env env;
    Svf hp, bp;
    bool open = false, col = false, harm = false;
    void prepare(float s, uint32_t seed);
    void trigger(bool isOpen, const Hit &h, const float *p);
    float tick(const float *p);
};

struct FmDrum : VoiceBase {
    float phC = 0, phM = 0;
    Env env, modEnv, pitch;
    bool col = false;
    void prepare(float s, uint32_t seed);
    void trigger(const Hit &h, const float *p);
    float tick(const float *p);
};
} // namespace df
