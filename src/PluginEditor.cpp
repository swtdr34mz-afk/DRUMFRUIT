/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "PluginEditor.h"

DrumfruitEditor::DrumfruitEditor(DrumfruitProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    setResizable(true, true);
    const double ratio = (double)dfui::Panel::W / (double)dfui::Panel::H;
    setResizeLimits(dfui::Panel::W / 3, dfui::Panel::H / 3, dfui::Panel::W * 2, dfui::Panel::H * 2);
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(ratio);
    float s = juce::jlimit(0.34f, 2.0f, proc.uiScale.load());
    setSize((int)std::lround(dfui::Panel::W * s), (int)std::lround(dfui::Panel::H * s));
}

void DrumfruitEditor::resized()
{
    float s = (float)getWidth() / (float)dfui::Panel::W;
    panel.setTransform(juce::AffineTransform::scale(s));
    proc.uiScale = s;
}

juce::AudioProcessorEditor *DrumfruitProcessor::createEditor() { return new DrumfruitEditor(*this); }
