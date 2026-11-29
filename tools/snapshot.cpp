/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing - and the plugin's basics on
 * the way: it plays a bar, its state is saved and loaded again, and a right click on every knob changes nothing.
 *   DrumfruitShot out.png [scale] [vibe] */
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    DrumfruitProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.setInternalPlay(true);
    juce::AudioBuffer<float> buf(2, 512);
    float peak = 0.0f;
    for (int b = 0; b < 160; b++) {
        juce::MidiBuffer m;
        if (b == 3)
            m.addEvent(juce::MidiMessage::noteOn(10, 48, (juce::uint8)120), 7);   /* the kick with Color, accented */
        buf.clear();
        proc.processBlock(buf, m);
        peak = juce::jmax(peak, buf.getMagnitude(0, 512));
    }
    juce::MemoryBlock st;
    proc.getStateInformation(st);
    proc.setStateInformation(st.getData(), (int)st.getSize());
    std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());

    if (argc > 3 && juce::String(argv[3]) == "vibe") {
        /* the VIBE strip on, a few sends up (for the picture) */
        auto set = [&](int p, float v) { proc.param(p)->setValueNotifyingHost(v); };
        set(df::P_VIBE, 1.0f);
        set(df::P_SEND_SN1, 0.55f);
        set(df::P_SEND_SN2, 0.4f);
        set(df::P_SEND_CYM, 0.3f);
        set(df::P_SEND_OH, 0.35f);
        set(df::P_SEND_FM, 0.6f);
        set(df::P_FILT_CUT, 0.82f);
        set(df::P_FILT_RES, 0.3f);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(juce::roundToInt(dfui::Panel::W * scale / scale), juce::roundToInt(dfui::Panel::H));
    auto *ded = dynamic_cast<DrumfruitEditor *>(ed.get());
    ded->getPanel().poll();
    {
        /* every child right-clicked and right-dragged: nothing may change */
        std::vector<float> before;
        for (auto *p : proc.getParameters())
            before.push_back(p->getValue());
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        juce::ModifierKeys right(juce::ModifierKeys::rightButtonModifier);
        int n = 0;
        for (auto *k : ded->getPanel().getChildren()) {
            auto pos = k->getLocalBounds().getCentre().toFloat();
            auto t = juce::Time::getCurrentTime();
            juce::MouseEvent down(src, pos, right, 1.0f, 0, 0, 0, 0, k, k, t, pos, t, 1, false);
            juce::MouseEvent drag(src, pos.translated(0, -60), right, 1.0f, 0, 0, 0, 0, k, k, t, pos, t, 1, true);
            k->mouseDown(down);
            k->mouseDrag(drag);
            k->mouseUp(drag);
            n++;
        }
        int changed = 0;
        auto ps = proc.getParameters();
        for (int i = 0; i < ps.size(); i++)
            if (ps[i]->getValue() != before[(size_t)i]) {
                changed++;
                std::printf("right click changed %s\n", ps[i]->getName(40).toRawUTF8());
            }
        std::printf("right-click test: %d parts, %d parameters changed\n", n, changed);
        if (changed)
            return 1;
    }
    juce::Image img(juce::Image::RGB, juce::roundToInt(dfui::Panel::W * scale), juce::roundToInt(dfui::Panel::H * scale), true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        ded->getPanel().paintEntireComponent(g, true);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat png;
    png.writeImageToStream(img, os);
    std::printf("%s: %d x %d\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
