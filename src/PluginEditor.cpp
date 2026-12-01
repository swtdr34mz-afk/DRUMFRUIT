/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "PluginEditor.h"
#include "WindowSize.h"

DrumfruitEditor::DrumfruitEditor(DrumfruitProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    const double W = dfui::Panel::W, H = dfui::Panel::H;
    /* as large as fits the screen at most (and the first time, that large) */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the size it was left at - read before the limits below resize the empty window (that resize would overwrite
     * it with the smallest size); a new instance: the size last used anywhere */
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.34), (int)(H * 0.34), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    double s = keptSet ? kept : winsize::last(fit);   /* (the first time: as large as fits - the print reads better) */
    s = juce::jlimit(0.34, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    addAndMakeVisible(help);
    help.place(0.468f, 0.078f, 0.012f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        juce::String l; f.param = dfui::Panel::tipParam(c, l); f.label = l;
        return f;
    });
}

void DrumfruitEditor::resized()
{
    help.place(0.468f, 0.078f, 0.012f);
    float s = (float)getWidth() / (float)dfui::Panel::W;
    panel.setTransform(juce::AffineTransform::scale(s));
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember((double)s);
}

juce::AudioProcessorEditor *DrumfruitProcessor::createEditor() { return new DrumfruitEditor(*this); }
