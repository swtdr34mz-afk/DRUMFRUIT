/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The demo, filmed by the plugin itself: one minute at 128 BPM (32 bars), the panel played as a player would - the
 * patterns changing, the knobs turned, Color held, the roller and looper touched, distortion and VIBE switched in -
 * every frame of the panel drawn as the plugin draws it, and its sound. For the YouTube film (tools/edit_film.py
 * cuts it).
 *   DrumfruitFilm OUTDIR [scale]     -> OUTDIR/f00000.jpg ..., OUTDIR/audio.wav, OUTDIR/meters.csv */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using namespace df;

namespace
{
constexpr double BPM = 128.0, FPS = 30.0, SR = 48000.0;
constexpr int BARS = 32;
constexpr int SPF = (int)(SR / FPS);                    /* samples a frame */

Pattern make(std::initializer_list<std::pair<int, const char *>> tracks)
{
    Pattern p;
    for (auto &t : tracks)
        p.setTrack(t.first, t.second);
    return p;
}
float smoothstep(float a, float b, float x)
{
    float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
/* there and back within a span (0..1 of it): up to the peak at 60 %, back by its end */
float swell(float t, float from, float to)
{
    float u = t < 0.6f ? smoothstep(0.0f, 0.6f, t) : 1.0f - smoothstep(0.6f, 1.0f, t);
    return from + (to - from) * u;
}

void writeWav(const juce::File &f, const juce::AudioBuffer<float> &b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os(new juce::FileOutputStream(f));
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate(SR).withNumChannels(2).withBitsPerSample(24);
    auto w = wav.createWriterFor(os, opts);
    w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
} // namespace

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "film");
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 2.0f;
    out.createDirectory();

