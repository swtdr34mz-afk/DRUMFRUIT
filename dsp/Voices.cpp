/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Voices.h"

namespace df
{
namespace
{
/* a level knob: an audio taper */
inline float levelOf(float v) { return v * v; }
/* a sine slightly squashed, as a bridged-T oscillator's waveform is (its peaks rounded) */
inline float roundSine(float ph, float k)
{
    float s = std::sin(TAU * ph);
    return std::tanh(k * s) / std::tanh(k);
}
/* an accent also lengthens the sound a little, as on the Impact */
inline float accLen(const Hit &h, const float *p) { return h.accent ? 1.0f + 0.25f * p[P_ACCENT] : 1.0f; }
inline void adv(float &ph, float hz, float sr)
{
    ph += hz / sr;
    ph -= std::floor(ph);
}
} // namespace

/* ---------------------------------------------------------------- KICK
 * A sine with two pitch envelopes (the fast "thump" and a slower drop), a short click, an exponential decay.
 * PITCH 32..120 Hz, DECAY 40 ms .. 1.1 s. Color: the drive, an overdrive on the kick alone. */
void Kick::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    clickHp.setLp(1800.0f, s);
    colorLp.setLp(7000.0f, s);
}

void Kick::trigger(const Hit &h, const float *p)
{
    carry.hit(on);
    if (on)
        colorLp.reset();   /* (the carry brings the old hit's rest: not twice) */
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    accSweep = h.accent ? 1.0f + 0.5f * p[P_ACCENT] : 1.0f;
    ph = 0.0f;                                        /* the bridged-T rings from rest: always the same attack (the
                                                       * old hit fades out under it: Carry) */
    f0 = expMap(p[P_KICK_PITCH], 32.0f, 120.0f) * tune();
    amp1.trigger(expMap(p[P_KICK_DECAY], 0.04f, 1.1f) * accLen(h, p) * decayK(), sr, 1.0f, 0.0004f);
    sweep1.trigger(0.0065f, sr);
    sweep2.trigger(0.045f, sr);
    click.trigger(0.0009f, sr, 1.0f, 0.00005f);
    drive.reset();
}

float Kick::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float s1 = sweep1.tick(), s2 = sweep2.tick();
    float f = f0 * (1.0f + 4.5f * accSweep * s1 + 0.55f * s2);
    adv(ph, f, sr);
    float y = roundSine(ph, 1.4f) * amp1.tick();
    float c = click.tick();
    y += c * (0.55f * clickHp.hp(rng.bi()) + 0.35f);
    if (col) {
        y = drive.tick(3.8f * y) * 0.85f;
        y = colorLp.lp(y);
    }
    if (amp1.done())
        on = false;
    return carry.tick(y * amp * levelOf(p[P_KICK_LEVEL]) * 0.95f);
}

/* ---------------------------------------------------------------- SNARE 1
 * Two tuned "drum heads" (two sines, as two bridged-T circuits) and the snares (noise, high passed and band passed).
 * DECAY: the snares' length; TONE: from the heads to the snares (snap). Color: the body, the heads deeper and longer. */
void Snare1::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    noiseHp.set(1500.0f, 0.7f, s);
    noiseBp.set(5200.0f, 0.6f, s);
}

void Snare1::trigger(const Hit &h, const float *p)
{
    carry.hit(on);
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    ph1 = ph2 = 0.0f;
    float bodyLen = col ? 2.0f : 1.0f;
    body1.trigger(0.055f * bodyLen * decayK(), sr);
    body2.trigger(0.032f * bodyLen * decayK(), sr);
    pitch.trigger(0.012f, sr);
    snap.trigger(expMap(p[P_SN1_DECAY], 0.045f, 0.42f) * accLen(h, p) * decayK(), sr, 1.0f, 0.0006f);
}

