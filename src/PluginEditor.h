/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The window: the panel (ui/Panel.h) scaled to the window's size; the window keeps the panel's shape; its size is kept
 * with the project, and a new instance opens at the size last used. */
#pragma once
#include "TipsText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Panel.h"

class DrumfruitEditor : public juce::AudioProcessorEditor
{
public:
    explicit DrumfruitEditor(DrumfruitProcessor &);
    void paint(juce::Graphics &) override {}
    void resized() override;
    dfui::Panel &getPanel() { return panel; }

private:
    DrumfruitProcessor &proc;
    juce::SharedResourcePointer<dfui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    dfui::Panel panel;
    bool sized = false;
private:
/* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "drumfruit", kTips };
    swtd::HelpButton help { "drumfruit" };
};
