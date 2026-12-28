/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* DRUMFRUIT INSECT's engine, without JUCE: the ten voices, the output distortion and the master level, and the
 * sequencer, which plays the current pattern on the host's clock (its position in quarter notes, its tempo) - so it
 * follows the host's loops and jumps, sample-accurately. Swing, time division and randomness as the Impact does
 * them; a new pattern starts at the end of the one playing. */
#pragma once
#include <atomic>
#include <vector>
#include <cmath>
#include "Voices.h"
#include "Pattern.h"
#include "../common/SwtdLead.h"
#include "Fx.h"

namespace df
{
/* what the panel does to the sequencer live (set before each block) */
struct Live {
    uint32_t mute = 0;          /* instruments silenced (the mute group, or all outside the solo group) */
    uint32_t roll = 0;          /* instruments rolled (the roller strip held): their tracks' own events rest */
    float rollBeats = 0.25f;    /* the roll's rate, in quarter notes */
    bool loop = false;          /* the looper strip held */
    float loopBeats = 1.0f;     /* its length */
    bool atEnd = true;          /* a new pattern at the end of the one playing (else at once) */
    bool songOn = false;        /* SONG: the chain plays, a pattern after the other */
    int song[16] = {};
    int songLen = 0;
    bool rec = false;           /* recording: the rolls go into the pattern too */
};

struct Transport {
    bool playing = false;
    double ppq = 0.0;       /* the position, in quarter notes, at the block's first sample */
    double bpm = 120.0;
    double end = std::nan("");   /* where the block ends (NaN: from the tempo): the next one starts exactly there */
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
    /* A HOST LEADS (D4WN's BEAT, SWTD Link): it says with a note when a step of a pattern plays; the step's accent, Color,
       repeats, locks, shift and swing come from here. beats: the note's place in the song. false: the pattern has no hit
       there (the caller plays a plain one) */
    bool led = false;
    bool hostHit(int inst, int pattern, double beats);
    /* the DAW went back a loop of so many beats (0: it jumped elsewhere): the song and a pattern change go on */
    void rebase(double beats);
    /* render n samples (mono, into both channels when R is given) with the clock at t */
    void process(float *L, float *R, int n, const Transport &t);

    Pattern patterns[NPATTERN];
    /* the step the sequencer is on (for the panel), -1 stopped; what each instrument sounds (0..1) */
    std::atomic<int> stepNow{-1};
    std::atomic<long long> stepCount{-1};
    /* SAMPLE: a drum can play a sound file of the user's instead of its circuit (as in T000R!). The data is set from
       the message thread and kept alive by its owner; nullptr: the circuit */
    std::atomic<const SampleData *> samples[NINST] = {};
    struct SamplePlay {
        const SampleData *s = nullptr;
        double pos = 0.0;
        float t = 0.0f, vel = 0.0f, acc = 0.0f, fade = 1.0f;
        bool on = false;
        Carry carry;   /* (hit again while it plays: the old one fades out under the new) */
    } splay[NINST];
    float chokeK = 0.995f;   /* (a sample's step of the open hat's choke: 4 ms at every rate) */
    float sampleTick(int inst);
    /* the separate outputs: a drum with one goes there (dry: before the distortion, VIBE and its send) and not into the
       main mix; nullptr: in the mix. sepAt: where process()'s first sample lands in them */
    float *sep[NINST] = {};
    int sepAt = 0;
    bool sepOnly = false;   /* a drum on its own output leaves the main mix (OUTS: SPLIT); off: it stays in it too */   /* the steps since the start: each track (polyrhythm) wraps it at its own length */
    std::atomic<float> meter[NINST] = {};
    std::atomic<uint32_t> fired[NINST] = {};   /* the sequencer's hits on each instrument so far (for the clock's test) */
    int activePattern() const { return active; }
    Live live;
    /* a hit recorded into the playing pattern, at ppq (quantized to its step, or its timing kept as the step's
     * shift); false if the sequencer is not running */
    bool record(int inst, const Hit &h, double ppq, bool quantize);
    /* where the sequencer is (quarter notes, after the looper), for recording */
    double positionNow() const { return posNow; }
    /* the sequencer's hits, written down (for the pattern dragged out as MIDI): when (samples since the log was
     * set), which instrument, how. Null: nothing written. */
    struct Logged {
        long long at;
        int inst;
        Hit h;
    };
    std::vector<Logged> *log = nullptr;
    long long logPos = 0;

private:
    float sr = 48000.0f;
    float par[NPARAM] = {};
    /* the parameter locks each voice's last hit brought (STUDIO), and which hat was hit last (they share a circuit) */
    uint8_t lockNow[NINST][NLOCK] = {};
    int lastHat = I_CH;
    bool anyLock(int i) const
    {
        for (uint8_t v : lockNow[i])
            if (v)
                return true;
        return false;
    }
    void lockOn(int inst, float *keep);
    void lockOff(int inst, const float *keep);
    float lockedParam(int inst, int p) const;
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
    float distG = 0.0f, distK = 0.002f;     /* DIST's drive, gliding (15 ms) */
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

    /* the block: its first beat, beats a sample, samples; shift: the real clock minus the pattern's (the looper) */
    struct Span {
        double ppq0, spb, shift;
        int n;
    };
    void collect(const Pattern &pat, double from, double to, const Span &b);
    void sequence(double from, double to, const Span &b);
    swtd::LeadGrid grid;
    swtd::LeadQueue<Hit> due;
    bool loopActive = false;
    double loopStart = 0.0, lastSwitch = -1.0, posNow = 0.0, rollCtr = 0.0;
    uint32_t lastRoll = 0;
    int songPos = 0;
    bool running = false;
    void renderOne(float &l, float &r, int s);
    Reverb reverb;
    MasterFilter filter;
    float vibeMix = 0.0f;
    /* the analog bus: the summing amp's top end (it rolls off gently), and its hiss while the machine plays */
    OnePole busLp;
    float busAct = 0.0f;
    Rng hiss{0xA11A1065u};
    int cc74 = 64;
};
} // namespace df
