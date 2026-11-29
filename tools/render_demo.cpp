/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The demo, without a host: every instrument (plain, then with Color), then the factory patterns of bank A, two
 * bars each, into a WAV file (48 kHz, 24 bit, stereo). Prints where each part starts.
 *   render_demo out.wav [bpm] */
#include "Engine.h"
#include "Presets.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

using namespace df;

static void writeWav(const char *path, const std::vector<float> &x, int sr)
{
    FILE *f = std::fopen(path, "wb");
    if (!f) { std::perror(path); std::exit(1); }
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    uint32_t frames = (uint32_t)x.size(), bytes = frames * 2 * 3;
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 6); u16(6); u16(24);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (float v : x) {
        float c = v > 0.999f ? 0.999f : (v < -0.999f ? -0.999f : v);
        int32_t s = (int32_t)(c * 8388607.0f);
        unsigned char b[3] = {(unsigned char)(s & 255), (unsigned char)((s >> 8) & 255), (unsigned char)((s >> 16) & 255)};
        std::fwrite(b, 1, 3, f);
        std::fwrite(b, 1, 3, f);
    }
    std::fclose(f);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "demo.wav";
    double bpm = argc > 2 ? std::atof(argv[2]) : 126.0;
    const int sr = 48000;
    auto e = std::make_unique<Engine>();
    e->prepare((float)sr);
    loadFactoryPatterns(e->patterns);
    std::vector<float> x;
    auto run = [&](int samples, Transport *t) {
        size_t at = x.size();
        x.resize(at + (size_t)samples);
        Transport idle;
        for (int i = 0; i < samples; i += 256) {
            int m = std::min(256, samples - i);
            e->process(x.data() + at + i, nullptr, m, t ? *t : idle);
            if (t) t->ppq += m * (t->bpm / 60.0 / sr);
        }
    };
    auto stamp = [&](const char *what) {
        double s = (double)x.size() / sr;
        std::printf("%d:%04.1f  %s\n", (int)(s / 60), s - 60 * (int)(s / 60), what);
    };

    for (int i = 0; i < NINST; ++i) {
        stamp(INST_NAME[i]);
        Hit h;
        e->play(i, h);
        run(sr * 7 / 10, nullptr);
        if (hasColor(i)) {
            h.color = true;
            e->play(i, h);
            run(sr * 9 / 10, nullptr);
        }
    }
    run(sr / 2, nullptr);
    for (int p = 0; p < 16; ++p) {
        e->reset();
        e->setParam(P_PATTERN, p / 63.0f);
        bool dist = !std::strcmp(e->patterns[p].name, "INDUSTRIAL MOTH") || !std::strcmp(e->patterns[p].name, "GABBER FLY");
        e->setParam(P_DIST_ON, dist ? 1.0f : 0.0f);
        e->setParam(P_DIST, dist ? 0.55f : 0.35f);
        e->setParam(P_SWING, !std::strcmp(e->patterns[p].name, "BUZZ HOUSE") ? 0.24f : 0.0f);
        e->setParam(P_FM_MOD, p == 13 ? 0.7f : PARAMS[P_FM_MOD].def);
        char line[64];
        std::snprintf(line, sizeof line, "A%02d %s%s", p + 1, e->patterns[p].name, dist ? " (distortion)" : "");
        stamp(line);
        Transport t;
        t.playing = true;
        t.bpm = !std::strcmp(e->patterns[p].name, "GABBER FLY") ? 175.0 : (!std::strcmp(e->patterns[p].name, "TRAP CRICKET") ? 140.0 : bpm);
        int bars = e->patterns[p].length > 16 ? 2 : 2;
        int beats = bars * 4 * (e->patterns[p].length > 16 ? 2 : 1);
        run((int)(beats * 60.0 / t.bpm * sr), &t);
        Transport stop;
        run(sr / 3, &stop);
    }
    writeWav(out, x, sr);
    std::printf("%s: %.1f s\n", out, (double)x.size() / sr);
    return 0;
}
