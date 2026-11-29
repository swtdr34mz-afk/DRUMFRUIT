/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The window: the panel (ui/Panel.h) scaled to the window's size; the window keeps the panel's shape and its size is
 * kept with the project. */
#pragma once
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
    dfui::Panel panel;
};
