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
    for (auto &p : splay)
        p.on = false, p.carry.prepare(sr);
    chokeK = std::pow(0.995f, 48000.0f / sr);
    for (auto &v : lockNow)
        for (auto &k : v)
            k = 0;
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
    distG = 0.0f;
    distK = 1.0f - std::exp(-1.0f / (0.015f * sr));
    dc.set(sr);
    dc.reset();
    busLp.setLp(16500.0f, sr);
    busLp.reset();
    busAct = 0.0f;
    hiss = Rng(0xA11A1065u);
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

/* the parameter locks: each track's knobs (the toms share theirs, so do the hats' tone, the cymbal's and cowbell's send) */
const int LOCK_PARAM[NINST][NLOCK] = {
    {P_KICK_PITCH, P_KICK_DECAY, P_KICK_LEVEL, P_SEND_KICK, -1, -1, -1, -1},
    {P_SN1_DECAY, P_SN1_TONE, P_SN1_LEVEL, P_SEND_SN1, -1, -1, -1, -1},
    {P_SN2_DECAY, P_SN2_TONE, P_SN2_LEVEL, P_SEND_SN2, -1, -1, -1, -1},
    {P_TOM_PITCH, P_TOM_LEVEL, P_SEND_TOM, -1, -1, -1, -1, -1},
    {P_TOM_PITCH, P_TOM_LEVEL, P_SEND_TOM, -1, -1, -1, -1, -1},
    {P_CYM_DECAY, P_CYM_LEVEL, P_SEND_CYM, -1, -1, -1, -1, -1},
    {P_COW_LEVEL, P_SEND_CYM, -1, -1, -1, -1, -1, -1},
    {P_HAT_TONE, P_CH_LEVEL, P_SEND_CH, -1, -1, -1, -1, -1},
    {P_OH_DECAY, P_HAT_TONE, P_OH_LEVEL, P_SEND_OH, -1, -1, -1, -1},
    {P_FM_CAR, P_FM_MOD, P_FM_AMOUNT, P_FM_DECAY, P_FM_LEVEL, P_SEND_FM, -1, -1},
};
const char *const LOCK_SHORT[NINST][NLOCK] = {
    {"TUN", "DEC", "LEV", "REV"},
    {"DEC", "TON", "LEV", "REV"},
    {"DEC", "TON", "LEV", "REV"},
    {"TUN", "LEV", "REV"},
    {"TUN", "LEV", "REV"},
    {"DEC", "LEV", "REV"},
    {"LEV", "REV"},
    {"TON", "LEV", "REV"},
    {"DEC", "TON", "LEV", "REV"},
    {"CAR", "MOD", "AMT", "DEC", "LEV", "REV"},
};

/* a voice's locks laid over the parameters (the old values kept in keep[]) and taken off again */
void Engine::lockOn(int inst, float *keep)
{
    for (int k = 0; k < NLOCK; ++k) {
        const int p = LOCK_PARAM[inst][k];
        if (p >= 0) {
            keep[k] = par[p];
            if (lockNow[inst][k])
                par[p] = lockValue(lockNow[inst][k]);
        }
    }
}

void Engine::lockOff(int inst, const float *keep)
{
    for (int k = NLOCK - 1; k >= 0; --k)
        if (LOCK_PARAM[inst][k] >= 0)
            par[LOCK_PARAM[inst][k]] = keep[k];
}

float Engine::lockedParam(int inst, int p) const
{
    for (int k = 0; k < NLOCK; ++k)
        if (LOCK_PARAM[inst][k] == p && lockNow[inst][k])
            return lockValue(lockNow[inst][k]);
    return par[p];
}

