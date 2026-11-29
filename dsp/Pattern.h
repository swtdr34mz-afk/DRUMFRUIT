/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* A pattern, as the DrumBrute Impact keeps one: ten tracks of up to 64 steps. Each step on or off, with its accent,
 * its Color, its repeats (1..4: a roll inside the step) and a shift of its timing (-50..+50 % of a step). The
 * pattern's length (16..64, in 16-step pages, or any number of steps), and with POLYRHYTHM on each track its own
 * length. Each track's own swing and randomness (never less than the pattern's). */
#pragma once
#include <cstdint>
#include "Params.h"

namespace df
{
constexpr int MAXSTEP = 64;
enum StepFlag : uint8_t { S_ON = 1, S_ACC = 2, S_COL = 4 };

struct Step {
    uint8_t f = 0;          /* StepFlag */
    uint8_t rep = 1;        /* 1..4 */
    int8_t shift = 0;       /* -50..+50: a percentage of a step */
};

struct Pattern {
    Step s[NINST][MAXSTEP];
    uint8_t length = 16;            /* 1..64 */
    bool poly = false;
    uint8_t trackLen[NINST];        /* with poly: 1..64 */
    uint8_t trackSwing[NINST];      /* 0: the pattern's; else 50..75 */
    uint8_t trackRandom[NINST];     /* 0: the pattern's; else 1..100 (never less than the pattern's) */
    char name[20] = {};
    Pattern() { clear(); }
    void clear()
    {
        for (auto &t : s)
            for (auto &x : t)
                x = Step();
        length = 16;
        poly = false;
        for (int i = 0; i < NINST; ++i)
            trackLen[i] = 16, trackSwing[i] = 0, trackRandom[i] = 0;
        name[0] = 0;
    }
    int lengthOf(int track) const { return poly ? trackLen[track] : length; }
    /* a track written as text: '.' rest, 'x' a hit, 'X' accented, 'c' with Color, 'C' accented with Color,
     * '2'..'4' a hit repeated (a roll), '-' a hit shifted late (a quarter of a step) */
    void setTrack(int track, const char *txt);
};
} // namespace df
