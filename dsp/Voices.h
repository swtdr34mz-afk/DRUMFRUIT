/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The ten instruments, modelled on the DrumBrute Impact's analog circuits: each one a small synth voice that the
 * sequencer or a MIDI note starts (with its velocity, the accent and Color) and that reads its knobs live. The hats
 * are one voice, as on the Impact: a closed hat chokes the open one. Each voice has its own "component tolerance"
 * (a few tenths of a percent of tune and level, seeded) and a little drift from hit to hit, as analog drums do. */
#pragma once
#include <vector>
#include <cstdint>
#include "Dsp.h"
#include "Params.h"

namespace df
{
/* a sample of the user's for a drum (mono, at its own rate; SAMPLE) */
struct SampleData {
    std::vector<float> d;
    float rate = 48000.0f;
};

struct Hit {
    float vel = 1.0f;     /* 0..1 */
    bool accent = false;
    bool color = false;
    uint8_t lk[8] = {};   /* the step's parameter locks (df::LOCK_PARAM, NLOCK): 0 none, 1..255 the value */
};

struct VoiceBase {
    float sr = 48000.0f;
    Rng rng;
    /* the component tolerances, fixed for the instance (as each machine's parts are its own): tune, level, decay */
    float tol = 1.0f, tolLevel = 1.0f, tolDecay = 1.0f;
    /* this hit's own small differences (no two analog hits are the same): tune, decay */
    float hitTune = 1.0f, hitDecay = 1.0f;
    /* the warmth drift: the tune wanders slowly by itself, as a circuit's temperature does */
    float therm = 1.0f, thermTo = 1.0f;
    int thermLeft = 0;
    float amp = 0.0f;                    /* this hit's loudness (velocity, accent) */
    bool on = false;
    Carry carry;                         /* the hit before, fading under this one */
    void prepareBase(float s, uint32_t seed)
    {
        sr = s;
        carry.prepare(s);
        rng = Rng(seed);
        tol = 1.0f + 0.012f * rng.bi();
        tolLevel = 1.0f + 0.05f * rng.bi();
        tolDecay = 1.0f + 0.05f * rng.bi();
        therm = thermTo = 1.0f + 0.002f * rng.bi();
    }
    /* the hit's loudness: the velocity (a soft curve, the Impact's pads are not very dynamic) and the accent; and
     * the hit's own small differences */
    float hitAmp(const Hit &h, const float *p)
    {
        hitTune = 1.0f + 0.006f * rng.bi();
        hitDecay = 1.0f + 0.025f * rng.bi();
        float v = 0.55f + 0.45f * h.vel;
        if (h.accent)
            v *= 1.0f + 0.6f * p[P_ACCENT];
        return v * tolLevel * (1.0f + 0.04f * rng.bi());
    }
    /* the tune now (the parts, this hit, the drift) and the decay's length (the parts, this hit) */
    float tune() const { return tol * hitTune * therm; }
    float decayK() const { return tolDecay * hitDecay; }
    /* (the old name: this hit's tune) */
    float drift() const { return hitTune * therm; }
    /* once a sample: the drift, a new direction every 0.3 .. 1 s, glided to */
    void thermal()
    {
        if (--thermLeft <= 0) {
            thermLeft = (int)(sr * (0.3f + 0.7f * rng.uni()));
            thermTo = 1.0f + 0.0025f * rng.bi();
        }
        therm += (thermTo - therm) * (1.5f / sr);
    }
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