void Engine::play(int inst, Hit h)
{
    if ((live.mute >> inst) & 1u)
        return;
    int cp = colorParam(inst);
    if (cp >= 0 && par[cp] >= 0.5f)
        h.color = true;
    if (!hasColor(inst))
        h.color = false;
    /* the hit's locks hold for its voice until the next hit (a hit without any: the knobs again) */
    for (int k = 0; k < NLOCK; ++k)
        lockNow[inst][k] = h.lk[k];
    if (inst == I_CH || inst == I_OH)
        lastHat = inst;
    /* a drum on SAMPLE plays its file instead of its circuit (a closed hat still chokes the open one) */
    if (const SampleData *sd = samples[inst].load(std::memory_order_acquire)) {
        if (inst == I_CH && splay[I_OH].on)
            splay[I_OH].fade = std::min(splay[I_OH].fade, chokeK);
        auto &p = splay[inst];
        p.carry.hit(p.on);
        p.s = sd, p.pos = 0.0, p.t = 0.0f, p.vel = h.vel, p.acc = h.accent ? 1.0f : 0.0f, p.fade = 1.0f, p.on = true;
        return;
    }
    float keep[NLOCK];
    lockOn(inst, keep);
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
    lockOff(inst, keep);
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
template <typename T> inline T dfClamp(T v, T a, T b) { return v < a ? a : (v > b ? b : v); }
inline int posMod(long long a, int m)
{
    long long r = a % m;
    return (int)(r < 0 ? r + m : r);
}
} // namespace

/* (an event belongs to the stretch [from, to) it lies in; a block starts exactly where the last one ended: none twice,
 * none lost at a block's edge) */
static constexpr double EDGE = 1.0e-9;     /* (beats: rounding at an edge) */
static bool lies(double tt, double from, double to) { return tt + EDGE >= from && tt + EDGE < to; }
static int sampleOf(double beat, double ppq0, double spb, int n)
{
    return std::max(0, std::min(n - 1, (int)std::ceil((beat - ppq0) / spb - 1e-6)));
}
void Engine::rebase(double beats)
{
    if (beats > 0.0) {
        lastSwitch -= beats;
        loopStart -= beats;
    } else
        lastSwitch = -1.0e9;
}
void Engine::collect(const Pattern &pat, double from, double to, const Span &b0)
{
    const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
    const float gSwing = swingOf(par[P_SWING]);
    const float gRnd = par[P_RANDOM];
    long long k0 = (long long)std::floor(from / sb) - 2, k1 = (long long)std::floor(to / sb) + 1;
    for (int tr = 0; tr < NINST; ++tr) {
        if ((live.roll >> tr) & 1u)
            continue;                  /* (a rolled instrument's own events rest) */
        const float rnd = pat.trackRandom[tr] ? std::max(gRnd, pat.trackRandom[tr] / 100.0f) : gRnd;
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
                if (!lies(tt, from, to) || nev >= MAXEV)
                    continue;
                const int at = sampleOf(tt + b0.shift, b0.ppq0, b0.spb, b0.n);
                Ev &e = ev[nev++];
                e.at = (int)at;
                e.inst = (uint8_t)tr;
                e.h.vel = j ? vel * 0.8f : vel;
                e.h.accent = acc && j == 0;
                e.h.color = (st.f & S_COL) != 0;
                for (int q = 0; q < NLOCK; ++q)
                    e.h.lk[q] = st.lk[q];
            }
        }
    }
}

/* a stretch of the block on the sequencer's clock (ppq0: its time at the block's first sample): the pattern playing,
 * and at its end the next one (the one chosen, or the song's next) */
void Engine::sequence(double from, double to, const Span &b)
{
    const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
    const Pattern &cur = patterns[active];
    int master = cur.length;
    if (cur.poly)
        for (int i = 0; i < NINST; ++i)
            master = std::max(master, (int)cur.trackLen[i]);
    const double mb = master * sb;
    const double B = std::ceil((from - EDGE) / mb) * mb;      /* the pattern's next end */
    const bool song = live.songOn && live.songLen > 0;
    int want = song ? -1 : stepOf(P_PATTERN, par[P_PATTERN]);
    if (lies(B, from, to) && std::fabs(B - lastSwitch) > 1e-6 && !loopActive && (song || want != active)) {
        lastSwitch = B;
        collect(cur, from, B, b);
        if (song) {
            songPos = (songPos + 1) % live.songLen;
            active = dfClamp(live.song[songPos], 0, NPATTERN - 1);
        } else
            active = want;
        collect(patterns[active], B, to, b);
    } else
        collect(cur, from, to, b);
}