float Snare1::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float k = (col ? 0.8f : 1.0f) * tune();
    float pe = 1.0f + 0.22f * pitch.tick();
    adv(ph1, 182.0f * k * pe, sr);
    adv(ph2, 331.0f * k * pe, sr);
    float b = 0.75f * roundSine(ph1, 1.2f) * body1.tick() + 0.45f * std::sin(TAU * ph2) * body2.tick();
    float n = rng.bi();
    noiseHp.tick(n);
    noiseBp.tick(noiseHp.hp);
    float sn = (0.6f * noiseHp.hp + 0.7f * noiseBp.bp) * snap.tick();
    float t = p[P_SN1_TONE];
    float lev = amp * levelOf(p[P_SN1_LEVEL]) * 0.8f;
    /* (only the heads start again from rest and need the carry; the snares' noise runs on) */
    b = carry.tick(b * (1.25f - 0.95f * t) * (col ? 1.25f : 1.0f) * lev);
    if (snap.done() && body1.done())
        on = false;
    return b + sn * (0.25f + 1.05f * t) * lev;
}

/* ---------------------------------------------------------------- SNARE 2
 * The noisier snare: noise through a resonant low pass whose cutoff an envelope opens, and a short tick.
 * TONE: the filter's frequency; DECAY: its length. Color: the clap, four quick bursts and a band passed tail. */
void Snare2::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    hp.setLp(280.0f, s);
}

void Snare2::trigger(const Hit &h, const float *p)
{
    carry.hit(on);
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    ph = 0.0f;
    t = 0.0f;
    burst = 0;
    tail = expMap(p[P_SN2_DECAY], 0.035f, 0.5f) * accLen(h, p) * decayK();
    if (col)
        env.trigger(0.0035f, sr, 1.0f, 0.0002f);
    else
        env.trigger(tail, sr, 1.0f, 0.0004f);
    filt.trigger(0.016f, sr);
    tickEnv.trigger(0.018f, sr);
    lp.reset();
    bp.reset();
}

float Snare2::tick(const float *p)
{
    if (!on)
        return 0.0f;
    t += 1.0f / sr;
    float tone = p[P_SN2_TONE];
    float n = rng.bi();
    float y;
    if (col) {
        /* the clap: bursts at 0, 10, 21 and 31 ms, the last one long */
        static const float AT[4] = {0.0f, 0.010f, 0.021f, 0.031f};
        if (burst < 3 && t >= AT[burst + 1]) {
            ++burst;
            if (burst == 3)
                env.trigger(tail * 0.9f + 0.03f, sr, 1.0f, 0.0002f);
            else
                env.trigger(0.0035f, sr, 0.9f, 0.0002f);
        }
        bp.set(expMap(tone, 650.0f, 2600.0f) * tune(), 1.6f, sr);
        bp.tick(n);
        y = bp.bp * env.tick() * 2.1f;
        if (burst == 3 && env.done())
            on = false;
    } else {
        float fc = expMap(tone, 700.0f, 11000.0f) * tune() * (1.0f + 1.6f * filt.tick());
        lp.set(fc, 1.3f, sr);
        lp.tick(hp.hp(n));
        adv(ph, 214.0f * tune(), sr);
        y = lp.lp * env.tick() * 1.1f + 0.35f * std::sin(TAU * ph) * tickEnv.tick();
        if (env.done())
            on = false;
    }
    return carry.tick(y * amp * levelOf(p[P_SN2_LEVEL]) * 0.85f);
}

/* ---------------------------------------------------------------- TOMS
 * A sine with a gentle pitch drop and a stick's strike (band passed noise). PITCH (both toms): the low tom
 * 65..240 Hz, the high one a fifth above. Color: a longer decay. */
void Tom::prepare(float s, uint32_t seed, bool hi)
{
    prepareBase(s, seed);
    high = hi;
}

void Tom::trigger(const Hit &h, const float *p)
{
    carry.hit(on);
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    ph = 0.0f;
    float len = (high ? 0.17f : 0.23f) * (col ? 2.6f : 1.0f);
    env.trigger(len * accLen(h, p) * decayK(), sr, 1.0f, 0.0004f);
    pitch.trigger(0.03f, sr);
    strike.trigger(0.003f, sr, 1.0f, 0.0001f);
    float f = expMap(p[P_TOM_PITCH], 65.0f, 240.0f) * (high ? 1.5f : 1.0f);
    strikeBp.set(f * 6.0f, 1.0f, sr);
}

