/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "PluginEditor.h"

DrumfruitEditor::DrumfruitEditor(DrumfruitProcessor &p) : AudioProcessorEditor(p), proc(p), generic(p)
{
    addAndMakeVisible(generic);
    addAndMakeVisible(play);
    play.onClick = [this] { proc.setInternalPlay(!proc.internalPlaying()); };
    for (int i = 0; i < df::NINST; ++i) {
        pads[i].setButtonText(df::INST_SHORT[i]);
        pads[i].onClick = [this, i] {
            auto m = juce::ModifierKeys::getCurrentModifiers();
            proc.pad(i, 1.0f, m.isShiftDown(), m.isAltDown() || m.isCommandDown());
        };
        addAndMakeVisible(pads[i]);
    }
    setSize(760, 640);
    startTimerHz(20);
}

void DrumfruitEditor::timerCallback()
{
    play.setButtonText(proc.internalPlaying() ? "STOP" : "PLAY");
    int s = proc.stepNow.load();
    if (s != step) {
        step = s;
        repaint(0, 0, getWidth(), 40);
    }
}

void DrumfruitEditor::paint(juce::Graphics &g)
{
    g.fillAll(juce::Colour(0xff1b1b1b));
    g.setColour(juce::Colour(0xffe8e4da));
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText("DRUMFRUIT INSECT", 12, 8, 300, 24, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(14.0f));
    g.drawText(step >= 0 ? "STEP " + juce::String(step + 1) : "STOPPED", 330, 8, 120, 24, juce::Justification::centredLeft);
}

void DrumfruitEditor::resized()
{
    play.setBounds(getWidth() - 100, 8, 88, 26);
    auto r = getLocalBounds().withTrimmedTop(42);
    auto row = r.removeFromTop(36).reduced(8, 2);
    int w = row.getWidth() / df::NINST;
    for (auto &b : pads)
        b.setBounds(row.removeFromLeft(w).reduced(2, 0));
    generic.setBounds(r);
}

juce::AudioProcessorEditor *DrumfruitProcessor::createEditor() { return new DrumfruitEditor(*this); }
