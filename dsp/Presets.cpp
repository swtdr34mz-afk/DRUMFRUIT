/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Presets.h"
#include <cstring>

namespace df
{
namespace
{
/* a pattern written track by track (nullptr: an empty track); 'x' hit, 'X' accent, 'c'/'C' Color, '2'..'4' a roll,
 * '-' late */
struct Def {
    const char *name;
    int length;
    const char *t[NINST];   /* KICK SN1 SN2 TOMH TOML CYM COW CH OH FM */
    int poly[NINST];        /* poly lengths (all 0: no polyrhythm) */
};

const Def FACTORY[] = {
    {"FRUIT TECHNO", 16,
     {"X...x...X...x...", nullptr, "....x.......x...", nullptr, nullptr, nullptr, nullptr,
      "x.x.x.x.x.x.x.xX", "..x...x...x...x.", nullptr},
     {}},
    {"INSECT WARE", 16,
     {"X..x..X...x.X...", "....X.......X..x", nullptr, nullptr, "..........x.....", nullptr, nullptr,
      "xxXxxxXxxxXxxxXx", nullptr, "...x.....x....x."},
     {}},
    {"BUZZ HOUSE", 16,
     {"X...X...X...X...", nullptr, "....c.......c...", nullptr, nullptr, nullptr, nullptr,
      "x.x.x.x.x.x.x.x.", "..X...X...X...X.", nullptr},
     {}},
    {"ELECTRO BEETLE", 16,
     {"X.....x...x.....", "....X.......X...", nullptr, "..............x.", nullptr, nullptr, "x..x..x.........",
      "x.xxx.xxx.xxx.xx", nullptr, "..x.......x..x.."},
     {}},
    {"BREAKBUG", 16,
     {"X.x.......xX....", "....X..x.x..X..x", nullptr, nullptr, nullptr, nullptr, nullptr,
      "x.x.x.xxx.x.x.x.", "..............x.", nullptr},
     {}},
    {"INDUSTRIAL MOTH", 16,
     {"C...C...C...C.C.", nullptr, "....X.......X...", nullptr, "...x......x.....", nullptr, nullptr,
      "xxxxxxxxxxxxxxxx", nullptr, "x..x..x..x..x..x"},
     {}},
    {"DUB WASP", 16,
     {"X.........X.....", nullptr, "....c.......c...", nullptr, nullptr, "X...............", nullptr,
      "..x...x...x...x.", nullptr, ".......x.......x"},
     {}},
    {"ACID ANT", 16,
     {"X...X...X...X...", nullptr, nullptr, nullptr, nullptr, nullptr, "..x...x...x..x..",
      "xXxxxXxxxXxxxXxx", "..x.......x.....", "x.x..x.x.x..x.x."},
     {}},
    {"TRAP CRICKET", 16,
     {"X.....x...X.....", nullptr, "........X.......", nullptr, nullptr, nullptr, nullptr,
      "x.x.x.x2x.x.x3x4", nullptr, "..........x....."},
     {}},
    {"GABBER FLY", 16,
     {"C...C...C...C...", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "..x...x...x...x.",
      "..X...X...X...X.", nullptr},
     {}},
    {"TOM SWARM", 16,
     {"X.......X.......", "....x.......x...", nullptr, "x..x..x.....x.x.", "..x..x..xx.....x", nullptr, nullptr,
      "x.x.x.x.x.x.x.x.", nullptr, nullptr},
     {}},
    {"MINIMAL TICK", 16,
     {"X...X...X...X...", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "..x.x..x..x.x..x",
      nullptr, "...x...-...x..x."},
     {}},
    {"POLY CENTIPEDE", 16,
     {"X...X...X...X...", "x....x....x....", nullptr, "x....", "x.x....", nullptr, "x..x..", "x.x.x.x.x.x.x.x.",
      nullptr, "x..x.x."},
     {16, 15, 16, 5, 7, 16, 6, 16, 16, 7}},
    {"ELECTRO FM BUG", 16,
     {"X.....x...X...x.", "....X.......X...", nullptr, nullptr, nullptr, nullptr, nullptr,
      "x.x.x.x.x.x.x.x.", nullptr, "x.xx.x..x.xx.xx."},
     {}},
    {"CLAP SCARAB", 16,
     {"X..x...xX..x....", nullptr, "....C..x....C...", nullptr, nullptr, nullptr, nullptr,
      "xxx.xxx.xxx.xxx.", "...x...x...x...x", nullptr},
     {}},
    {"CYMBAL CRASH", 32,
     {"X...X...X...X...X...X...X...X.X.", nullptr, "....x.......x.......x.......x2x4",
      nullptr, nullptr, "X...............................", nullptr,
      "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x...", "..x...x...x...x...x...x...x.....", nullptr},
     {}},
};
} // namespace

void loadFactoryPatterns(Pattern *patterns)
{
    for (int i = 0; i < NPATTERN; ++i)
        patterns[i].clear();
    int n = (int)(sizeof(FACTORY) / sizeof(FACTORY[0]));
    for (int i = 0; i < n && i < NPATTERN; ++i) {
        const Def &d = FACTORY[i];
        Pattern &p = patterns[i];
        p.length = (uint8_t)d.length;
        std::strncpy(p.name, d.name, sizeof(p.name) - 1);
        for (int t = 0; t < NINST; ++t) {
            if (d.t[t])
                p.setTrack(t, d.t[t]);
            if (d.poly[t]) {
                p.poly = true;
                p.trackLen[t] = (uint8_t)d.poly[t];
            } else
                p.trackLen[t] = (uint8_t)d.length;
        }
    }
}
} // namespace df
