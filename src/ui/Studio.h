/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The STUDIO view, as in HERZRASEN (one look for every swtdr34mz drum machine): the sequencer in the open, for a mouse
 * in a DAW. Drawn on a 1600-wide sheet, scaled to the panel's width.
 *  - all ten tracks as rows of steps (four pages of 16): accents white, Color and repeats on the trig, micro timing as
 *    its offset, a level meter, mute and solo per track; the length dragged at a track's end (with POLYRHYTHM each
 *    track's own); a track's menu on its name (right click)
 *  - a strip of the voice's knobs per track; a step held (right click on it) makes them its parameter locks - every
 *    knob of the voice, the reverb send too
 *  - a lock lane under the grid: one knob drawn over the steps like automation
 *  - on top: the bank's patterns as tiles with their trigs in small, the swing; at the bottom the pads
 *  - the held step's fields (accent, Color, repeats, micro timing) and the pattern's COPY / PASTE / CLEAR. */
#pragma once
#include "../Grip.h"
#include "../PluginProcessor.h"

namespace dfui
{
class Studio : public juce::Component, private juce::Timer
{
public:
    explicit Studio(DrumfruitProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    bool keyPressed(const juce::KeyPress &k) override;
    void visibilityChanged() override
    {
        if (isVisible()) { startTimerHz(30); timerCallback(); } else stopTimer();
    }
    std::function<bool(const juce::KeyPress &)> onKey;   /* the panel's keys */
    /* (for the snapshot tool: a step held) */
    void hold(int track, int step) { lockT = track; lockS = step; if (track >= 0) proc.selInst.store(track); repaint(); }
    static constexpr float SW = 1600.0f;                 /* the sheet's width */

private:
    DrumfruitProcessor &proc;
    int page = 0, bank = 0;
    bool padsView = false;
    int lockT = -1, lockS = -1;   /* the held step: the strip and the fields write it */
    int laneK = 0;                /* the lane's knob, of the selected track */
    enum Hit { H_NONE, H_STEP, H_ACC, H_NAME, H_MUTE, H_SOLO, H_KNOB, H_MORE, H_PAGE, H_PADS, H_BANK, H_TILE, H_SWING,
               H_LEN, H_LANE, H_LANE_NAME, H_FIELD, H_PAD, H_COPY, H_PASTE, H_CLEAR, H_TEMPO, H_SAMPLE };
    std::unique_ptr<juce::FileChooser> chooser;   /* (SAMPLE: the file dialog, asynchronous) */
    void sampleMenu(int t);
    struct Where {
        Hit what = H_NONE;
        int track = -1, idx = -1;
    };
    Where at(juce::Point<float> q) const;
    juce::Point<float> sheet(juce::Point<float> p) const { return p / scale(); }
    float scale() const { return (float)getWidth() / SW; }
    Where drag;
    Grip grip;                       /* the tempo while the mouse holds it */
    juce::Point<float> downPos;
    float dragStart = 0.0f, dragVal = 0.0f;
    int paintLast = -1;   /* step painting: the last step set, -1 = no paint */
    bool paintOn = false;
    int insT = -1, insS = -1;   /* the step last set with a click: shown in the STEP panel (ESC: off) */
    bool moved = false;
    int shown() const;
    void edit(const std::function<void(df::Pattern &)> &f);
    void trackMenu(int t);
    void lanePaint(juce::Point<float> q, bool erase);
    float knobValue(int t, int k) const;          /* the held step's lock, or the knob */
    void knobSet(int t, int k, float v);
    int fieldGet(const df::Step &s, int f) const;
    juce::String fieldText(const df::Step &s, int f) const;
    df::Pattern snap, clip;
    bool clipOk = false;
    std::array<std::array<uint16_t, df::NINST>, 16> preview{};
    int nowOf(int t) const;
    int tick = 0;
    void timerCallback() override;
};
} // namespace dfui
