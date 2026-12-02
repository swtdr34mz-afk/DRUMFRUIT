/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Params.h"
#include <cmath>
#include <cstdio>

namespace df
{
const char *const INST_NAME[NINST] = {"Kick", "Snare 1", "Snare 2", "Tom High", "Tom Low",
                                      "Cymbal", "Cowbell", "Closed Hat", "Open Hat", "FM Drum"};
const char *const INST_SHORT[NINST] = {"KICK", "SNR1", "SNR2", "TOMH", "TOML", "CYM", "COWB", "CH", "OH", "FM"};
const int INST_NOTE[NINST] = {36, 37, 38, 39, 40, 41, 42, 43, 44, 45};
const int INST_COLOR_NOTE[NINST] = {48, 49, 50, 51, 52, 53, -1, 55, 56, 57};
const int GM_NOTE[NINST] = {36, 38, 39, 50, 45, 49, 56, 42, 46, 37};
const int GM_COLOR_NOTE[NINST] = {60, 61, 62, 63, 64, 65, -1, 67, 68, 69};

int instOfNote(int note, bool gm, bool &color)
{
    color = false;
    const int *plain = gm ? GM_NOTE : INST_NOTE, *col = gm ? GM_COLOR_NOTE : INST_COLOR_NOTE;
    for (int i = 0; i < NINST; ++i) {
        if (note == plain[i])
            return i;
        if (note == col[i]) {
            color = true;
            return i;
        }
    }
    if (gm)   /* the map's other notes for the same drums */
        switch (note) {
        case 35: return I_KICK;
        case 40: return I_SN1;
        case 47: case 48: return I_TOMH;
        case 41: case 43: return I_TOML;
        case 51: case 52: case 55: case 57: case 59: return I_CYM;
        case 44: return I_CH;
        default: break;
        }
    return -1;
}

const char *const DIV_NAME[NDIV] = {"1/8", "1/8T", "1/16", "1/16T", "1/32"};
const char *const FTYPE_NAME[NFTYPE] = {"LP", "BP", "HP"};
const char *const SEQMODE_NAME[NSEQMODE] = {"DAW Sync", "Free", "Pads only"};
const float DIV_BEATS[NDIV] = {0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};

const ParamDef PARAMS[NPARAM] = {
    {"kick_level", "Kick Level", "LEVEL", 0.80f, K_PCT, 0},
    {"kick_pitch", "Kick Pitch", "PITCH", 0.40f, K_PCT, 0},
    {"kick_decay", "Kick Decay", "DECAY", 0.45f, K_PCT, 0},
    {"sn1_level", "Snare 1 Level", "LEVEL", 0.70f, K_PCT, 0},
    {"sn1_decay", "Snare 1 Decay", "DECAY", 0.45f, K_PCT, 0},
    {"sn1_tone", "Snare 1 Tone/Snap", "TONE / SNAP", 0.50f, K_PCT, 0},
    {"sn2_level", "Snare 2 Level", "LEVEL", 0.70f, K_PCT, 0},
    {"sn2_decay", "Snare 2 Decay", "DECAY", 0.40f, K_PCT, 0},
    {"sn2_tone", "Snare 2 Tone", "TONE", 0.55f, K_PCT, 0},
    {"tom_level", "Toms Level", "LEVEL", 0.70f, K_PCT, 0},
    {"tom_pitch", "Toms Pitch", "PITCH", 0.45f, K_PCT, 0},
    {"cym_level", "Cymbal Level", "LEVEL", 0.60f, K_PCT, 0},
    {"cym_decay", "Cymbal Decay", "CYM DECAY", 0.55f, K_PCT, 0},
    {"cow_level", "Cowbell Level", "LEVEL", 0.60f, K_PCT, 0},
    {"ch_level", "Closed Hat Level", "LEVEL", 0.65f, K_PCT, 0},
    {"hat_tone", "Hats Tone", "HATS TONE", 0.50f, K_PCT, 0},
    {"oh_level", "Open Hat Level", "LEVEL", 0.65f, K_PCT, 0},
    {"oh_decay", "Open Hat Decay", "OPEN HAT DECAY", 0.40f, K_PCT, 0},
    {"fm_level", "FM Level", "LEVEL", 0.65f, K_PCT, 0},
    {"fm_mod", "FM Mod Pitch", "MOD PITCH", 0.45f, K_PCT, 0},
    {"fm_amount", "FM Amount", "FM AMT", 0.40f, K_PCT, 0},
    {"fm_decay", "FM Decay", "DECAY", 0.35f, K_PCT, 0},
    {"fm_car", "FM Carrier Pitch", "CARRIER PITCH", 0.40f, K_PCT, 0},
    {"dist_on", "Distortion On", "ON", 0.0f, K_ONOFF, 2},
    {"dist", "Distortion", "DISTORTION", 0.35f, K_PCT, 0},
    {"master", "Master Level", "MASTER", 0.7071f, K_DB, 0},
    {"metro_on", "Metronome On", "ON", 0.0f, K_ONOFF, 2},
    {"metro_vol", "Metronome Volume", "METRO VOLUME", 0.5f, K_PCT, 0},
    {"accent", "Accent Amount", "ACCENT", 0.50f, K_PCT, 0},
    {"col_kick", "Kick Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_sn1", "Snare 1 Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_sn2", "Snare 2 Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_tomh", "Tom High Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_toml", "Tom Low Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_cym", "Cymbal Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_ch", "Closed Hat Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_oh", "Open Hat Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"col_fm", "FM Color", "COLOR", 0.0f, K_ONOFF, 2},
    {"vibe", "Vibe Mode", "VIBE", 0.0f, K_ONOFF, 2},
    {"filt_cut", "Filter Cutoff", "CUTOFF", 1.0f, K_PCT, 0},
    {"filt_res", "Filter Resonance", "RESO", 0.0f, K_PCT, 0},
    {"filt_type", "Filter Type", "TYPE", 0.0f, K_FTYPE, NFTYPE},
    {"rev_decay", "Reverb Decay", "DECAY", 0.45f, K_PCT, 0},
    {"rev_return", "Reverb Return", "RETURN", 0.6f, K_PCT, 0},
    {"send_kick", "Kick Reverb", "KICK", 0.0f, K_PCT, 0},
    {"send_sn1", "Snare 1 Reverb", "SNARE 1", 0.0f, K_PCT, 0},
    {"send_sn2", "Snare 2 Reverb", "SNARE 2", 0.0f, K_PCT, 0},
    {"send_tom", "Toms Reverb", "TOMS", 0.0f, K_PCT, 0},
    {"send_cym", "Cym/Cow Reverb", "CYM / COW", 0.0f, K_PCT, 0},
    {"send_ch", "Closed Hat Reverb", "CL HAT", 0.0f, K_PCT, 0},
    {"send_oh", "Open Hat Reverb", "OP HAT", 0.0f, K_PCT, 0},
    {"send_fm", "FM Reverb", "FM", 0.0f, K_PCT, 0},
    {"swing", "Swing", "SWING", 0.0f, K_SWING, 0},
    {"random", "Randomness", "RANDOM", 0.0f, K_PCT, 0},
    {"division", "Time Division", "TIME DIV", 0.5f, K_CHOICE, NDIV},
    {"tempo", "Tempo (internal)", "TEMPO", (120.0f - 30.0f) / 270.0f, K_BPM, 0},
    {"pattern", "Pattern", "PATTERN", 0.0f, K_PATTERN, NPATTERN},
    {"seq_mode", "Sequencer Clock", "SYNC", 0.0f, K_SEQMODE, NSEQMODE},
};

int sendParam(int inst)
{
    static const int S[NINST] = {P_SEND_KICK, P_SEND_SN1, P_SEND_SN2, P_SEND_TOM, P_SEND_TOM, P_SEND_CYM, P_SEND_CYM, P_SEND_CH, P_SEND_OH, P_SEND_FM};
    return S[inst];
}

int colorParam(int i)
{
    if (i == I_COW)
        return -1;
    return P_COL_KICK + (i < I_COW ? i : i - 1);
}

void paramText(int p, float v, char *out, int n)
{
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_PCT: std::snprintf(out, (size_t)n, "%d", (int)std::lround(v * 100.0f)); break;
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", v >= 0.5f ? "ON" : "OFF"); break;
    case K_CHOICE: std::snprintf(out, (size_t)n, "%s", DIV_NAME[stepOf(p, v)]); break;
    case K_FTYPE: std::snprintf(out, (size_t)n, "%s", FTYPE_NAME[stepOf(p, v)]); break;
    case K_SEQMODE: std::snprintf(out, (size_t)n, "%s", SEQMODE_NAME[stepOf(p, v)]); break;
    case K_SWING: std::snprintf(out, (size_t)n, "%d%%", (int)std::lround(swingOf(v) * 100.0f)); break;
    case K_BPM: std::snprintf(out, (size_t)n, "%.1f BPM", bpmOf(v)); break;
    case K_PATTERN: {
        int i = stepOf(p, v);
        std::snprintf(out, (size_t)n, "%c%02d", 'A' + i / 16, i % 16 + 1);
        break;
    }
    case K_DB: {
        float g = v * v * 2.0f;                     /* the master: 0..+6 dB, 0.707 = 0 dB */
        if (g < 1e-4f)
            std::snprintf(out, (size_t)n, "-inf dB");
        else
            std::snprintf(out, (size_t)n, "%+.1f dB", 20.0f * std::log10(g));
        break;
    }
    }
}
} // namespace df
