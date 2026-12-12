/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* The panel: the DrumBrute Impact's layout, 1280 x 920 units, drawn as the real thing (Render.h). The static parts
 * - the case's paint, the print, the dust - are one picture, made again only when the size changes; knobs, buttons,
 * pads, the display and the LEDs are their own components above it.
 *
 * Playing it as the Impact: the pads play (with COLOR held: their Color sound; ACCNT mode: accented); TYPE picks
 * which tom and which of cymbal and cowbell its pad plays (and which the Cym/Cow LEVEL sets). The step buttons, by
 * mode: STEP - the selected instrument's events on the 16 steps of the page shown (COLOR held: Color events), ACCNT -
 * its accents, PTRN - the pattern in the bank, BANK - the bank. << >> page through a longer pattern. A right click on
 * any knob opens the host's menu for its parameter (MIDI learn, automation); it never changes a value.
 *
 * Under the orange strip: the VIBE strip, a plate screwed on (not on the Impact): ORIGINAL | VIBE, the master filter
 * (cutoff, resonance, LP / BP / HP) and the reverb (decay, return, a send for each pad). In ORIGINAL it is dimmed and
 * silent. */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "Render.h"

namespace dfui
{
class Panel : public juce::Component, private juce::Timer
{
public:
    /* the parameter (or the label) of the control c (tooltips: SwtdHelp.h) */
    static juce::AudioProcessorParameter *tipParam(juce::Component &c, juce::String &label);
    static constexpr int W = 1280, H = 940;
    /* the layout's bands (see Panel.cpp): a point as built, where it is now */
    struct Band {
        float y0, y1, dy;
    };
    static const Band BANDS[4];
    static float placedY(float y)
    {
        for (const auto &b : BANDS)
            if (y >= b.y0 && y < b.y1)
                return y + b.dy;
        return y;
    }
    /* and back: a point as placed, where it was built */
    static juce::Point<float> builtAt(juce::Point<float> p)
    {
        for (const auto &b : BANDS)
            if (p.y - b.dy >= b.y0 && p.y - b.dy < b.y1)
                return {p.x, p.y - b.dy};
        return p;
    }
    explicit Panel(DrumfruitProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void poll();                                   /* the live parts brought up to date (the timer's work) */
    void restyle() { bg = {}; repaint(); }         /* (DARK switched: the face made anew) */

    struct Knob;
    struct Btn;
    struct Pad;
    struct Led;
    struct Display;

private:
    DrumfruitProcessor &proc;
    juce::SharedResourcePointer<Workers> workers;   /* (all cores make the pictures; stopped with the last window) */
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::unique_ptr<juce::Component> phone;
    /* WAV / MIDI: the pattern dragged out into the DAW (swtd-drag/) */
    std::unique_ptr<swtd::drag::Key> dragWav, dragMidi;
    std::vector<Knob *> knobs;
    std::vector<Btn *> steps;
    std::vector<Pad *> pads;
    std::vector<Led *> leds;
    Display *display = nullptr;
    Knob *cymLevel = nullptr;
    std::vector<juce::Component *> vibeParts;     /* the VIBE strip's controls (dimmed in ORIGINAL) */
    float vibeShown = -1.0f;
    bool colorHeld = false, shiftHeld = false, colorLatched = false;
    /* the buttons' latched states, as on the Impact: ERASE or COPY armed (then a pad, PTRN + a step, BANK + a
     * step), LAST STEP armed, CURRENT TRACK for swing and random, the selected step (its repeats, its shift) */
    enum Arm { ARM_NONE, ARM_ERASE, ARM_COPY };
    int armed = ARM_NONE, armKind = 0, copyFrom = -1;
    bool lastStepArmed = false, ctSwing = false, ctRandom = false;
    int selStep = -1;
    std::vector<double> taps;
    int flashStep = -1;
    juce::uint32 flashUntil = 0;
    /* the running light: the step the shown track is on (with polyrhythm each track wraps at its own length), -1 stopped */
    int trackStepNow() const
    {
        const long long k = proc.stepCount.load();
        return k < 0 ? -1 : (int)(k % std::max(1, snap.lengthOf(proc.selInst.load())));
    }
    df::Pattern snap;                              /* the pattern shown, copied once each poll */
    int shownPattern() const;
    void setPatternParam(int n);
    void editPattern(int index, const std::function<void(df::Pattern &)> &f);
    void tap();
    void stripTouched(int zone);
    struct Strip;
    Strip *strip = nullptr;

    void build();
    void relayout();
    void renderBackground(float sc);
    void timerCallback() override { poll(); }
    void stepPressed(int i);
    void padPressed(int pad);
    int padInstrument(int pad) const;
    float stepLit(int i) const;
    juce::Colour stepColour(int i) const;

    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};

/* the fonts (Fira Sans) */
/* the fonts (Fira Sans), shared by all open windows */
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold;
};
juce::Font font(float size, bool bold = false);
} // namespace dfui