bool Engine::record(int inst, const Hit &h, double ppq, bool quantize)
{
    if (!running || inst < 0 || inst >= NINST)
        return false;
    const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
    Pattern &pat = patterns[active];
    const int len = std::max(1, (int)pat.lengthOf(inst));
    const double x = ppq / sb;
    const long long k = (long long)std::floor(x + 0.5);
    Step &st = pat.s[inst][posMod(k, len)];
    st.f = (uint8_t)(S_ON | (h.accent ? S_ACC : 0) | (h.color && hasColor(inst) ? S_COL : 0));
    st.rep = 1;
    st.shift = quantize ? 0 : (int8_t)dfClamp((int)std::lround((x - (double)k) * 100.0), -50, 50);
    return true;
}

/* one sample of a drum's file: TUNE (its pitch knob, +-12 semitones; the FM drum's carrier) and DECAY (below the
 * middle it shortens the sound) as on its circuit, the level knob, the accent */
float Engine::sampleTick(int inst)
{
    static const int TUNE[NINST] = {P_KICK_PITCH, -1, -1, P_TOM_PITCH, P_TOM_PITCH, -1, -1, -1, -1, P_FM_CAR};
    static const int DEC[NINST] = {P_KICK_DECAY, P_SN1_DECAY, P_SN2_DECAY, -1, -1, P_CYM_DECAY, -1, -1, P_OH_DECAY, P_FM_DECAY};
    static const int LEV[NINST] = {P_KICK_LEVEL, P_SN1_LEVEL, P_SN2_LEVEL, P_TOM_LEVEL, P_TOM_LEVEL, P_CYM_LEVEL, P_COW_LEVEL,
                                   P_CH_LEVEL, P_OH_LEVEL, P_FM_LEVEL};
    auto &p = splay[inst];
    const SampleData *s = p.s;
    if (!p.on || s == nullptr || s->d.size() < 2) {
        p.on = false;
        return 0.0f;
    }
    const double len = (double)(s->d.size() - 1);
    if (p.pos >= len || p.fade < 0.001f) {
        p.on = false;
        return 0.0f;
    }
    size_t i = (size_t)p.pos;
    float fr = (float)(p.pos - (double)i);
    float x = s->d[i] + (s->d[i + 1] - s->d[i]) * fr;
    float kk = TUNE[inst] >= 0 ? std::exp2((lockedParam(inst, TUNE[inst]) - 0.5f) * 2.0f) : 1.0f;
    p.pos += (double)(s->rate / sr * kk);
    float amp = 1.0f;
    if (DEC[inst] >= 0) {
        float dk = std::min(1.0f, lockedParam(inst, DEC[inst]) * 2.0f);
        if (dk < 1.0f) {
            float end = std::max(0.01f, (float)(len / (double)s->rate) * dk);
            if (p.t > end)
                amp = std::exp(-(p.t - end) / 0.012f);
        }
    }
    if (p.pos + 64.0 > len)   /* (the last few samples fade: no click where it ends) */
        amp *= (float)std::max(0.0, (len - p.pos) / 64.0);
    if (p.fade < 1.0f)
        p.fade *= chokeK, amp *= p.fade;
    p.t += 1.0f / sr;
    float lv = lockedParam(inst, LEV[inst]);
    return p.carry.tick(x * amp * lv * lv * (0.55f + 0.45f * p.vel) * (1.0f + p.acc * 0.3f) * 1.1f);
}

