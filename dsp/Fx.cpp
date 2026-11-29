/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Fx.h"

namespace df
{
/* ------------------------------------------------------------------------------------------- Reverb */
void Reverb::prepare(float sampleRate)
{
    sr = sampleRate;
    /* the lines (ms): mutually prime-ish, 30..75 ms: a mid-sized room */
    static const float MS[NL] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.3f, 73.1f};
    static const float DMS[ND] = {4.7f, 3.6f, 12.7f, 9.3f};
    for (int i = 0; i < NL; ++i) {
        len[i] = (int)(MS[i] * 0.001f * sr) + 4;
        line[i].assign((size_t)len[i] + 8, 0.0f);
    }
    for (int i = 0; i < ND; ++i) {
        dlen[i] = (int)(DMS[i] * 0.001f * sr) + 1;
        diff[i].assign((size_t)dlen[i], 0.0f);
    }
    plen = (int)(0.012f * sr) + 1;            /* the predelay: 12 ms */
    pre.assign((size_t)plen, 0.0f);
    dampC = std::exp(-TAU * 5500.0f / sr);
    lfoInc = 0.37f / sr;
    decayNow = -1.0f;
    reset();
    setDecay(0.5f);
}

void Reverb::reset()
{
    for (auto &l : line)
        std::fill(l.begin(), l.end(), 0.0f);
    for (auto &d : diff)
        std::fill(d.begin(), d.end(), 0.0f);
    std::fill(pre.begin(), pre.end(), 0.0f);
    for (int i = 0; i < NL; ++i)
        pos[i] = 0, damp[i] = 0.0f;
    for (int i = 0; i < ND; ++i)
        dpos[i] = 0;
    ppos = 0;
    lfo = 0.0f;
}

void Reverb::setDecay(float decay)
{
    if (std::fabs(decay - decayNow) < 1e-4f)
        return;
    decayNow = decay;
    float rt60 = expMap(decay, 0.3f, 8.0f);
    for (int i = 0; i < NL; ++i)
        gain[i] = std::pow(10.0f, -3.0f * ((float)(len[i] - 4) / sr) / rt60);
}

float Reverb::read(int i, float delay) const
{
    float rp = (float)pos[i] - delay;
    const int n = (int)line[i].size();
    while (rp < 0.0f)
        rp += (float)n;
    int i0 = (int)rp;
    float f = rp - (float)i0;
    int i1 = i0 + 1 >= n ? 0 : i0 + 1;
    return line[i][(size_t)i0] * (1.0f - f) + line[i][(size_t)i1] * f;
}

void Reverb::tick(float in, float &outL, float &outR)
{
    /* the predelay, then four allpass diffusers: the first reflections smeared into a dense wash */
    float x = pre[(size_t)ppos];
    pre[(size_t)ppos] = in;
    if (++ppos >= plen)
        ppos = 0;
    for (int d = 0; d < ND; ++d) {
        float &z = diff[d][(size_t)dpos[d]];
        float v = x - 0.6f * z;
        float y = z + 0.6f * v;
        z = v;
        if (++dpos[d] >= dlen[d])
            dpos[d] = 0;
        x = y;
    }
    /* the network: each line read (two of them moving slowly: no metallic ringing), damped, mixed (Hadamard) */
    lfo += lfoInc;
    if (lfo >= 1.0f)
        lfo -= 1.0f;
    float m = std::sin(TAU * lfo);
    float o[NL];
    for (int i = 0; i < NL; ++i) {
        float dl = (float)(len[i] - 4);
        if (i == 2)
            dl += 9.0f * sr / 48000.0f * m;
        else if (i == 5)
            dl -= 7.0f * sr / 48000.0f * m;
        float v = read(i, dl);
        damp[i] = v + dampC * (damp[i] - v);
        o[i] = damp[i] * gain[i];
    }
    /* the 8x8 Hadamard, in three butterflies */
    for (int s = 1; s < NL; s <<= 1)
        for (int i = 0; i < NL; i += 2 * s)
            for (int j = i; j < i + s; ++j) {
                float a = o[j], b = o[j + s];
                o[j] = a + b;
                o[j + s] = a - b;
            }
    const float norm = 0.35355339f;           /* 1 / sqrt(8) */
    for (int i = 0; i < NL; ++i) {
        line[i][(size_t)pos[i]] = o[i] * norm + x * (i & 1 ? -0.5f : 0.5f);
        if (++pos[i] >= (int)line[i].size())
            pos[i] = 0;
    }
    outL = (damp[0] - damp[2] + damp[4] - damp[6]) * 0.9f;
    outR = (damp[1] - damp[3] + damp[5] - damp[7]) * 0.9f;
}

/* -------------------------------------------------------------------------------------- MasterFilter */
void MasterFilter::prepare(float sampleRate)
{
    sr = sampleRate;
    reset();
}

void MasterFilter::reset()
{
    for (int c = 0; c < 2; ++c)
        a[c].reset(), b[c].reset();
    cutSm = cutWant;
}

void MasterFilter::set(int t, float cutoff, float resonance)
{
    type = t < 0 || t >= NTYPE ? LP : t;
    cutWant = clampf(cutoff, 0.0f, 1.0f);
    res = clampf(resonance, 0.0f, 1.0f);
}

void MasterFilter::tick(float &l, float &r)
{
    /* the cutoff glides (about 5 ms): a sweep without steps; set again only when it moved */
    float before = cutSm;
    cutSm += (cutWant - cutSm) * 0.004f;
    if (std::fabs(cutSm - before) > 1e-6f || a[0].g == 0.0f) {
        float fc = expMap(cutSm, 20.0f, 20000.0f);
        float q1 = 0.55f + 9.0f * res * res, q2 = 0.54f;
        float qb = 0.7f + 7.0f * res * res;
        for (int c = 0; c < 2; ++c) {
            a[c].set(fc, type == BP ? qb : q1, sr);
            b[c].set(fc, q2, sr);
        }
    }
    float *ch[2] = {&l, &r};
    for (int c = 0; c < 2; ++c) {
        float x = *ch[c];
        a[c].tick(x);
        if (type == BP) {
            *ch[c] = a[c].bp * (1.0f + res);
            continue;
        }
        float y1 = type == LP ? a[c].lp : a[c].hp;
        b[c].tick(y1);
        *ch[c] = type == LP ? b[c].lp : b[c].hp;
    }
}
} // namespace df
