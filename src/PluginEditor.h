/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The window: the panel (ui/Panel.h) scaled to the window's size; the window keeps the panel's shape; its size is kept
 * with the project, and a new instance opens at the size last used. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Panel.h"
#include "ui/Studio.h"

namespace dfui
{
/* the bar over the panel: the kit (back / next, its name - a click lists them all -, SAVE as your own) */
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(DrumfruitProcessor &p) : proc(p)
    {
        /* STEMS: every drum as its own WAV (common/SwtdStems.h) */
        stems.paintFn = swtd::stems::barLook([](float s) { return font(s, true); }, 14.0f, 0xffe6e3dc, 0xffff8a2a, 0xff0c0c0d, {0xff3c3e42, 0xff28292c}, {0xff4c4e53, 0xff34363a});
        stems.setBounds(950, 7, 64, H - 14);
        addAndMakeVisible(stems);
        timerCallback();
        startTimerHz(8);
    }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    void refresh() { timerCallback(); }   /* the shown kit, now (for the film, which has no message loop) */
    bool gmShown = true, splitShown = false;                  /* the MIDI map shown on its key */
    std::function<void()> onStudio;              /* PANEL / STUDIO */
    std::function<void()> onDark;                /* DARK / LIGHT: the case */
    juce::String tipAt(juce::Point<int> pt) const;
    bool studio = false;

private:
    enum { B_PREV, B_NEXT, B_KIT, B_SAVE, B_OUTS, B_MIDI, B_STUDIO, B_DARK, B_UNDO, B_REDO, B_LEAD, NB };
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void kitMenu();
    void saveDialog();
    DrumfruitProcessor &proc;
    swtd::stems::Key stems{proc, proc};
    juce::String shown;
    int seenVersion = -1, seenLead = -1;
    std::unique_ptr<juce::AlertWindow> dialog;
};
} // namespace dfui

class DrumfruitEditor : public juce::AudioProcessorEditor
{
public:
    explicit DrumfruitEditor(DrumfruitProcessor &);
    void paint(juce::Graphics &) override {}
    void resized() override;
    bool keyPressed(const juce::KeyPress &k) override { return proc.history.key(k); }
    dfui::Panel &getPanel() { return panel; }
    dfui::Studio &getStudio() { return studio; }
    dfui::Bar &getBar() { return bar; }

private:
    DrumfruitProcessor &proc;
    juce::SharedResourcePointer<dfui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    dfui::Bar bar{proc};
    dfui::Panel panel;
    dfui::Studio studio{proc};                    /* (the STUDIO view: in the panel's place, the bar's key switches) */
    bool sized = false;
private:
/* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "drumfruit", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "drumfruit" };
};
