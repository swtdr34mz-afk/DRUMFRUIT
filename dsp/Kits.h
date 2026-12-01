/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The kits: the sound of the ten instruments - their knobs, Color, accent, the distortion and the VIBE mode (its
 * filter, its reverb and the sends). Not the sequencer, the tempo, the master level or the metronome: a kit changes
 * the sound, the beat keeps playing. Each factory kit is written as the knobs it turns away from the defaults. */
#pragma once
#include "Params.h"

namespace df
{
/* whether a parameter belongs to a kit */
inline bool isKitParam(int p)
{
    return p <= P_DIST || p == P_ACCENT || (p >= P_COL_KICK && p <= P_SEND_FM);
}
struct KitDef {
    const char *name;
    struct Set {
        int p;
        float v;
    } set[16];
    float level = 1.0f;   /* all ten drums' levels scaled: the dirty kits (their distortion is loud) brought near the clean ones */
};
extern const KitDef KITS[];
extern const int NKITS;
/* a kit's values: every parameter (the ones not in a kit: their defaults) */
void kitValues(int kit, float *out);
} // namespace df
