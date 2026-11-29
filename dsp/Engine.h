/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* DRUMFRUIT INSECT's engine, without JUCE: the ten voices, the output distortion and the master level, and the
 * sequencer, which plays the current pattern on the host's clock (its position in quarter notes, its tempo) - so it
 * follows the host's loops and jumps, sample-accurately. Swing, time division and randomness as the Impact does
 * them; a new pattern starts at the end of the one playing. */
#pragma once
#include <atomic>
#include "Voices.h"
#include "Pattern.h"
#include "Fx.h"

namespace df
{
struct Transport {
    bool playing = false;
    double ppq = 0.0;       /* the position, in quarter notes, at the block's first sample */
    double bpm = 120.0;
};

class Engine
{
public:
    void prepare(float sampleRate);
    void reset();
    void setParam(int p, float v) { par[p] = v; }
    /* MIDI CC 74 (0..127, 64 the middle): moves the filter's cutoff around its knob, never pins it */
    void setCc74(int v) { cc74 = v; }
    float param(int p) const { return par[p]; }

    /* an instrument played now (MIDI, a pad); the hats: I_CH / I_OH */
    void play(int inst, Hit h);
    /* render n samples (mono, into both channels when R is given) with the clock at t */
    void process(float *L, float *R, int n, const Transport &t);

    Pattern patterns[NPATTERN];
    /* the step the sequencer is on (for the panel), -1 stopped; what each instrument sounds (0..1) */
    std::atomic<int> stepNow{-1};
    std::atomic<float> meter[NINST] = {};
    int activePattern() const { return active; }

private:
    float sr = 48000.0f;
    float par[NPARAM] = {};
    Kick kick;
    Snare1 sn1;
    Snare2 sn2;
    Tom tomH, tomL;
    Cymbal cym;
    Cowbell cow;
    Hats hats;
    FmDrum fm;
    AdaaTanh dist;
    OnePole distLp, distPre;
    DcBlock dc;
    float gainSm = 0.0f, distMix = 0.0f;
    /* the metronome: a short click on each quarter, higher on the bar's first */
    float clickPh = 0.0f, clickHz = 1600.0f;
    Env clickEnv;
    float lvl[NINST] = {};

    /* the sequencer */
    struct Ev {
        int at;
        uint8_t inst;
        Hit h;
    };
    static constexpr int MAXEV = 512;
    Ev ev[MAXEV];
    int nev = 0;
    int active = 0;
    bool wasPlaying = false;
    Rng seqRng{0x51ED2701u};

    void collect(const Pattern &pat, long long sFrom, long long sTo, double ppq0, double spb);
    void renderOne(float &l, float &r);
    Reverb reverb;
    MasterFilter filter;
    float vibeMix = 0.0f;
    int cc74 = 64;
};
} // namespace df
