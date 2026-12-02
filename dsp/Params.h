/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* DRUMFRUIT INSECT's parameters: every knob and switch of the DrumBrute Impact's panel (the ten instruments, the
 * output distortion, the master level), the sequencer's global settings (swing, randomness, the time division, the
 * tempo for the internal clock) and a few of the plugin's own (the accent's strength, a Color lock per instrument).
 * Values are 0..1 as the host sees them; paramText() shows them as the panel would. */
#pragma once
#include <cstdint>

namespace df
{
/* the ten instruments - also the sequencer's ten tracks */
enum Inst { I_KICK, I_SN1, I_SN2, I_TOMH, I_TOML, I_CYM, I_COW, I_CH, I_OH, I_FM, NINST };
extern const char *const INST_NAME[NINST];
extern const char *const INST_SHORT[NINST];
/* the instruments' MIDI notes and their Color notes: the Impact's own drum map (36..45, Color 48..57) */
extern const int INST_NOTE[NINST];
extern const int INST_COLOR_NOTE[NINST];
/* the General MIDI drum map (what pad controllers and drum racks send): each drum's note, its other notes, and Color
   from note 60 up (the cowbell has none) */
extern const int GM_NOTE[NINST];
extern const int GM_COLOR_NOTE[NINST];
/* which drum a note plays (-1: none) and whether as Color */
int instOfNote(int note, bool gm, bool &color);
inline bool hasColor(int i) { return i != I_COW; }
/* the Color lock parameter of an instrument (declared below), -1 for the cowbell */
int colorParam(int i);

/* the sequencer's time divisions (Shift + Step 1..5) */
enum Div { D_8, D_8T, D_16, D_16T, D_32, NDIV };
extern const char *const DIV_NAME[NDIV];
extern const float DIV_BEATS[NDIV];      /* one step, in quarter notes */
constexpr int NFTYPE = 3;
extern const char *const FTYPE_NAME[NFTYPE];
/* the reverb send of an instrument (the pads': toms and cymbal/cowbell share one) */
int sendParam(int inst);

enum Param {
    P_KICK_LEVEL, P_KICK_PITCH, P_KICK_DECAY,
    P_SN1_LEVEL, P_SN1_DECAY, P_SN1_TONE,
    P_SN2_LEVEL, P_SN2_DECAY, P_SN2_TONE,
    P_TOM_LEVEL, P_TOM_PITCH,
    P_CYM_LEVEL, P_CYM_DECAY, P_COW_LEVEL,
    P_CH_LEVEL, P_HAT_TONE, P_OH_LEVEL, P_OH_DECAY,
    P_FM_LEVEL, P_FM_MOD, P_FM_AMOUNT, P_FM_DECAY, P_FM_CAR,
    P_DIST_ON, P_DIST, P_MASTER,
    P_METRO_ON, P_METRO_VOL,
    P_ACCENT,
    /* Color always on for an instrument (the cowbell has none) */
    P_COL_KICK, P_COL_SN1, P_COL_SN2, P_COL_TOMH, P_COL_TOML, P_COL_CYM, P_COL_CH, P_COL_OH, P_COL_FM,
    /* VIBE mode (not on the Impact): the reverb (its sends: one a pad), the master filter */
    P_VIBE, P_FILT_CUT, P_FILT_RES, P_FILT_TYPE, P_REV_DECAY, P_REV_RETURN,
    P_SEND_KICK, P_SEND_SN1, P_SEND_SN2, P_SEND_TOM, P_SEND_CYM, P_SEND_CH, P_SEND_OH, P_SEND_FM,
    /* the sequencer */
    P_SWING, P_RANDOM, P_DIV, P_TEMPO, P_PATTERN,
    /* where the sequencer's clock comes from: the DAW's transport, its own (PLAY), or none (pads and MIDI only) */
    P_SEQ_MODE,
    NPARAM
};

enum Kind : uint8_t { K_PCT, K_ONOFF, K_CHOICE, K_SWING, K_BPM, K_PATTERN, K_DB, K_FTYPE, K_SEQMODE };
enum SeqMode { SM_DAW, SM_FREE, SM_PADS, NSEQMODE };
extern const char *const SEQMODE_NAME[NSEQMODE];

struct ParamDef {
    const char *id;       /* the host's id (stable: saved projects) */
    const char *name;     /* the host's name */
    const char *label;    /* the panel's legend */
    float def;            /* 0..1 */
    Kind kind;
    int steps;            /* choices / switches: the number of values; 0 continuous */
};

extern const ParamDef PARAMS[NPARAM];
constexpr int NPATTERN = 64;               /* four banks (A..D) of 16 */

/* the value as the panel shows it */
void paramText(int p, float v, char *out, int n);
/* a stepped value (0..steps-1) from 0..1 */
inline int stepOf(int p, float v)
{
    int s = PARAMS[p].steps;
    int i = (int)(v * (float)(s - 1) + 0.5f);
    return i < 0 ? 0 : (i > s - 1 ? s - 1 : i);
}
/* the swing, 0.50 .. 0.75; the tempo, 30 .. 300 BPM */
inline float swingOf(float v) { return 0.5f + 0.25f * v; }
inline float bpmOf(float v) { return 30.0f + 270.0f * v; }
} // namespace df