float Tom::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float f = expMap(p[P_TOM_PITCH], 65.0f, 240.0f) * (high ? 1.5f : 1.0f) * tune();
    adv(ph, f * (1.0f + 0.32f * pitch.tick()), sr);
    strikeBp.tick(rng.bi());
    float y = roundSine(ph, 1.3f) * env.tick() + 0.4f * strikeBp.bp * strike.tick();
    if (env.done())
        on = false;
    return carry.tick(y * amp * levelOf(p[P_TOM_LEVEL]) * 0.85f);
}

/* ---------------------------------------------------------------- METAL */
void Metal::prepare(float s, const float *hz, float scale, float sr)
{
    (void)s;
    for (int i = 0; i < 6; ++i) {
        base[i] = hz[i] * scale;
        sq[i].set(base[i], sr);
        sq[i].ph = 0.13f * (float)i;
    }
}

void Metal::retune(float ratio, float sr)
{
    for (int i = 0; i < 6; ++i)
        sq[i].set(base[i] * ratio, sr);
}

float Metal::tick()
{
    float y = 0.0f;
    for (auto &q : sq)
        y += q.tick();
    return y * (1.0f / 6.0f);
}

/* the six frequencies: the classic analog ones, and a second, more clangorous set (Color) */
static const float METAL_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
static const float METAL_HZ_COLOR[6] = {233.0f, 331.0f, 417.0f, 589.0f, 664.0f, 871.0f};

/* ---------------------------------------------------------------- CYMBAL
 * The metal through two band passes and a high pass. CYM DECAY 0.25 .. 2.4 s. Color: the cymbal's tone, its
 * harmonics (the other set of frequencies, brighter). */
void Cymbal::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    metal.prepare(s, METAL_HZ, tol, s);
    hp1.set(3200.0f, 0.7f, s);
    hp2.set(3200.0f, 0.7f, s);
}

void Cymbal::trigger(const Hit &h, const float *p)
{
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    metal.prepare(sr, col ? METAL_HZ_COLOR : METAL_HZ, tune(), sr);
    /* (its parts and the hit only ever shorten it a little: the longest cymbal rings out as before) */
    env.trigger(expMap(p[P_CYM_DECAY], 0.25f, 2.4f) * std::min(decayK(), 1.0f) * accLen(h, p), sr, 1.0f, 0.0008f);
    bp1.set(col ? 4300.0f : 3500.0f, 1.4f, sr);
    bp2.set(col ? 9200.0f : 7600.0f, 1.1f, sr);
}

float Cymbal::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float m = metal.tick() + 0.12f * rng.bi();
    bp1.tick(m);
    bp2.tick(m);
    hp1.tick(0.8f * bp1.bp + 1.1f * bp2.bp);
    hp2.tick(hp1.hp);
    float y = hp2.hp * env.tick();
    if (env.done())
        on = false;
    return y * amp * levelOf(p[P_CYM_LEVEL]) * 2.8f;
}

/* ---------------------------------------------------------------- COWBELL
 * Two squares (540 and 800 Hz) through a band pass, a fast and a slow decay. No knobs but the level. */
void Cowbell::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    a.set(540.0f * tol, s);
    b.set(800.0f * tol, s);
    bp.set(1050.0f, 1.8f, s);
    lp.setLp(5000.0f, s);
}

void Cowbell::trigger(const Hit &h, const float *p)
{
    on = true;
    amp = hitAmp(h, p);
    a.set(540.0f * tune(), sr);
    b.set(800.0f * tune(), sr);
    fast.trigger(0.012f * decayK(), sr, 0.6f, 0.0003f);
    slow.trigger(0.11f * decayK(), sr, 0.4f, 0.0003f);
}

