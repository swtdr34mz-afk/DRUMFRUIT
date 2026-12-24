/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "PluginEditor.h"
#include "WindowSize.h"

/* the ? key: in the bar, at its right end (as fractions of the width) */
static constexpr float HELP_X = 1.0f - 30.0f / 1280.0f, HELP_Y = 23.0f / 1280.0f, HELP_D = 28.0f / 1280.0f;

namespace dfui
{
namespace
{
const juce::Colour ORANGE_LED(0xffff8a1f);
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 38}, {58, 38}, {104, 250}, {362, 74}, {872, 122}, {1002, 112}, {726, 138}, {1122, 58}, {448, 58}, {512, 58}, {582, 136}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::timerCallback()
{
    int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(n) + (proc.kitEdited() ? "  *" : "");
    if (t != shown || gmShown != proc.gmMap.load() || splitShown != proc.splitOuts.load() || seenVersion != proc.history.version || seenLead != proc.lead.load()) {
        seenVersion = proc.history.version;
        seenLead = proc.lead.load();
        gmShown = proc.gmMap.load();
        splitShown = proc.splitOuts.load();
        shown = t;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    /* graphite, brushed, like the VIBE plate; a dark seam to the panel */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff34363a), 0, 0, juce::Colour(0xff222326), 0, (float)H, false));
    g.fillAll();
    {
        juce::Random rr(4711);
        for (int k = 0; k < 160; k++) {
            float x = rr.nextFloat() * (float)getWidth(), l = 30.0f + rr.nextFloat() * 160.0f, y = 2.0f + rr.nextFloat() * ((float)H - 4.0f);
            g.setColour(juce::Colours::white.withAlpha(0.012f + 0.018f * rr.nextFloat()));
            g.drawLine(x, y, x + l, y, 0.6f);
        }
    }
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawHorizontalLine(0, 0.0f, (float)getWidth());
    g.setColour(juce::Colour(0xff0b0b0c));
    g.fillRect(0.0f, (float)H - 2.0f, (float)getWidth(), 2.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_KIT) {
            /* the kit's name in an LED window, like the display's; a click lists them all */
            g.setColour(juce::Colour(0xff070707));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colour(over ? 0xff5a4a3a : 0xff3a3634));
            g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.2f);
            g.setColour(ORANGE_LED.withAlpha(0.10f));
            g.fillRoundedRectangle(r.reduced(3.0f), 3.0f);
            g.setColour(ORANGE_LED);
            g.setFont(font(18.0f, true));
            g.drawFittedText(shown, r.reduced(14, 0).withTrimmedRight(24).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(ORANGE_LED.darker(0.4f));
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), r.removeFromRight(28.0f), juce::Justification::centred);
            continue;
        }
        if (b == B_LEAD) {   /* who plays the pattern: this machine (DAWLESS) or the DAW */
            g.setColour(juce::Colour(0xff0b0b0c));
            g.fillRoundedRectangle(r, 5.0f);
            for (int k = 0; k < 2; ++k) {
                auto h = (k == 0 ? r.withWidth(84.0f) : r.withTrimmedLeft(84.0f)).reduced(3.0f);
                const bool on = (proc.lead.load() != DrumfruitProcessor::LEAD_OWN) == (k == 1);
                if (on) {
                    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4c4e53), h.getX(), h.getY(), juce::Colour(0xff313337), h.getX(), h.getBottom(), false));
                    g.fillRoundedRectangle(h, 4.0f);
                }
                const auto c = juce::Point<float>(h.getX() + 9.0f, h.getCentreY());
                if (on) { g.setColour(ORANGE_LED.withAlpha(0.28f)); g.fillEllipse(c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f); }
                g.setColour(on ? ORANGE_LED : juce::Colour(0xff2c2420));
                g.fillEllipse(c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
                g.setColour(on ? juce::Colour(0xffe6e3dc) : juce::Colour(0xff8e8b85));
                g.setFont(font(12.5f, true));
                g.drawFittedText(k == 0 ? "DAWLESS" : "DAW", h.withTrimmedLeft(16.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
            g.setColour(juce::Colour(over ? 0xff5a5c60 : 0xff3a3b3e));
            g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
            continue;
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff4c4e53 : 0xff3c3e42), r.getX(), r.getY(),
                                               juce::Colour(over ? 0xff34363a : 0xff28292c), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0x30ffffff));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
        g.setColour(juce::Colour(0xff0c0c0d));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffe6e3dc));
        g.setFont(font(16.0f, true));
        juce::String t = b == B_PREV ? juce::String::fromUTF8("\xe2\x97\x80") : b == B_NEXT ? juce::String::fromUTF8("\xe2\x96\xb6")
                       : b == B_SAVE ? "SAVE" : b == B_UNDO ? "UNDO" : b == B_REDO ? "REDO" : b == B_OUTS ? (splitShown ? "OUTS: SPLIT" : "OUTS: MIX")
                       : b == B_MIDI ? (gmShown ? "MIDI: GM" : "MIDI: CLASSIC") : b == B_STUDIO ? (studio ? "PANEL" : "SEQ")
                       : (proc.darkCase.load() ? "LIGHT" : "DARK");
        if (b == B_STUDIO)
            g.setColour(studio ? ORANGE_LED : juce::Colour(0xffe6e3dc));
        if (b == B_DARK || b == B_UNDO || b == B_REDO)
            g.setFont(font(13.0f, true));
        if ((b == B_UNDO && !proc.history.canUndo()) || (b == B_REDO && !proc.history.canRedo()))
            g.setColour(juce::Colour(0xff77756f));
        if (b == B_MIDI || b == B_OUTS)
            g.setFont(font(14.0f, true));
        g.drawFittedText(t, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void Bar::kitMenu()
{
    juce::PopupMenu m;
    int cur = proc.getCurrentProgram();
    m.addSectionHeader("FACTORY KITS");
    for (int i = 0; i < df::NKITS; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + df::KITS[i].name, true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOUR KITS");
    if (proc.userKits.empty())
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = 0; i < (int)proc.userKits.size(); ++i) {
        int n = df::NKITS + i;
        m.addItem(1 + n, juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.userKits[(size_t)i].name, true, cur == n);
    }
    m.addSeparator();
    m.addItem(10000, "Open the kits folder (share them, add new ones)");
    m.addItem(10001, "Read the kits folder again");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_KIT).toNearestInt())),
                    [self = juce::Component::SafePointer<Bar>(this)](int r) {
                        if (!self)
                            return;
                        if (r == 10000) {
                            auto f = DrumfruitProcessor::kitFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10001)
                            self->proc.loadUserKits();
                        else if (r >= 1)
                            self->proc.setCurrentProgram(r - 1);
                        self->timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE KIT", "The sound of all ten drums (their knobs, Color, distortion, VIBE) as your own kit:",
                                                 juce::MessageBoxIconType::NoIcon);
    juce::String suggest = proc.getProgramName(proc.getCurrentProgram());
    dialog->addTextEditor("name", suggest.startsWith("MY ") ? suggest : "MY " + suggest, "Name");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([self = juce::Component::SafePointer<Bar>(this)](int r) {
        if (!self || !self->dialog)
            return;
        const juce::String name = self->dialog->getTextEditorContents("name");
        self->dialog->setVisible(false);                 /* (the window stays alive after the modal ends: hide it) */
        juce::MessageManager::callAsync([self] { if (self) self->dialog.reset(); });
        if (r == 1 && self->proc.saveKit(name) < 0)
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "SAVE KIT",
                                                   "Could not write into " + DrumfruitProcessor::kitFolder().getFullPathName());
        self->timerCallback();
    }), false);
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    int n = proc.getNumPrograms();
    switch (b) {
    case B_PREV: proc.setCurrentProgram((proc.getCurrentProgram() + n - 1) % n); break;
    case B_NEXT: proc.setCurrentProgram((proc.getCurrentProgram() + 1) % n); break;
    case B_KIT: kitMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_UNDO: proc.history.undo(); break;
    case B_REDO: proc.history.redo(); break;
    case B_LEAD: proc.lead = e.position.x < box(B_LEAD).getX() + 84.0f ? DrumfruitProcessor::LEAD_OWN : DrumfruitProcessor::LEAD_NOTES; break;
    case B_OUTS: proc.splitOuts = !proc.splitOuts.load(); timerCallback(); break;   /* own outputs: copies, or out of the mix */
    case B_MIDI: proc.gmMap = !proc.gmMap.load(); timerCallback(); break;   /* the notes: General MIDI or the old map */
    case B_STUDIO: studio = !studio; if (onStudio) onStudio(); break;
    case B_DARK: if (onDark) onDark(); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace dfui

DrumfruitEditor::DrumfruitEditor(DrumfruitProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(panel);
    addChildComponent(studio);
    /* DARK: this project's choice, or the last one anywhere */
    if (!proc.darkCaseSet.load())
        proc.darkCase = winsize::lastDark();
    bar.onDark = [this] {
        proc.darkCase = !proc.darkCase.load();
        proc.darkCaseSet = true;
        winsize::rememberDark(proc.darkCase.load());
        panel.restyle();
    };
    if (auto *dk = std::getenv("DF_DARK")) proc.darkCase = juce::String(dk) == "1";   /* (the snapshot tool's) */
    bar.onStudio = [this] {
        studio.setVisible(bar.studio);
        panel.setVisible(!bar.studio);
        if (bar.studio) studio.grabKeyboardFocus();
        proc.seqOpen = bar.studio;   /* it opens again where it was left */
    };
    if (proc.seqOpen.load()) { bar.studio = true; bar.onStudio(); }
    if (std::getenv("DF_STUDIO") != nullptr) {   /* (the snapshot tool's: the STUDIO view, a step held) */
        bar.studio = true;
        bar.onStudio();
        if (auto *pk = std::getenv("DF_PICK")) {
            auto a = juce::StringArray::fromTokens(pk, ",", "");
            if (a.size() == 2) studio.hold(a[0].getIntValue(), a[1].getIntValue());
        }
    }
    const double W = dfui::Panel::W, H = dfui::Panel::H + dfui::Bar::H;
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
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72));   /* (the first time: at most 100 %, ~70 % of the screen - hosts add their own frame) */
    s = juce::jlimit(0.34, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    setWantsKeyboardFocus(true);
    help.withManual(kManual, juce::String::fromUTF8("DRUMFRUIT INSECT"));
    addAndMakeVisible(help);
    help.kofiNear(-1.5f, 0.0f);   /* Ko-fi between the last bar button and the ? */
    help.place(HELP_X, -HELP_Y, HELP_D);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        swtd::Found f;
        if (&c == &bar) { f.label = bar.tipAt(pt); return f; }
        juce::String l; f.param = dfui::Panel::tipParam(c, l); f.label = l;
        return f;
    });
}

juce::String dfui::Bar::tipAt(juce::Point<int> pt) const
{
    return box(B_UNDO).contains(pt.toFloat()) ? "BAR UNDO" : box(B_REDO).contains(pt.toFloat()) ? "BAR REDO" : box(B_LEAD).contains(pt.toFloat()) ? "BAR DAWLESS DAW" : "";
}

void DrumfruitEditor::resized()
{
    help.place(HELP_X, -HELP_Y, HELP_D);   /* (the ? in the bar, at its right end) */
    float s = (float)getWidth() / (float)dfui::Panel::W;
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, dfui::Panel::W, dfui::Bar::H);
    panel.setTransform(juce::AffineTransform::scale(s).translated(0.0f, (float)dfui::Bar::H * s));
    studio.setBounds(0, 0, dfui::Panel::W, dfui::Panel::H);
    studio.setTransform(panel.getTransform());
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember((double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<dfui::Shared> r0;
};

} // namespace

juce::AudioProcessorEditor *DrumfruitProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new DrumfruitEditor(*this); }
