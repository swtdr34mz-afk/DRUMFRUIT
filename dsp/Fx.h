/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The VIBE mode's two effects (not on the Impact): the reverb the instruments send to (an eight-line feedback delay
 * network after four diffusers: dense, stereo, a little moving, its highs damped as a room's are) and the master
 * filter after it (low pass and high pass 24 dB, band pass 12 dB; resonance; its cutoff smoothed: sweepable). */
#pragma once
#include <vector>
#include "Dsp.h"

namespace df
{
class Reverb
{
public:
    void prepare(float sampleRate);
    void reset();
    /* decay: 0..1 (0.3 .. 8 s); one sample in, two out */
    void setDecay(float decay);
    void tick(float in, float &outL, float &outR);

private:
    static constexpr int NL = 8, ND = 4;
    float sr = 48000.0f;
    std::vector<float> line[NL], diff[ND], pre;
    int len[NL] = {}, dlen[ND] = {}, pos[NL] = {}, dpos[ND] = {}, plen = 0, ppos = 0;
    float gain[NL] = {}, damp[NL] = {}, dampC = 0.0f, lfo = 0.0f, lfoInc = 0.0f;
    float decayNow = -1.0f;
    float read(int i, float delay) const;
};

class MasterFilter
{
public:
    enum Type { LP, BP, HP, NTYPE };
    void prepare(float sampleRate);
    void reset();
    /* cutoff 0..1 (20 Hz .. 20 kHz), resonance 0..1 */
    void set(int type, float cutoff, float resonance);
    void tick(float &l, float &r);

private:
    float sr = 48000.0f, cutSm = 1.0f, cutWant = 1.0f, res = 0.0f;
    int type = LP;
    Svf a[2], b[2];
};
} // namespace df
