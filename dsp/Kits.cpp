/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Kits.h"
#include <initializer_list>

namespace df
{
const KitDef KITS[] = {
    {"INSECT CLASSIC", {{-1, 0}}},
    /* dark and dusty: a round low kick, a fat snare, dull hats, a little grit and a lowpass over it all */
    {"DUSTY BOOM BAP", {{P_KICK_PITCH, 0.30f}, {P_KICK_DECAY, 0.55f}, {P_SN1_TONE, 0.35f}, {P_SN1_DECAY, 0.55f}, {P_HAT_TONE, 0.30f},
                        {P_DIST_ON, 1}, {P_DIST, 0.18f}, {P_VIBE, 1}, {P_FILT_CUT, 0.70f}, {P_REV_DECAY, 0.30f}, {P_REV_RETURN, 0.40f},
                        {P_SEND_SN1, 0.30f}, {P_SEND_SN2, 0.25f}, {-1, 0}}, 0.72f},
    /* a long, tight kick, bright hats, driven, a short room on the open hat */
    {"TECHNO BEETLE", {{P_KICK_PITCH, 0.35f}, {P_KICK_DECAY, 0.62f}, {P_HAT_TONE, 0.65f}, {P_OH_DECAY, 0.45f},
                       {P_DIST_ON, 1}, {P_DIST, 0.32f}, {P_VIBE, 1}, {P_REV_DECAY, 0.45f}, {P_SEND_OH, 0.25f}, {P_SEND_FM, 0.15f},
                       {-1, 0}}, 0.62f},
    /* the FM drum squelching (Color), bright snare, a lot of drive */
    {"ACID ANT", {{P_FM_MOD, 0.70f}, {P_FM_AMOUNT, 0.62f}, {P_FM_DECAY, 0.28f}, {P_COL_FM, 1}, {P_SN2_TONE, 0.70f},
                  {P_DIST_ON, 1}, {P_DIST, 0.48f}, {P_HAT_TONE, 0.60f}, {-1, 0}}, 0.56f},
    /* low, long and crushed: a metallic snare, a long cymbal, a dark hall */
    {"INDUSTRIAL MOTH", {{P_KICK_PITCH, 0.25f}, {P_KICK_DECAY, 0.70f}, {P_SN1_TONE, 0.80f}, {P_CYM_DECAY, 0.80f}, {P_DIST_ON, 1},
                         {P_DIST, 0.62f}, {P_VIBE, 1}, {P_FILT_CUT, 0.80f}, {P_FILT_RES, 0.30f}, {P_REV_DECAY, 0.70f}, {P_SEND_SN1, 0.30f},
                         {P_COL_SN1, 1}, {-1, 0}}, 0.34f},
    /* a deep, long boom kick, crisp hats, a short clap */
    {"TRAP CRICKET", {{P_KICK_PITCH, 0.20f}, {P_KICK_DECAY, 0.90f}, {P_HAT_TONE, 0.72f}, {P_CH_LEVEL, 0.55f}, {P_SN2_DECAY, 0.30f},
                      {P_COL_SN2, 1}, {P_ACCENT, 0.70f}, {-1, 0}}, 0.82f},
    /* everything in a long, dark hall: snare, open hat and the FM drum sent far */
    {"DUB WASP", {{P_VIBE, 1}, {P_REV_DECAY, 0.85f}, {P_REV_RETURN, 0.70f}, {P_SEND_SN1, 0.45f}, {P_SEND_SN2, 0.35f}, {P_SEND_OH, 0.35f},
                  {P_SEND_FM, 0.40f}, {P_FILT_CUT, 0.65f}, {P_FILT_RES, 0.25f}, {P_KICK_DECAY, 0.60f}, {P_SN1_DECAY, 0.60f}, {-1, 0}}, 1.05f},
    /* muffled, a little dirty, as from a worn tape */
    {"LOFI LARVA", {{P_VIBE, 1}, {P_FILT_CUT, 0.50f}, {P_FILT_RES, 0.15f}, {P_DIST_ON, 1}, {P_DIST, 0.22f}, {P_HAT_TONE, 0.30f},
                    {P_KICK_PITCH, 0.38f}, {P_SN1_TONE, 0.40f}, {P_REV_DECAY, 0.30f}, {P_SEND_SN1, 0.15f}, {-1, 0}}, 0.74f},
    /* the kick as a distorted tone (Color), everything driven to the edge */
    {"GABBER FLY", {{P_DIST_ON, 1}, {P_DIST, 0.76f}, {P_KICK_PITCH, 0.55f}, {P_KICK_DECAY, 0.50f}, {P_COL_KICK, 1}, {P_ACCENT, 0.80f},
                    {P_HAT_TONE, 0.60f}, {-1, 0}}, 0.24f},
    /* clap, airy open hat, a little room */
    {"HOUSE MANTIS", {{P_COL_SN2, 1}, {P_OH_DECAY, 0.55f}, {P_HAT_TONE, 0.55f}, {P_VIBE, 1}, {P_REV_DECAY, 0.40f}, {P_SEND_SN2, 0.22f},
                      {P_KICK_DECAY, 0.50f}, {-1, 0}}, 1.0f},
    /* metal: the cymbal, the hats and the FM drum in their second voices, bright */
    {"METAL SWARM", {{P_CYM_DECAY, 0.70f}, {P_COL_CYM, 1}, {P_COL_OH, 1}, {P_HAT_TONE, 0.80f}, {P_FM_CAR, 0.70f}, {P_FM_AMOUNT, 0.70f},
                     {P_COL_FM, 1}, {-1, 0}}, 0.95f},
    /* the toms up front, tuned up, in a room */
    {"TOM SWARM", {{P_TOM_PITCH, 0.55f}, {P_COL_TOMH, 1}, {P_COL_TOML, 1}, {P_VIBE, 1}, {P_REV_DECAY, 0.55f}, {P_SEND_TOM, 0.30f},
                   {-1, 0}}, 0.92f},
};
const int NKITS = (int)(sizeof(KITS) / sizeof(KITS[0]));

void kitValues(int kit, float *out)
{
    for (int p = 0; p < NPARAM; ++p)
        out[p] = PARAMS[p].def;
    if (kit < 0 || kit >= NKITS)
        return;
    for (const auto &s : KITS[kit].set) {
        if (s.p < 0)
            break;
        out[s.p] = s.v;
    }
    for (int p : {P_KICK_LEVEL, P_SN1_LEVEL, P_SN2_LEVEL, P_TOM_LEVEL, P_CYM_LEVEL, P_COW_LEVEL, P_CH_LEVEL, P_OH_LEVEL, P_FM_LEVEL})
        out[p] *= KITS[kit].level;
}
} // namespace df
