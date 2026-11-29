/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Engine.h"
#include <cstring>

namespace df
{
void Pattern::setTrack(int track, const char *txt)
{
    for (int i = 0; i < MAXSTEP; ++i)
        s[track][i] = Step();
    for (int i = 0; txt[i] && i < MAXSTEP; ++i) {
        Step &st = s[track][i];
        switch (txt[i]) {
        case 'x': st.f = S_ON; break;
        case 'X': st.f = S_ON | S_ACC; break;
        case 'c': st.f = S_ON | S_COL; break;
        case 'C': st.f = S_ON | S_ACC | S_COL; break;
        case '2': case '3': case '4': st.f = S_ON; st.rep = (uint8_t)(txt[i] - '0'); break;
        case '-': st.f = S_ON; st.shift = 25; break;
        default: break;
        }
    }
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    for (int p = 0; p < NPARAM; ++p)
        par[p] = PARAMS[p].def;
    reset();
}

/* every voice silent and as built (the same seeds: the same "components" each time) */
void Engine::reset()
{
    kick = Kick();
    sn1 = Snare1();
    sn2 = Snare2();
    tomH = Tom();
    tomL = Tom();
    cym = Cymbal();
    cow = Cowbell();
    hats = Hats();
    fm = FmDrum();
    kick.prepare(sr, 0x1001u);
    sn1.prepare(sr, 0x2002u);
    sn2.prepare(sr, 0x3003u);
    tomH.prepare(sr, 0x4004u, true);
    tomL.prepare(sr, 0x5005u, false);
    cym.prepare(sr, 0x6006u);
    cow.prepare(sr, 0x7007u);
    hats.prepare(sr, 0x8008u);
    fm.prepare(sr, 0x9009u);
    dist.reset();
    distLp.setLp(9500.0f, sr);
    distPre.setLp(60.0f, sr);
    distLp.reset();
    distPre.reset();
    dc.set(sr);
    dc.reset();
    reverb.prepare(sr);
    filter.prepare(sr);
    vibeMix = par[P_VIBE] >= 0.5f ? 1.0f : 0.0f;
    wasPlaying = false;
    nev = 0;
    for (auto &l : lvl)
        l = 0.0f;
    gainSm = par[P_MASTER] * par[P_MASTER] * 2.0f;
    distMix = par[P_DIST_ON] >= 0.5f ? 1.0f : 0.0f;
}

void Engine::play(int inst, Hit h)
{
    int cp = colorParam(inst);
    if (cp >= 0 && par[cp] >= 0.5f)
        h.color = true;
    if (!hasColor(inst))
        h.color = false;
    switch (inst) {
    case I_KICK: kick.trigger(h, par); break;
    case I_SN1: sn1.trigger(h, par); break;
    case I_SN2: sn2.trigger(h, par); break;
    case I_TOMH: tomH.trigger(h, par); break;
    case I_TOML: tomL.trigger(h, par); break;
    case I_CYM: cym.trigger(h, par); break;
    case I_COW: cow.trigger(h, par); break;
    case I_CH: hats.trigger(false, h, par); break;
    case I_OH: hats.trigger(true, h, par); break;
    case I_FM: fm.trigger(h, par); break;
    default: break;
    }
}

namespace
{
/* a number from a step's place, its track and the pass: the same each time that step is looked at */
inline float hash01(long long k, int tr, uint32_t seed)
{
    const uint64_t m1 = 0x9E3779B97F4A7C15u, m2 = 0xC2B2AE3D27D4EB4Fu;
    uint64_t x = ((uint64_t)k * m1) ^ ((uint64_t)(tr + 1) * m2) ^ (uint64_t)seed;
    x ^= x >> 31;
    x *= (uint64_t)0xBF58476D1CE4E5B9u;
    x ^= x >> 27;
    x *= (uint64_t)0x94D049BB133111EBu;
    x ^= x >> 31;
    return (float)(x >> 40) * (1.0f / 16777216.0f);
}
inline int posMod(long long a, int m)
{
    long long r = a % m;
    return (int)(r < 0 ? r + m : r);
}
} // namespace

void Engine::collect(const Pattern &pat, long long sFrom, long long sTo, double ppq0, double spb)
{
    const double from = ppq0 + sFrom * spb, to = ppq0 + sTo * spb;
    const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
    const float gSwing = swingOf(par[P_SWING]);
    const float rnd = par[P_RANDOM];
    long long k0 = (long long)std::floor(from / sb) - 2, k1 = (long long)std::floor(to / sb) + 1;
    for (int tr = 0; tr < NINST; ++tr) {
        int len = std::max(1, (int)pat.lengthOf(tr));
        float sw = pat.trackSwing[tr] ? std::max(gSwing, pat.trackSwing[tr] / 100.0f) : gSwing;
        for (long long k = k0; k <= k1; ++k) {
            const Step &st = pat.s[tr][posMod(k, len)];
            bool hit = (st.f & S_ON) != 0;
            bool acc = (st.f & S_ACC) != 0;
            float vel = 1.0f;
            if (rnd > 0.0f) {
                float r1 = hash01(k, tr, 0xA1u), r2 = hash01(k, tr, 0xB2u), r3 = hash01(k, tr, 0xC3u);
                if (hit && r1 < rnd * 0.5f)
                    hit = false;
                else if (!hit && r1 < rnd * 0.3f)
                    hit = true, acc = false;
                if (r2 < rnd * 0.3f)
                    acc = !acc;
                vel = 1.0f - rnd * 0.6f * r3;
            }
            if (!hit)
                continue;
            double base = (double)k * sb;
            if (k & 1)
                base += (sw - 0.5) * 2.0 * sb;
            base += st.shift / 100.0 * sb;
            int r = std::max(1, (int)st.rep);
            for (int j = 0; j < r; ++j) {
                double tt = base + j * sb / r;
                /* its sample: the first one at or after its time; it belongs to the block that holds that sample */
                long long at = (long long)std::ceil((tt - ppq0) / spb - 1e-6);
                if (at < sFrom || at >= sTo || nev >= MAXEV)
                    continue;
                Ev &e = ev[nev++];
                e.at = (int)at;
                e.inst = (uint8_t)tr;
                e.h.vel = j ? vel * 0.8f : vel;
                e.h.accent = acc && j == 0;
                e.h.color = (st.f & S_COL) != 0;
            }
        }
    }
}

void Engine::renderOne(float &outL, float &outR)
{
    float y[NINST];
    y[I_KICK] = kick.tick(par);
    y[I_SN1] = sn1.tick(par);
    y[I_SN2] = sn2.tick(par);
    y[I_TOMH] = tomH.tick(par);
    y[I_TOML] = tomL.tick(par);
    y[I_CYM] = cym.tick(par);
    y[I_COW] = cow.tick(par);
    float hy = hats.tick(par);
    y[I_CH] = hats.open ? 0.0f : hy;
    y[I_OH] = hats.open ? hy : 0.0f;
    y[I_FM] = fm.tick(par);
    float sum = 0.0f, send = 0.0f;
    for (int i = 0; i < NINST; ++i) {
        y[i] *= 0.6f;                  /* the mix's headroom: ten drums at once stay in range */
        sum += y[i];
        float sv = par[sendParam(i)];
        send += y[i] * sv * sv;
        float a = std::fabs(y[i]);
        lvl[i] = a > lvl[i] ? a : lvl[i] * 0.9997f;
    }
    /* the output distortion, tuned for drums: a little bias (even harmonics), the lows kept out of its input a
     * little (the kick stays round), its fizz above 9.5 kHz taken off; it fades in and out when switched */
    float g = expMap(par[P_DIST], 2.2f, 60.0f);
    float lowCut = distPre.lp(sum);
    float x = (sum - 0.35f * lowCut) * g + 0.12f;
    float d = (dist.tick(x) - 0.119427f);
    d = distLp.lp(d) * 0.62f + 0.3f * lowCut;
    float want = par[P_DIST_ON] >= 0.5f ? 1.0f : 0.0f;
    distMix += (want - distMix) * 0.002f;
    float o = sum + (d - sum) * distMix;
    o = dc.tick(o);
    float l = o, r = o;
    /* VIBE: the reverb (the sends, after the distortion's dry mix) and the master filter over it all; ORIGINAL:
     * neither (they fade out, and once out the dry signal passes untouched) */
    float vw = par[P_VIBE] >= 0.5f ? 1.0f : 0.0f;
    vibeMix += (vw - vibeMix) * 0.002f;
    if (vibeMix < 1e-4f && vw == 0.0f)
        vibeMix = 0.0f;
    if (vibeMix > 0.0f) {
        float rl, rr;
        reverb.setDecay(par[P_REV_DECAY]);
        reverb.tick(send, rl, rr);
        float ret = par[P_REV_RETURN];
        float wl = l + rl * ret * ret * 1.4f, wr = r + rr * ret * ret * 1.4f;
        float cut = clampf(par[P_FILT_CUT] + (float)(cc74 - 64) / 127.0f, 0.0f, 1.0f);
        filter.set(stepOf(P_FILT_TYPE, par[P_FILT_TYPE]), cut, par[P_FILT_RES]);
        filter.tick(wl, wr);
        l += (wl - l) * vibeMix;
        r += (wr - r) * vibeMix;
    }
    float gt = par[P_MASTER] * par[P_MASTER] * 2.0f;
    gainSm += (gt - gainSm) * 0.002f;
    /* the output stage: clean up to 0.7, then a soft knee to 1.0 (a crowd of hits saturates, never clips) */
    auto stage = [](float v) {
        float a = std::fabs(v);
        return a > 0.7f ? std::copysign(0.7f + 0.3f * std::tanh((a - 0.7f) / 0.3f), v) : v;
    };
    outL = stage(l * gainSm);
    outR = stage(r * gainSm);
}

void Engine::process(float *L, float *R, int n, const Transport &t)
{
    nev = 0;
    if (t.playing && t.bpm > 1.0) {
        const double spb = t.bpm / 60.0 / sr;      /* quarter notes per sample */
        const double ppq0 = t.ppq;
        const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
        int want = stepOf(P_PATTERN, par[P_PATTERN]);
        if (!wasPlaying)
            active = want;
        const Pattern &cur = patterns[active];
        int master = cur.length;
        if (cur.poly)
            for (int i = 0; i < NINST; ++i)
                master = std::max(master, (int)cur.trackLen[i]);
        double mb = master * sb;
        if (want != active) {
            /* the new pattern from the end of the one playing on */
            double B = std::ceil(ppq0 / mb - 1e-9) * mb;
            long long sB = (long long)std::ceil((B - ppq0) / spb - 1e-6);
            if (sB < n) {
                collect(cur, 0, sB, ppq0, spb);
                active = want;
                collect(patterns[active], sB, n, ppq0, spb);
            } else
                collect(cur, 0, n, ppq0, spb);
        } else
            collect(cur, 0, n, ppq0, spb);
        if (par[P_METRO_ON] >= 0.5f) {
            long long q0 = (long long)std::floor(ppq0) - 1, q1 = (long long)std::floor(ppq0 + spb * n) + 1;
            for (long long q = q0; q <= q1 && nev < MAXEV; ++q) {
                long long at = (long long)std::ceil(((double)q - ppq0) / spb - 1e-6);
                if (at < 0 || at >= n)
                    continue;
                Ev &e = ev[nev++];
                e.at = (int)at;
                e.inst = (uint8_t)(posMod(q, 4) == 0 ? 201 : 200);
                e.h = Hit();
            }
        }
        long long k = (long long)std::floor(ppq0 / sb + 1e-9);
        stepNow.store(posMod(k, std::max(1, (int)patterns[active].length)));
    } else
        stepNow.store(-1);
    wasPlaying = t.playing;

    /* the events in time order (few: an insertion sort) */
    for (int i = 1; i < nev; ++i) {
        Ev e = ev[i];
        int j = i - 1;
        while (j >= 0 && ev[j].at > e.at) {
            ev[j + 1] = ev[j];
            --j;
        }
        ev[j + 1] = e;
    }
    int e = 0;
    for (int s = 0; s < n; ++s) {
        while (e < nev && ev[e].at <= s) {
            if (ev[e].inst >= 200) {
                clickHz = ev[e].inst == 201 ? 2200.0f : 1600.0f;
                clickPh = 0.0f;
                clickEnv.trigger(0.009f, sr, 1.0f, 0.0002f);
            } else
                play(ev[e].inst, ev[e].h);
            ++e;
        }
        float l, r;
        renderOne(l, r);
        if (clickEnv.v > 1e-5f) {
            clickPh += clickHz / sr;
            clickPh -= std::floor(clickPh);
            float v = par[P_METRO_VOL];
            float c = 0.4f * v * v * std::sin(TAU * clickPh) * clickEnv.tick();
            l += c;
            r += c;
        }
        if (R) {
            L[s] = l;
            R[s] = r;
        } else
            L[s] = 0.5f * (l + r);
    }
    for (int i = 0; i < NINST; ++i)
        meter[i].store(lvl[i]);
}
} // namespace df