float Cowbell::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float x = 0.5f * (a.tick() + b.tick());
    bp.tick(x);
    float y = lp.lp(bp.bp * 1.4f + 0.25f * x) * (fast.tick() + slow.tick());
    if (slow.done())
        on = false;
    return y * amp * levelOf(p[P_COW_LEVEL]) * 0.62f;
}

/* ---------------------------------------------------------------- HATS
 * The metal and some noise, high passed and band passed (HATS TONE moves both, for both hats). The closed hat
 * 28 ms (Color: 95 ms), the open one OH DECAY 80 ms .. 1.4 s (Color: the harmonics, the other metal). A closed hat
 * chokes an open one that still rings. */
void Hats::prepare(float s, uint32_t seed)
{
    prepareBase(s, seed);
    metal.prepare(s, METAL_HZ, 1.08f * tol, s);
}

void Hats::trigger(bool isOpen, const Hit &h, const float *p)
{
    float newAmp = hitAmp(h, p);
    bool wasOpen = on && open;
    open = isOpen;
    col = h.color;
    if (open)
        harm = col;                       /* Color on the open hat: the harmonics (for this hit) */
    else if (!wasOpen)
        harm = false;
    metal.prepare(sr, harm ? METAL_HZ_COLOR : METAL_HZ, 1.08f * tune(), sr);
    on = true;
    amp = newAmp;
    float tau = (open ? expMap(p[P_OH_DECAY], 0.08f, 1.4f) : (col ? 0.095f : 0.028f)) * decayK();
    env.trigger(tau, sr, 1.0f, 0.0003f);
}

float Hats::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float tone = p[P_HAT_TONE];
    hp.set(expMap(tone, 4200.0f, 10500.0f), 0.8f, sr);
    bp.set(expMap(tone, 6500.0f, 12500.0f), 0.9f, sr);
    float m = metal.tick() * 0.85f + 0.3f * rng.bi();
    hp.tick(m);
    bp.tick(hp.hp);
    float y = (0.65f * hp.hp + 0.7f * bp.bp) * env.tick();
    if (env.done())
        on = false;
    return y * amp * levelOf(p[open ? P_OH_LEVEL : P_CH_LEVEL]) * 2.3f;
}

/* ---------------------------------------------------------------- FM DRUM
 * Two sines: the modulator (MOD PITCH 25 Hz .. 5 kHz) moves the carrier's phase (CAR PITCH 35 Hz .. 1.5 kHz) by FM
 * AMOUNT, under a faster envelope than the voice's own (DECAY 20 ms .. 1.3 s). Color: a downward sweep of the
 * carrier's pitch. */
void FmDrum::prepare(float s, uint32_t seed) { prepareBase(s, seed); }

void FmDrum::trigger(const Hit &h, const float *p)
{
    carry.hit(on);
    on = true;
    col = h.color;
    amp = hitAmp(h, p);
    phC = phM = 0.0f;
    float d = expMap(p[P_FM_DECAY], 0.02f, 1.3f) * accLen(h, p) * decayK();
    env.trigger(d, sr, 1.0f, 0.0003f);
    modEnv.trigger(d * 0.55f, sr, 1.0f, 0.0002f);
    pitch.trigger(0.035f, sr);
}

float FmDrum::tick(const float *p)
{
    if (!on)
        return 0.0f;
    float fc = expMap(p[P_FM_CAR], 35.0f, 1500.0f) * tune();
    float fm = expMap(p[P_FM_MOD], 25.0f, 5000.0f) * tune();
    float pe = pitch.tick();
    if (col)
        fc *= 1.0f + 3.5f * pe;
    float idx = 9.0f * p[P_FM_AMOUNT] * p[P_FM_AMOUNT] * modEnv.tick();
    adv(phM, fm, sr);
    float mod = std::sin(TAU * phM) * idx;
    adv(phC, fc, sr);
    float y = std::sin(TAU * phC + mod) * env.tick();
    if (env.done())
        on = false;
    return carry.tick(y * amp * levelOf(p[P_FM_LEVEL]) * 0.8f);
}
} // namespace df