void Engine::renderOne(float &outL, float &outR, int s)
{
    float y[NINST];
    /* the circuits' slow drift */
    kick.thermal(), sn1.thermal(), sn2.thermal(), tomH.thermal(), tomL.thermal(), cym.thermal(), cow.thermal();
    hats.thermal(), fm.thermal();
    /* each voice hears the knobs with its last hit's locks over them */
    float keep[NLOCK];
    float hy = 0.0f;
#define DF_LOCKED(inst, expr) \
    if (anyLock(inst)) { lockOn(inst, keep); expr; lockOff(inst, keep); } else { expr; }
    DF_LOCKED(I_KICK, y[I_KICK] = kick.tick(par))
    DF_LOCKED(I_SN1, y[I_SN1] = sn1.tick(par))
    DF_LOCKED(I_SN2, y[I_SN2] = sn2.tick(par))
    DF_LOCKED(I_TOMH, y[I_TOMH] = tomH.tick(par))
    DF_LOCKED(I_TOML, y[I_TOML] = tomL.tick(par))
    DF_LOCKED(I_CYM, y[I_CYM] = cym.tick(par))
    DF_LOCKED(I_COW, y[I_COW] = cow.tick(par))
    DF_LOCKED(lastHat, hy = hats.tick(par))
    y[I_CH] = hats.open ? 0.0f : hy;
    y[I_OH] = hats.open ? hy : 0.0f;
    DF_LOCKED(I_FM, y[I_FM] = fm.tick(par))
#undef DF_LOCKED
    for (int i = 0; i < NINST; ++i)   /* the drums on SAMPLE (their circuit is not hit; a hat's leaves its own alone) */
        if (splay[i].on || samples[i].load(std::memory_order_relaxed) != nullptr) {
            float sy = sampleTick(i);
            if (i == I_CH || i == I_OH)
                y[i] += sy;   /* (the other hat may be the circuit, still ringing) */
            else
                y[i] = sy;
        }
    float sum = 0.0f, send = 0.0f;
    for (int i = 0; i < NINST; ++i) {
        /* each voice's VCA, a transistor stage: a touch of the second harmonic and soft peaks (more on loud hits) */
        float v = y[i];
        v = v + 0.08f * v * std::fabs(v) * (v > 0.0f ? 1.0f : 0.55f) - 0.055f * v * v * v;
        y[i] = v * 0.6f;               /* the mix's headroom: ten drums at once stay in range */
        float a0 = std::fabs(y[i]);
        lvl[i] = a0 > lvl[i] ? a0 : lvl[i] * 0.9997f;
        if (sep[i] != nullptr) {        /* on its own output: dry, at the master level */
            sep[i][sepAt + s] = y[i] * gainSm;
            if (sepOnly)                /* OUTS: SPLIT - there only; MIX: in the main mix as well */
                continue;
        }
        sum += y[i];
        float sv = lockedParam(i, sendParam(i));
        send += y[i] * sv * sv;
    }
    /* the output distortion, tuned for drums: a little bias (even harmonics), the lows kept out of its input a
     * little (the kick stays round), its fizz above 9.5 kHz taken off; it fades in and out when switched */
    float gWant = expMap(par[P_DIST], 2.2f, 60.0f);
    distG = distG <= 0.0f ? gWant : distG + (gWant - distG) * distK;   /* (the drive glides, 15 ms: a turn is no click) */
    float g = distG;
    float lowCut = distPre.lp(sum);
    float x = (sum - 0.35f * lowCut) * g + 0.12f;
    float d = (dist.tick(x) - 0.119427f);
    d = distLp.lp(d) * 0.62f + 0.3f * lowCut;
    float want = par[P_DIST_ON] >= 0.5f ? 1.0f : 0.0f;
    distMix += (want - distMix) * 0.002f;
    float o = sum + (d - sum) * distMix;
    o = dc.tick(o);
    /* the summing bus: its top rolled off a little, and a faint hiss (-88 dB) that comes with the playing and fades
     * after it (silence stays silence) */
    {
        float a = std::fabs(o);
        busAct = a > busAct ? busAct + (a - busAct) * 0.01f : busAct * (1.0f - 1.0f / (1.2f * sr));
        o = busLp.lp(o) + hiss.bi() * 4.0e-5f * std::min(1.0f, busAct * 12.0f);
    }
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

/* the length a host shows a pattern with: until all its tracks are round, whole bars; 0: longer than 64 steps */
int leadLength(const Pattern &p)
{
    int all = 16;
    for (int t = 0; t < NINST; ++t)
        all = swtd::leadRound(all, std::max(1, p.lengthOf(t)));
    return all;
}

bool Engine::hostHit(int inst, int pattern, double beats)
{
    if (inst < 0 || inst >= NINST || pattern < 0 || pattern >= NPATTERN)
        return false;
    const Pattern &p = patterns[pattern];
    const int len = std::max(1, p.lengthOf(inst)), all = std::max(16, leadLength(p));
    const int at = grid.place(pattern, all, beats, [&](int k) { return (p.s[inst][k % len].f & S_ON) != 0; });
    if (at < 0)
        return false;
    active = pattern;
    const Step &st = p.s[inst][at % len];
    const long k = swtd::LeadGrid::sixteenth(beats);
    const float sw = p.trackSwing[inst] ? std::max(swingOf(par[P_SWING]), p.trackSwing[inst] / 100.0f) : swingOf(par[P_SWING]);
    double base = (double)k * 0.25;
    if (at & 1)
        base += (sw - 0.5) * 2.0 * 0.25;
    base += std::max(0, (int)st.shift) / 100.0 * 0.25;     /* (early is not possible: the host's note is the earliest moment) */
    const int r = std::max(1, (int)st.rep);
    for (int j = 0; j < r; ++j) {
        Hit h;
        h.vel = j ? 0.8f : 1.0f;
        h.accent = (st.f & S_ACC) != 0 && j == 0;
        h.color = (st.f & S_COL) != 0;
        for (int q = 0; q < NLOCK; ++q)
            h.lk[q] = st.lk[q];
        due.push(base + j * 0.25 / r, inst, h);
    }
    return true;
}

void Engine::process(float *L, float *R, int n, const Transport &t)
{
    nev = 0;
    running = t.playing && t.bpm > 1.0;
    if (running) {
        const double ppq0 = t.ppq, end = std::isnan(t.end) ? ppq0 + t.bpm / 60.0 / sr * n : t.end;
        const double spb = std::max(1.0e-12, (end - ppq0) / std::max(1, n));      /* quarter notes per sample */
        const double sb = DIV_BEATS[stepOf(P_DIV, par[P_DIV])];
        const bool song = live.songOn && live.songLen > 0;
        int want = song ? live.song[dfClamp(songPos, 0, live.songLen - 1)] : stepOf(P_PATTERN, par[P_PATTERN]);
        if (!wasPlaying) {
            /* the start: the chosen pattern (the song's first), at once */
            songPos = 0;
            if (!led)                /* (led: the first note has said which) */
                active = song ? live.song[0] : want;
            loopActive = false;
            lastSwitch = std::floor(ppq0 / sb + 1e-9) * sb;
        } else if (!led && !song && !live.atEnd && want != active)
            active = want;
        /* the looper: from the step it was touched on, its length over and over */
        if (live.loop && !loopActive) {
            loopActive = true;
            loopStart = std::floor(ppq0 / sb + 1e-9) * sb;
        } else if (!live.loop)
            loopActive = false;
        const double lb = std::max(1e-3, (double)live.loopBeats);
        auto virt = [&](double p) {
            if (!loopActive)
                return p;
            double d = std::fmod(p - loopStart, lb);
            return loopStart + (d < 0.0 ? d + lb : d);
        };
        if (led)
            due.take(end, [&](double at, int inst, const Hit &h) {
                if (nev < MAXEV && !((live.roll >> inst) & 1u))
                    ev[nev++] = {sampleOf(std::max(at, ppq0), ppq0, spb, n), (uint8_t)inst, h};
            });
        for (double at = led ? end : ppq0; at < end;) {
            double v0 = virt(at), left = end - at;
            if (loopActive) {
                double turn = loopStart + lb - v0;
                if (turn < 1.0e-9)
                    v0 = loopStart, turn = lb;
                left = std::min(left, turn);
            }
            sequence(v0, v0 + left, {ppq0, spb, at - v0, n});
            const double next = at + left;
            at = next > at && left < end - at ? next : end;
        }
        /* the roller: the rolled instruments on the strip's grid */
        if (live.roll) {
            const double rb = live.rollBeats;
            long long q0 = (long long)std::floor(ppq0 / rb) - 1, q1 = (long long)std::floor(end / rb) + 1;
            for (long long q = q0; q <= q1; ++q) {
                if (!lies((double)q * rb, ppq0, end))
                    continue;
                const int at = sampleOf((double)q * rb, ppq0, spb, n);
                for (int i = 0; i < NINST && nev < MAXEV; ++i)
                    if ((live.roll >> i) & 1u) {
                        Ev &ev1 = ev[nev++];
                        ev1.at = (int)at;
                        ev1.inst = (uint8_t)i;
                        ev1.h = Hit();
                        ev1.h.vel = 0.85f;
                        /* recording: the roll into the pattern - no finer than its steps */
                        if (live.rec && rb >= sb - 1e-9)
                            record(i, ev1.h, (double)q * rb, true);
                    }
            }
        }
        if (par[P_METRO_ON] >= 0.5f) {
            long long q0 = (long long)std::floor(ppq0) - 1, q1 = (long long)std::floor(end) + 1;
            for (long long q = q0; q <= q1 && nev < MAXEV; ++q) {
                if (!lies((double)q, ppq0, end))
                    continue;
                const int at = sampleOf((double)q, ppq0, spb, n);
                Ev &e = ev[nev++];
                e.at = (int)at;
                e.inst = (uint8_t)(posMod(q, 4) == 0 ? 201 : 200);
                e.h = Hit();
            }
        }
        posNow = virt(ppq0);
        long long k = (long long)std::floor(posNow / sb + 1e-9);
        if (led)                    /* (where the host has the pattern, also when its clip was moved) */
            k = grid.pos(active, std::max(16, leadLength(patterns[active])), swtd::LeadGrid::sixteenth(ppq0));
        stepNow.store(posMod(k, std::max(1, (int)patterns[active].length)));
        stepCount.store(k);
    } else {
        stepNow.store(-1);
        stepCount.store(-1);
        /* the roller with the sequencer stopped: on its own clock, at the tempo */
        if (live.roll && t.bpm > 1.0) {
            if (!lastRoll)
                rollCtr = 0.0;
            const double every = live.rollBeats * 60.0 / t.bpm * sr;
            for (int s = 0; s < n; ++s) {
                if (rollCtr <= 0.0) {
                    for (int i = 0; i < NINST && nev < MAXEV; ++i)
                        if ((live.roll >> i) & 1u) {
                            Ev &ev1 = ev[nev++];
                            ev1.at = s;
                            ev1.inst = (uint8_t)i;
                            ev1.h = Hit();
                            ev1.h.vel = 0.85f;
                        }
                    rollCtr += every;
                }
                rollCtr -= 1.0;
            }
        }
    }
    lastRoll = live.roll;
    if (!running || !led)
        due.clear();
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
            } else {
                play(ev[e].inst, ev[e].h);
                fired[ev[e].inst].fetch_add(1);
                if (log)
                    log->push_back({logPos + s, ev[e].inst, ev[e].h});
            }
            ++e;
        }
        float l, r;
        renderOne(l, r, s);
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
    logPos += n;
}
} // namespace df