    DrumfruitProcessor proc;
    proc.setPlayConfigDetails(0, 2, SR, SPF);
    proc.prepareToPlay(SR, SPF);
    auto set = [&](int p, float v) { proc.param(p)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v)); };

    /* ---- the patterns (bank A): the base groove and, for each instrument's bar, the groove with it in front */
    const char *K = "X...x...X...x...", *CLAP = "....C.......C...", *CH8 = "x.x.x.x.x.x.x.xX", *OHOFF = "..x...x...x...x.";
    enum { P_INTRO, P_INTRO2, P_MAIN, P_FK, P_FS1, P_FS2, P_FT, P_FC, P_FH, P_FFM, P_FILL, P_COLOR, P_POLY, P_BREAK, P_DROP, P_END, P_SILENT };
    proc.setPattern(P_INTRO, make({{I_KICK, "C...C...C...C..."}, {I_CYM, "X..............."}}));
    proc.setPattern(P_INTRO2, make({{I_KICK, "C...C...C...C.CC"}, {I_CH, "..x...x...x.xxxx"}, {I_SN2, "............C..C"}}));
    proc.setPattern(P_MAIN, make({{I_KICK, K}, {I_SN2, CLAP}, {I_CH, CH8}, {I_OH, OHOFF}, {I_FM, "..x.....x..x...."}}));
    proc.setPattern(P_FK, make({{I_KICK, "C..xX..xC.x.X..x"}, {I_SN2, CLAP}, {I_CH, CH8}}));
    proc.setPattern(P_FS1, make({{I_KICK, K}, {I_SN1, "....X..x.xX.X.xx"}, {I_CH, CH8}}));
    proc.setPattern(P_FS2, make({{I_KICK, K}, {I_SN2, "....C..c....C.cC"}, {I_CH, CH8}, {I_OH, OHOFF}}));
    proc.setPattern(P_FT, make({{I_KICK, K}, {I_SN2, CLAP}, {I_TOMH, "x..x..x.....x.x."}, {I_TOML, "..x..x..xx.x...x"}}));
    proc.setPattern(P_FC, make({{I_KICK, K}, {I_SN2, CLAP}, {I_CYM, "X.......x......."}, {I_COW, "..x..x..x.xx.x.x"}}));
    proc.setPattern(P_FH, make({{I_KICK, K}, {I_SN2, CLAP}, {I_CH, "xxxxXxxx2xxxXxx3"}, {I_OH, "..x...X...x...X."}}));
    proc.setPattern(P_FFM, make({{I_KICK, K}, {I_SN2, CLAP}, {I_FM, "x.xx.x.xc.x.xx.C"}, {I_CH, CH8}}));
    proc.setPattern(P_FILL, make({{I_KICK, "X...x...X.x.x.xx"}, {I_TOMH, "........x.x.x..."}, {I_TOML, ".........x.x.xxx"}, {I_SN1, "............xxXX"}, {I_CH, "x.x.x.x........."}}));
    proc.setPattern(P_COLOR, make({{I_KICK, "C...x...C...x.c."}, {I_SN2, "....c.......C..."}, {I_CH, "xcxcxcxcxcxcxcxc"}, {I_FM, "c..c..c...c..c.."}, {I_TOML, "...........c..c."}, {I_SN1, "...........C...."}}));
    {
        Pattern p = make({{I_KICK, "X...x...X...x..."}, {I_SN2, "....C......."}, {I_TOMH, "x...."}, {I_TOML, "x.x...."}, {I_COW, "x..x.."}, {I_CH, CH8}, {I_FM, "x..x.x."}});
        p.poly = true;
        const int L[NINST] = {16, 16, 12, 5, 7, 16, 6, 16, 16, 7};
        for (int i = 0; i < NINST; i++)
            p.trackLen[i] = (uint8_t)L[i];
        proc.setPattern(P_POLY, p);
    }
    proc.setPattern(P_BREAK, make({{I_SN2, "....C.......C..."}, {I_CH, "..x...x...x...x."}, {I_OH, "x.......x......."}, {I_FM, "x..c..x...x.c..x"}, {I_CYM, "X..............."}}));
    proc.setPattern(P_DROP, make({{I_KICK, "C...x...C...x.x."}, {I_SN2, "....C.......C..c"}, {I_CH, "xxXxxxXxxxXxxxXx"}, {I_OH, "..x...x...x...x."}, {I_FM, "..x..c..x..x.c.."}, {I_COW, "..........x..x.."}}));
    proc.setPattern(P_END, make({{I_KICK, "C..............."}, {I_CYM, "X..............."}, {I_SN2, "C..............."}}));
    proc.setPattern(P_SILENT, Pattern());

    /* bar -> its pattern */
    const int PAT[BARS] = {P_INTRO, P_INTRO2, P_MAIN, P_MAIN, P_FK, P_FS1, P_FS2, P_FT, P_FC, P_FH, P_FFM, P_FILL,
                           P_COLOR, P_COLOR, P_MAIN, P_MAIN, P_MAIN, P_MAIN, P_POLY, P_POLY, P_FK, P_DROP,
                           P_BREAK, P_BREAK, P_DROP, P_DROP, P_DROP, P_FILL, P_DROP, P_DROP, P_END, P_SILENT};
    /* the instrument each bar is about (the step buttons show its track) */
    const int SEL[BARS] = {I_KICK, I_KICK, I_KICK, I_CH, I_KICK, I_SN1, I_SN2, I_TOMH, I_COW, I_CH, I_FM, I_TOML,
                           I_CH, I_FM, I_SN2, I_CH, I_KICK, I_CH, I_TOML, I_FM, I_KICK, I_KICK,
                           I_FM, I_SN2, I_KICK, I_CH, I_KICK, I_SN1, I_KICK, I_FM, I_KICK, I_KICK};

    /* the starting sound */
    set(P_TEMPO, (float)((BPM - 30.0) / 270.0));
    set(P_PATTERN, (float)PAT[0] / 63.0f);
    set(P_DIST_ON, 0.0f);
    set(P_DIST, 0.3f);
    set(P_VIBE, 0.0f);
    set(P_KICK_DECAY, 0.5f);
    set(P_MASTER, 0.72f);
    set(P_REV_DECAY, 0.55f);
    set(P_REV_RETURN, 0.65f);
    proc.uiScaleSet = true;

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(dfui::Panel::W, dfui::Panel::H);
    auto &panel = dynamic_cast<DrumfruitEditor *>(ed.get())->getPanel();
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    auto press = [&](float x, float y, bool down) {
        y = dfui::Panel::placedY(y);    /* (the presses written in the panel's build coordinates) */
        auto *c = panel.getComponentAt((int)x, (int)y);
        if (c == nullptr || c == &panel)
            return;
        auto pos = c->getLocalPoint(&panel, juce::Point<float>(x, y));
        auto t = juce::Time::getCurrentTime();
        juce::ModifierKeys mods(down ? juce::ModifierKeys::leftButtonModifier : 0);
        juce::MouseEvent e(src, pos, mods, 1.0f, 0, 0, 0, 0, c, c, t, pos, t, 1, false);
        if (down)
            c->mouseDown(e);
        else
            c->mouseUp(e);
    };

    const int frames = (int)std::lround(BARS * 4.0 * 60.0 / BPM * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF), blk(2, SPF);
    juce::FileOutputStream meters(out.getChildFile("meters.csv"));
    meters.setPosition(0);
    meters.truncate();
    meters << "frame,beat";
    for (int i = 0; i < NINST; i++)
        meters << "," << INST_SHORT[i];
    meters << "\n";
    juce::JPEGImageFormat jpg;
    jpg.setQuality(0.92f);
    const int IW = (int)std::lround(dfui::Panel::W * scale), IH = (int)std::lround(dfui::Panel::H * scale);
    bool colorDown = false, cymCow = false;

    proc.setInternalPlay(true);
    for (int f = 0; f < frames; f++) {
        const double beat = f * BPM / 60.0 / FPS;
        const int bar = juce::jlimit(0, BARS - 1, (int)(beat / 4.0));
        const float t = (float)(beat / 4.0 - bar);           /* 0..1 within the bar */
        /* the next bar's pattern, chosen during this one (it starts at the end of this one) */
        set(P_PATTERN, (float)(t > 0.1f ? PAT[juce::jmin(BARS - 1, bar + 1)] : PAT[bar]) / 63.0f);
        proc.selInst = SEL[bar];

        /* ---- the knobs, the switches, the strip */
        switch (bar) {
        case 4: set(P_KICK_PITCH, swell(t, 0.4f, 0.75f)); set(P_KICK_DECAY, swell(t, 0.5f, 0.85f)); break;
        case 5: set(P_SN1_TONE, swell(t, 0.5f, 0.95f)); set(P_SN1_DECAY, swell(t, 0.45f, 0.8f)); break;
        case 6: set(P_SN2_TONE, swell(t, 0.55f, 0.15f)); set(P_SN2_DECAY, swell(t, 0.4f, 0.75f)); break;
        case 7: set(P_TOM_PITCH, swell(t, 0.45f, 0.85f)); break;
        case 8:
            set(P_CYM_DECAY, swell(t, 0.55f, 0.9f));
            if (t > 0.45f && !cymCow) {                         /* TYPE: the pad to the cowbell */
                press(761, 500, true);
                press(761, 500, false);
                cymCow = true;
            }
            break;
        case 9:
            if (cymCow) {
                press(761, 500, true);
                press(761, 500, false);
                cymCow = false;
            }
            set(P_HAT_TONE, swell(t, 0.5f, 0.92f));
            set(P_OH_DECAY, swell(t, 0.4f, 0.8f));
            break;
        case 10: set(P_FM_MOD, swell(t, 0.45f, 0.85f)); set(P_FM_AMOUNT, swell(t, 0.4f, 0.8f)); set(P_FM_CAR, swell(t, 0.4f, 0.6f)); break;
        case 14: proc.stripZone = t < 0.5f ? 1 : 2; break;                                  /* ROLLER: the clap */
        case 15: proc.stripZone = t < 0.5f ? 2 : 3; break;                                  /* ... the hats */
        case 16: proc.stripZone = -1; set(P_SWING, swell(t, 0.0f, 0.95f)); break;
        case 17: set(P_SWING, 0.0f); set(P_RANDOM, swell(t, 0.0f, 0.7f)); break;
        case 18: set(P_RANDOM, 0.0f); break;
        case 20: set(P_DIST_ON, 1.0f); set(P_DIST, 0.25f + 0.6f * smoothstep(0.0f, 0.8f, t)); break;
        case 21: set(P_DIST, 0.85f - 0.25f * smoothstep(0.3f, 1.0f, t)); break;
        case 22:
            set(P_DIST_ON, 0.0f);
            set(P_VIBE, 1.0f);
            set(P_SEND_SN2, 0.7f);
            set(P_SEND_OH, 0.5f);
            set(P_SEND_FM, 0.8f);
            set(P_SEND_CYM, 0.6f);
            set(P_SEND_CH, 0.35f);
            set(P_FILT_TYPE, 0.0f);
            set(P_FILT_RES, 0.45f);
            set(P_FILT_CUT, 0.22f + 0.4f * t);
            break;
        case 23:
            set(P_FILT_CUT, 0.62f + 0.38f * smoothstep(0.0f, 0.9f, t));
            proc.stripZone = t > 0.5f ? (t > 0.75f ? 3 : 2) : -1;                        /* a snare roll up */
            break;
        case 24: proc.stripZone = -1; set(P_DIST_ON, 1.0f); set(P_DIST, 0.55f); set(P_FILT_CUT, 1.0f); break;
        case 26: proc.stripZone = t < 0.5f ? 0 : 1; proc.rollerMode = false; break;     /* LOOPER: 1/4, then 1/8 */
        case 27:
            proc.rollerMode = true;
            proc.stripZone = t > 0.5f ? (t > 0.75f ? 3 : 2) : -1;                        /* the snare rolled into it */
            break;
        case 28: proc.stripZone = -1; break;
        case 29: set(P_FILT_RES, 0.55f); break;
        case 30: set(P_DIST_ON, 0.0f); set(P_REV_DECAY, 0.85f); break;
        default: break;
        }
        /* COLOR held through bars 12 and 13 */
        bool wantColor = bar == 12 || bar == 13;
        if (wantColor != colorDown) {
            press(160, 826, wantColor);
            colorDown = wantColor;
        }
        if (bar == 23 || bar == 27)
            proc.selInst = I_SN1;

        /* ---- the sound */
        blk.clear();
        juce::MidiBuffer m;
        proc.processBlock(blk, m);
        for (int c = 0; c < 2; c++)
            all.copyFrom(c, f * SPF, blk, c, 0, SPF);

        /* ---- the picture */
        panel.poll();
        juce::Image img(juce::Image::RGB, IW, IH, true);
        {
            juce::Graphics g(img);
            g.addTransform(juce::AffineTransform::scale(scale));
            panel.paintEntireComponent(g, true);
        }
        juce::File jf = out.getChildFile(juce::String::formatted("f%05d.jpg", f));
        jf.deleteFile();
        {
            juce::FileOutputStream os(jf);
            jpg.writeImageToStream(img, os);
        }
        meters << f << "," << juce::String(beat, 4);
        for (int i = 0; i < NINST; i++)
            meters << "," << juce::String(proc.meter[i].load(), 4);
        meters << "\n";
        if (f % 150 == 0)
            std::printf("frame %d / %d (bar %d)\n", f, frames, bar), std::fflush(stdout);
    }
    meters.flush();
    writeWav(out.getChildFile("audio.wav"), all);
    std::printf("%d frames, %.1f s\n", frames, frames / FPS);
    return 0;
}
