/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* A working panel for the first builds (every parameter, play/stop, the step): the real panel - the Impact's look -
 * comes once its preview is approved. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class DrumfruitEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DrumfruitEditor(DrumfruitProcessor &);
    void paint(juce::Graphics &) override;
    void resized() override;

private:
    DrumfruitProcessor &proc;
    juce::GenericAudioProcessorEditor generic;
    juce::TextButton play{"PLAY"};
    juce::TextButton pads[df::NINST];
    int step = -1;
    void timerCallback() override;
};
