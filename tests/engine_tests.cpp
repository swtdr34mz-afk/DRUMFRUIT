/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* DRUMFRUIT INSECT's engine tests, without JUCE: every instrument (with and without Color, accented) at three rates
 * - it sounds, it stays in range, it ends; the kick and the toms in tune; the sequencer - its hits on time, the swing,
 * the polyrhythm, the pattern change at the pattern's end, a host loop jumping back - and the same sound at any
 * buffer size. */
#include <algorithm>
#include "Engine.h"
#include "../src/HostClock.h"
#include "Presets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <memory>

using namespace df;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static std::vector<float> renderHit(float sr, int inst, Hit h, float seconds, Engine &e)
{
    e.prepare(sr);
    e.play(inst, h);
    int n = (int)(sr * seconds);
    std::vector<float> out((size_t)n);
    Transport t;
    for (int i = 0; i < n; i += 256)
        e.process(out.data() + i, nullptr, std::min(256, n - i), t);
    return out;
}

/* the frequency, from the zero crossings in a window */
static float zcFreq(const std::vector<float> &x, float sr, int from, int to)
{
    int c = 0, first = -1, last = -1;
    for (int i = from + 1; i < to; ++i)
        if (x[(size_t)i - 1] < 0 && x[(size_t)i] >= 0) {
            if (first < 0) first = i;
            last = i;
            ++c;
        }
    return c > 1 ? (c - 1) * sr / (float)(last - first) : 0.0f;
}

int main()
{
    auto e = std::make_unique<Engine>();
    const float rates[] = {44100.0f, 48000.0f, 96000.0f};
    for (float sr : rates)
        for (int i = 0; i < NINST; ++i)
            for (int v = 0; v < 3; ++v) {
                Hit h;
                h.color = v == 1;
                h.accent = v == 2;
                auto x = renderHit(sr, i, h, 4.0f, *e);
                float pk = 0, tail = 0;
                bool finite = true;
                for (size_t s = 0; s < x.size(); ++s) {
                    if (!std::isfinite(x[s])) finite = false;
                    pk = std::max(pk, std::fabs(x[s]));
                    if (s > x.size() - (size_t)(sr * 0.2f)) tail = std::max(tail, std::fabs(x[s]));
                }
                CHECK(finite, "%s not finite", INST_NAME[i]);
                CHECK(pk > 0.03f && pk < 0.9f, "%s (%d) at %.0f: peak %.3f", INST_NAME[i], v, sr, pk);
                /* (2.5 %: the analog bus rounds the cymbal's sharpest peaks a little, its tail is the same as before) */
                CHECK(tail < pk * 0.025f, "%s (%d): still %.4f after 4 s", INST_NAME[i], v, tail);
                if (sr == 48000.0f && v == 0) std::printf("  %-10s peak %.3f\n", INST_NAME[i], pk);
            }

    /* the kick in tune: PITCH 0.4 -> 32 * (120/32)^0.4 = 54.1 Hz, after its sweep */
    {
        Engine &en = *e;
        auto x = renderHit(48000.0f, I_KICK, Hit(), 1.0f, en);
        float f = zcFreq(x, 48000.0f, 9600, 19200);
        float want = expMap(0.4f, 32.0f, 120.0f);
        CHECK(std::fabs(f / want - 1.0f) < 0.04f, "kick %.1f Hz, want %.1f", f, want);
        auto y = renderHit(48000.0f, I_TOML, Hit(), 0.6f, en);
        float ft = zcFreq(y, 48000.0f, 7200, 14400), wt = expMap(0.45f, 65.0f, 240.0f);
        CHECK(std::fabs(ft / wt - 1.0f) < 0.05f, "tom low %.1f Hz, want %.1f", ft, wt);
    }

    /* the sequencer: a kick on every quarter, at 120 BPM (one quarter: 24000 samples at 48 kHz) */
    auto onsets = [&](Engine &en, int blk, double startPpq, int samples, std::vector<int> *where) {
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        t.ppq = startPpq;
        std::vector<float> x((size_t)samples);
        for (int i = 0; i < samples; i += blk) {
            int m = std::min(blk, samples - i);
            en.process(x.data() + i, nullptr, m, t);
            t.ppq += m * (120.0 / 60.0 / 48000.0);
        }
        /* an onset: over the threshold after 2000 samples under it */
        if (where) {
            int lastAbove = -100000;
            for (int i = 0; i < samples; ++i)
                if (std::fabs(x[(size_t)i]) > 0.01f) {
                    if (i - lastAbove > 2000) where->push_back(i);
                    lastAbove = i;
                }
        }
        return x;
    };
    {
        Engine &en = *e;
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...x...x...x...");
        en.setParam(P_KICK_DECAY, 0.1f);
        std::vector<int> w;
        onsets(en, 512, 0.0, 96000, &w);
        CHECK(w.size() == 4, "%zu kicks in a bar", w.size());
        for (size_t i = 0; i < w.size(); ++i)
            CHECK(std::abs(w[i] - (int)i * 24000) < 64, "kick %zu at %d", i, w[i]);

        /* the same at any buffer size, sample for sample */
        en.prepare(48000.0f);
        en.patterns[0].setTrack(I_SN1, "....x.......x...");
        en.patterns[0].setTrack(I_CH, "x.x.x.x.x.x.x.x.");
        auto a = onsets(en, 512, 0.0, 96000, nullptr);
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...x...x...x...");
        en.patterns[0].setTrack(I_SN1, "....x.......x...");
        en.patterns[0].setTrack(I_CH, "x.x.x.x.x.x.x.x.");
        auto b = onsets(en, 37, 0.0, 96000, nullptr);
        float diff = 0;
        int firstDiff = -1;
        for (size_t i = 0; i < a.size(); ++i) {
            if (firstDiff < 0 && std::fabs(a[i] - b[i]) > 1e-5f) firstDiff = (int)i;
            diff = std::max(diff, std::fabs(a[i] - b[i]));
        }
        if (firstDiff >= 0) std::printf("  first difference at sample %d\n", firstDiff);
        CHECK(diff < 1e-5f, "buffer size changes the sound: %g", diff);

        /* swing 75 %: the second 16th of each pair moves half a step late */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, ".x..............");
        en.setParam(P_SWING, 1.0f);
        std::vector<int> s;
        onsets(en, 512, 0.0, 48000, &s);
        CHECK(s.size() == 1 && std::abs(s[0] - 9000) < 64, "swung step at %d, want 9000", s.empty() ? -1 : s[0]);

        /* a host loop jumping back: the downbeat plays again */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...............");
        std::vector<int> j1, j2;
        onsets(en, 512, 3.5, 24000, &j1);
        onsets(en, 512, 0.0, 6000, &j2);
        CHECK(j2.size() == 1 && j2[0] < 64, "the loop's downbeat after a jump");

        /* the pattern changes at the end of the one playing */
        en.prepare(48000.0f);
        loadFactoryPatterns(en.patterns);
        en.patterns[1].clear();
        Transport t;
        t.playing = true;
        std::vector<float> x(512);
        for (int i = 0; i < 300; ++i) {
            en.process(x.data(), nullptr, 512, t);
            t.ppq += 512 * (120.0 / 60.0 / 48000.0);
            if (i == 10) en.setParam(P_PATTERN, 1.0f / 63.0f);
            if (i == 20) CHECK(en.activePattern() == 0, "changed before the pattern's end");
        }
        CHECK(en.activePattern() == 1, "did not change at the pattern's end");

        /* every factory pattern: in range, finite */
        for (int p = 0; p < 16; ++p) {
            en.prepare(48000.0f);
            loadFactoryPatterns(en.patterns);
            en.setParam(P_PATTERN, p / 63.0f);
            en.setParam(P_DIST_ON, p & 1 ? 1.0f : 0.0f);
            en.setParam(P_DIST, 1.0f);
            auto y = onsets(en, 512, 0.0, 48000 * 4, nullptr);
            float pk = 0;
            bool fin = true;
            for (float v : y) { pk = std::max(pk, std::fabs(v)); if (!std::isfinite(v)) fin = false; }
            CHECK(fin && pk > 0.1f && pk < 1.2f, "pattern %d (%s): peak %.3f", p, en.patterns[p].name, pk);
        }
    }

    /* VIBE: ORIGINAL is untouched by the sends and the filter; the reverb rings on (stereo) and ends; the filter
     * filters; nothing runs away at the extremes */
    {
        Engine &en = *e;
        auto hit = [&](bool vibe, float send, float cut, int type, float res, float decay, std::vector<float> &L, std::vector<float> &R, float secs) {
            en.prepare(48000.0f);
            en.setParam(P_VIBE, vibe ? 1.0f : 0.0f);
            for (int i = 0; i < NINST; ++i) en.setParam(sendParam(i), send);
            en.setParam(P_FILT_CUT, cut);
            en.setParam(P_FILT_TYPE, type / 2.0f);
            en.setParam(P_FILT_RES, res);
            en.setParam(P_REV_DECAY, decay);
            Hit h;
            en.play(I_SN1, h);
            en.play(I_KICK, h);
            int n = (int)(48000 * secs);
            L.assign((size_t)n, 0.0f);
            R.assign((size_t)n, 0.0f);
            Transport t;
            for (int i = 0; i < n; i += 256) en.process(L.data() + i, R.data() + i, std::min(256, n - i), t);
        };
        auto rms = [](const std::vector<float> &x, size_t a, size_t b) {
            double s = 0; for (size_t i = a; i < b; ++i) s += (double)x[i] * x[i]; return std::sqrt(s / (double)(b - a)); };
        std::vector<float> l0, r0, l1, r1;
        hit(false, 1.0f, 0.1f, 0, 1.0f, 1.0f, l0, r0, 2.0f);
        auto ref = renderHit(48000.0f, I_SN1, Hit(), 0.0f, en);   /* (just a reset) */
        std::vector<float> l2, r2;
        hit(false, 0.0f, 1.0f, 0, 0.0f, 0.5f, l2, r2, 2.0f);
        float d = 0; for (size_t i = 0; i < l0.size(); ++i) d = std::max(d, std::fabs(l0[i] - l2[i]));
        CHECK(d < 1e-6f, "ORIGINAL changed by the VIBE settings: %g", d);
        hit(true, 1.0f, 1.0f, 0, 0.0f, 0.6f, l1, r1, 6.0f);
        float tailDry = (float)rms(l2, 48000, 96000), tailWet = (float)rms(l1, 48000, 96000);
        std::printf("  reverb: early %.4f, 1..2 s %.4f (dry %.5f)\n", (float)rms(l1, 4800, 24000), tailWet, tailDry);
        CHECK(tailWet > 0.002f && tailWet > tailDry * 5.0f, "no reverb tail: %.5f vs %.5f", tailWet, tailDry);
        float sideDiff = 0; for (size_t i = 24000; i < 96000; ++i) sideDiff = std::max(sideDiff, std::fabs(l1[i] - r1[i]));
        CHECK(sideDiff > 0.001f, "the reverb is not stereo");
        CHECK(rms(l1, l1.size() - 24000, l1.size()) < 0.0005, "the reverb does not end: %.5f", rms(l1, l1.size() - 24000, l1.size()));
        /* the low pass closed: the snare's noise gone; the high pass: the kick's body gone */
        std::vector<float> lpL, lpR, hpL, hpR, opL, opR;
        hit(true, 0.0f, 1.0f, 0, 0.0f, 0.5f, opL, opR, 0.5f);
        hit(true, 0.0f, 0.25f, 0, 0.0f, 0.5f, lpL, lpR, 0.5f);
        hit(true, 0.0f, 0.55f, 2, 0.0f, 0.5f, hpL, hpR, 0.5f);
        CHECK(rms(lpL, 0, lpL.size()) < rms(opL, 0, opL.size()) * 0.8, "the low pass does not filter");
        CHECK(rms(hpL, 0, hpL.size()) < rms(opL, 0, opL.size()) * 0.6, "the high pass does not filter");
        for (int ty = 0; ty < 3; ++ty) {
            std::vector<float> xl, xr;
            hit(true, 1.0f, 0.5f, ty, 1.0f, 1.0f, xl, xr, 3.0f);
            float pk = 0; bool fin = true;
            for (float v : xl) { pk = std::max(pk, std::fabs(v)); if (!std::isfinite(v)) fin = false; }
            CHECK(fin && pk < 1.01f, "filter type %d at full resonance: peak %.3f", ty, pk);
        }
        (void)ref;
    }

    /* the panel's live functions: mute, roller (running and stopped), looper, song, at end off, recording */
    {
        Engine &en = *e;
        auto bar = [&](int blocks, double startPpq, std::vector<int> *on) {
            Transport t;
            t.playing = true;
            t.ppq = startPpq;
            std::vector<float> x((size_t)blocks * 512);
            for (int b = 0; b < blocks; ++b) {
                en.process(x.data() + b * 512, nullptr, 512, t);
                t.ppq += 512 * (120.0 / 60.0 / 48000.0);
            }
            if (on) {
                int lastAbove = -100000;
                for (int i = 0; i < (int)x.size(); ++i)
                    if (std::fabs(x[(size_t)i]) > 0.01f) {
                        if (i - lastAbove > 1500) on->push_back(i);
                        lastAbove = i;
                    }
            }
            return x;
        };
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...x...x...x...");
        en.setParam(P_KICK_DECAY, 0.05f);
        en.live.mute = 1u << I_KICK;
        std::vector<int> m;
        bar(187, 0.0, &m);
        CHECK(m.empty(), "a muted kick played (%zu hits)", m.size());
        en.live.mute = 0;

        /* roll the kick in 1/8: 8 hits a bar, its own quarters resting */
        en.prepare(48000.0f);
        en.setParam(P_KICK_DECAY, 0.05f);
        en.live.roll = 1u << I_KICK;
        en.live.rollBeats = 0.5f;
        std::vector<int> r;
        bar(187, 0.0, &r);
        CHECK(r.size() == 8, "roll: %zu hits in a bar, want 8", r.size());
        Transport stopped;
        stopped.bpm = 120.0;
        std::vector<float> y(48000);
        en.prepare(48000.0f);
        en.setParam(P_KICK_DECAY, 0.05f);
        en.live.roll = 1u << I_KICK;
        en.live.rollBeats = 0.5f;
        for (int i = 0; i < 48000; i += 500) en.process(y.data() + i, nullptr, 500, stopped);
        int hits = 0, last = -100000;
        for (int i = 0; i < 48000; ++i) if (std::fabs(y[(size_t)i]) > 0.01f) { if (i - last > 1500) ++hits; last = i; }
        CHECK(hits == 4, "roll while stopped: %d hits in a second, want 4", hits);
        en.live.roll = 0;

        /* the looper: one beat long from the downbeat: the kick on each beat, the snare on 2 never */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...............");
        en.patterns[0].setTrack(I_SN1, "....x...........");
        en.setParam(P_KICK_DECAY, 0.05f);
        en.setParam(P_SN1_DECAY, 0.0f);
        en.live.loop = true;
        en.live.loopBeats = 1.0f;
        std::vector<int> lp;
        bar(187, 0.0, &lp);
        CHECK(lp.size() == 4, "looper: %zu hits in a bar, want 4 (the downbeat looped)", lp.size());
        en.live.loop = false;

        /* the song: A01 then A02 (empty) then A01 ... - a kick only every other bar */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "x...............");
        en.patterns[1].clear();
        en.setParam(P_KICK_DECAY, 0.05f);
        en.live.songOn = true;
        en.live.song[0] = 0;
        en.live.song[1] = 1;
        en.live.songLen = 2;
        std::vector<int> sg;
        bar(750, 0.0, &sg);
        CHECK(sg.size() == 2, "song: %zu downbeats in four bars, want 2", sg.size());
        en.live.songOn = false;
        en.live.songLen = 0;

        /* at end off: the new pattern at once */
        en.prepare(48000.0f);
        loadFactoryPatterns(en.patterns);
        en.live.atEnd = false;
        Transport t2;
        t2.playing = true;
        std::vector<float> z(512);
        en.process(z.data(), nullptr, 512, t2);
        en.setParam(P_PATTERN, 3.0f / 63.0f);
        t2.ppq += 512 * (120.0 / 60.0 / 48000.0);
        en.process(z.data(), nullptr, 512, t2);
        CHECK(en.activePattern() == 3, "at end off: still on %d", en.activePattern());
        en.live.atEnd = true;

        /* recording: a hit a little late lands on its step (quantized) or keeps its timing (shift) */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        Transport t3;
        t3.playing = true;
        en.process(z.data(), nullptr, 512, t3);
        Hit hh;
        hh.accent = true;
        CHECK(en.record(I_SN2, hh, 1.06, true), "record refused");
        CHECK(en.patterns[0].s[I_SN2][4].f == (S_ON | S_ACC) && en.patterns[0].s[I_SN2][4].shift == 0, "quantized record");
        en.record(I_FM, Hit(), 1.06, false);
        CHECK(en.patterns[0].s[I_FM][4].shift == 24, "unquantized record: shift %d", en.patterns[0].s[I_FM][4].shift);

        /* a track's own randomness: that track varies, the others not */
        en.prepare(48000.0f);
        en.patterns[0].clear();
        en.patterns[0].setTrack(I_KICK, "xxxxxxxxxxxxxxxx");
        en.patterns[0].trackRandom[I_KICK] = 100;
        std::vector<int> rk;
        en.setParam(P_KICK_DECAY, 0.0f);
        bar(375, 0.0, &rk);
        CHECK(rk.size() > 8 && rk.size() < 30, "track random: %zu kicks of 32", rk.size());
    }

    /* clicks: the output distortion and the master moved while a kick and a low tom ring (DIST up and down, DIST on
       and off, MASTER). Measured as the hiss of the change (the 2nd difference's energy in 0.7 ms windows) in its
       first 15 ms against the sound's usual (the brighter of before and after, or a quarter of its loudest burst
       before or after) - a click stands out */
    {
        struct Ev { const char *what; int p; float from, to; bool on; };
        const Ev evs[] = {{"DIST up", P_DIST, 0.1f, 1.0f, true}, {"DIST down", P_DIST, 1.0f, 0.1f, true},
                          {"DIST ON", P_DIST_ON, 0.0f, 1.0f, false}, {"DIST OFF", P_DIST_ON, 1.0f, 0.0f, true},
                          {"MASTER", P_MASTER, 0.9f, 0.3f, false}};
        float worst = 0.0f;
        const char *worstWhat = "";
        for (const auto &ev : evs) {
            Engine &en = *e;
            en.prepare(48000.0f);
            for (int p = 0; p < NPARAM; ++p) en.setParam(p, PARAMS[p].def);
            en.setParam(P_DIST_ON, ev.on ? 1.0f : 0.0f);
            en.setParam(ev.p, ev.from);
            std::vector<float> x(48000);
            Transport t;
            en.play(I_KICK, Hit());
            en.play(I_TOML, Hit());
            int at = 0;
            for (; at < 4800; at += 64) en.process(x.data() + at, nullptr, 64, t);
            en.setParam(ev.p, ev.to);
            for (; at < 9600; at += 64) en.process(x.data() + at, nullptr, 64, t);
            const int W = 32;
            auto hf = [&](int w) { double s = 0; for (int i = w * W + 2; i < (w + 1) * W; i++) { float a = x[i] - 2 * x[i - 1] + x[i - 2]; s += a * a; } return s; };
            std::vector<double> before, later;
            for (int w = 2400 / W; w < 4800 / W; w++) before.push_back(hf(w));
            double bmax = *std::max_element(before.begin(), before.end());
            for (int w = (4800 + 1440) / W; w < 9600 / W; w++) later.push_back(hf(w));
            double lmax = *std::max_element(later.begin(), later.end());
            std::nth_element(before.begin(), before.begin() + before.size() / 2, before.end());
            std::nth_element(later.begin(), later.begin() + later.size() / 2, later.end());
            double burst = 0;
            for (int w = 4800 / W; w < (4800 + 720) / W; w++) burst = std::max(burst, hf(w));
            double usual = std::max({later[later.size() / 2], before[before.size() / 2], bmax / 4, lmax / 4}) + 1e-12;   /* (full DIST makes the kick almost square: its edges are its sound) */
            float ratio = (float)(burst / usual);
            std::printf("  click %-10s %.1f x\n", ev.what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = ev.what; }
        }
        std::printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        CHECK(worst < 8.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat, worst);
    }
    /* parameter locks (STUDIO): a step's pitch lock plays the kick higher, a decay lock shorter, the next plain hit as
       the knob; every voice's locks stay finite */
    {
        Engine &en = *e;
        auto plain = renderHit(48000.0f, I_KICK, Hit(), 1.0f, en);
        Hit hp;
        hp.lk[0] = lockByte(0.9f);
        auto high = renderHit(48000.0f, I_KICK, hp, 1.0f, en);
        float f0 = zcFreq(plain, 48000.0f, 9600, 19200), f1 = zcFreq(high, 48000.0f, 9600, 19200);
        CHECK(f1 > f0 * 1.3f, "pitch lock: kick %.1f Hz, locked %.1f Hz", f0, f1);
        Hit hd;
        hd.lk[1] = lockByte(0.02f);
        auto shrt = renderHit(48000.0f, I_KICK, hd, 1.0f, en);
        double ep = 0, es = 0;
        for (int i = 24000; i < 48000; ++i) { ep += (double)plain[(size_t)i] * plain[(size_t)i]; es += (double)shrt[(size_t)i] * shrt[(size_t)i]; }
        CHECK(es < ep * 0.1, "decay lock: tail %g, locked %g", ep, es);
        auto again = renderHit(48000.0f, I_KICK, Hit(), 1.0f, en);
        float fa = zcFreq(again, 48000.0f, 9600, 19200);
        CHECK(std::fabs(fa / f0 - 1.0f) < 0.03f, "after a locked hit, a plain one: %.1f Hz (the knob %.1f)", fa, f0);
        for (int i = 0; i < NINST; ++i)
            for (float v : {0.0f, 1.0f}) {
                Hit h;
                for (int k = 0; k < NLOCK; ++k) h.lk[k] = LOCK_PARAM[i][k] >= 0 ? lockByte(v) : 0;
                auto x = renderHit(48000.0f, i, h, 0.5f, en);
                bool fin = true;
                for (float q : x) fin = fin && std::isfinite(q) && std::fabs(q) < 4.0f;
                CHECK(fin, "%s locked at %g: not finite", INST_NAME[i], v);
            }
    }
    /* THE CLOCK (src/HostClock.h) with the engine: a DAW's position as it is really told - rounded to ticks, jittering -
     * and a one-bar loop going round inside a block: every step once, a song goes on */
    for (int host = 0; host < 3; ++host)
        for (int blk : {64, 441, 1024})
            for (double bpm : {120.0, 133.7})
                for (int mode = 0; mode < 2; ++mode) {
                    auto ep = std::make_unique<Engine>();
                    Engine &e = *ep;
                    e.prepare(48000.0f);
                    for (int p = 0; p < NPARAM; ++p)
                        e.setParam(p, PARAMS[p].def);
                    for (int s = 0; s < 16; s += mode ? 4 : 1)
                        e.patterns[0].s[0][s].f = e.patterns[1].s[1][s].f = S_ON;
                    e.live.songOn = mode == 1, e.live.songLen = 2;
                    e.live.song[0] = 0, e.live.song[1] = 1;
                    HostClock clk;
                    std::vector<float> l((size_t)blk), r((size_t)blk);
                    double at = 0.0, all = 0.0;
                    uint32_t rnd = 1;
                    const double len = bpm / 60.0 * blk / 48000.0;
                    while (all < 63.6) {
                        rnd = rnd * 1664525u + 1013904223u;
                        const double told = host == 0 ? std::round(at * 960.0) / 960.0 : host == 1 ? std::max(0.0, at + ((rnd >> 8) / 16777216.0 - 0.5) * 0.002) : at;
                        clk.block(true, told, len, blk / 2400.0);
                        if (clk.jumped)
                            e.rebase(clk.lap);
                        Transport t;
                        t.playing = true, t.bpm = bpm, t.ppq = clk.from, t.end = clk.to;
                        e.process(l.data(), r.data(), blk, t);
                        at += len, all += len;
                        if (host == 2 && at >= 4.0 - 1e-9)
                            at = std::max(0.0, at - 4.0);
                    }
                    const int a = (int)e.fired[0].load(), b = (int)e.fired[1].load(), want = (int)std::ceil(all / (mode ? 1.0 : 0.25) - 1e-9);
                    CHECK(a + b == want, "clock: host %d block %d bpm %.1f mode %d: %d hits for %d", host, blk, bpm, mode, a + b, want);
                    CHECK(!mode || std::abs(a - b) <= 4, "clock: host %d block %d bpm %.1f: the song plays %d of A, %d of B", host, blk, bpm, a, b);
                }
    /* a new hit while the old one still sounds: the drums that start their waves from rest go on from the old hit's last
     * sample (the kick's own click is most of its limit); a file on SAMPLE too */
    for (int color = 0; color < 2; ++color)
        for (int file = 0; file < 2; ++file)
            for (auto [inst, limit] : {std::pair<int, float>{I_KICK, 0.16f}, {I_SN2, 0.06f}, {I_TOMH, 0.03f}, {I_TOML, 0.03f}, {I_FM, 0.02f}}) {
                static SampleData sine;
                sine.d.resize(48000);
                for (size_t i = 0; i < sine.d.size(); ++i) sine.d[i] = 0.7f * std::sin((float)i * 0.0072f);
                float worst = 0.0f, level = 0.0f;
                for (int off = 0; off < 100; ++off) {
                    auto e = std::make_unique<Engine>();
                    e->prepare(48000.0f);
                    if (file) e->samples[inst].store(&sine);
                    Hit h;
                    h.color = color == 1;
                    float l = 0.0f, r = 0.0f;
                    e->play(inst, h);
                    for (int i = 0; i < 2400 + off * 9; ++i) e->process(&l, &r, 1, Transport());
                    const float before = l;
                    e->play(inst, h);
                    e->process(&l, &r, 1, Transport());
                    worst = std::max(worst, std::fabs(l - before));
                    level = std::max(level, std::fabs(before));
                }
                CHECK(level > 0.05f && worst < limit, "%s hit again (color %d, file %d): a jump of %.3f (the old hit at %.3f)", INST_NAME[inst], color, file, worst, level);
            }
    if (fails) { std::printf("%d failed\n", fails); return 1; }
    std::printf("all engine tests passed\n");
    return 0;
}
