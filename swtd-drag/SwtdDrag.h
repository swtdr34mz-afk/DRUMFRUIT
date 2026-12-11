/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* swtd-drag: the pattern out of the plugin and into the DAW, by dragging. Two small keys on the panel, WAV and MIDI:
 * pressed, the plugin renders the pattern (its sounds, its knobs, the tempo) into a file; dragged, the file goes
 * to wherever it is dropped (a track in the DAW, the desktop). The audio is one pass of the pattern, rendered after
 * a pass before it - so the tails at its end ring on into its start and it loops without a seam. The files are kept
 * in Music/<product>/Drags (each drag its own file: a clip already in a project never changes).
 * Header only: the plugin gives a function that fills a Take. Shared by the SWTDR34MZ drum machines. */
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include "../src/SwtdFolder.h"

namespace swtd::drag
{
/* a note of the pattern, for the MIDI file: where (in quarter notes from the start), which, how hard */
struct Note {
    double beat = 0.0;
    int note = 36;
    int vel = 100;
    double len = 0.125;          /* in quarter notes */
    int channel = 0;             /* 1..16; 0: the take's */
};

struct Take {
    juce::AudioBuffer<float> audio;  /* stereo, exactly the pattern's length */
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double beats = 4.0;              /* the pattern's length, in quarter notes */
    std::vector<Note> notes;
    int channel = 10;
    juce::String name;               /* the pattern's name ("" for none) */
};

inline juce::File folder(const juce::String &product)
{
    auto music = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    if (!music.isDirectory())
        music = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    auto d = music.getChildFile("swtdr34mz").getChildFile(product).getChildFile("Drags");
    d.createDirectory();
    return d;
}

/* "DRUMFRUIT INSECT BOOM BAP 126bpm.wav" - a new name each time */
inline juce::File newFile(const juce::String &product, const Take &t, const juce::String &ext)
{
    juce::String base = product;
    if (t.name.trim().isNotEmpty())
        base << " " << t.name.trim();
    base << " " << juce::String(t.bpm, t.bpm == std::floor(t.bpm) ? 0 : 1) << "bpm";
    base = juce::File::createLegalFileName(base);
    return folder(product).getChildFile(base + ext).getNonexistentSibling(true);
}

inline bool writeWav(const juce::File &f, const Take &t)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
    if (!os)
        return false;
    juce::WavAudioFormat wav;
    juce::StringPairArray meta;
    meta.set("bpm", juce::String(t.bpm));
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), t.sampleRate,
                                                                   (unsigned)t.audio.getNumChannels(), 24, meta, 0));
    if (!w)
        return false;
    os.release();   /* (the writer owns it now) */
    return w->writeFromAudioSampleBuffer(t.audio, 0, t.audio.getNumSamples());
}

inline bool writeMidi(const juce::File &f, const Take &t)
{
    constexpr int TPQ = 960;
    juce::MidiMessageSequence meta, track;
    meta.addEvent(juce::MidiMessage::tempoMetaEvent((int)std::lround(60000000.0 / std::max(1.0, t.bpm))), 0);
    meta.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0);
    const int ch = juce::jlimit(1, 16, t.channel);
    auto name = juce::MidiMessage::textMetaEvent(3, t.name.isNotEmpty() ? t.name : juce::String("Pattern"));
    track.addEvent(name, 0);
    const double end = t.beats * TPQ;
    for (const auto &n : t.notes) {
        double on = juce::jlimit(0.0, end - 1.0, n.beat * TPQ);
        double off = juce::jmin(end, on + std::max(0.02, n.len) * TPQ);
        const int c = n.channel > 0 ? juce::jlimit(1, 16, n.channel) : ch;
        track.addEvent(juce::MidiMessage::noteOn(c, juce::jlimit(0, 127, n.note), (juce::uint8)juce::jlimit(1, 127, n.vel)), on);
        track.addEvent(juce::MidiMessage::noteOff(c, juce::jlimit(0, 127, n.note)), off);
    }
    track.updateMatchedPairs();
    track.addEvent(juce::MidiMessage::endOfTrack(), end);
    meta.addEvent(juce::MidiMessage::endOfTrack(), end);
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(TPQ);
    mf.addTrack(meta);
    mf.addTrack(track);
    f.deleteFile();
    juce::FileOutputStream os(f);
    return os.openedOk() && mf.writeTo(os, 1);
}

/* the pattern rendered offline, in blocks: render(L, R, n) plays n samples on; after `beats` quarter notes once
 * (the run-in, its tails), the same again into the take. The caller sets its engine up first. */
inline void renderLoop(Take &t, const std::function<void(float *, float *, int)> &render)
{
    const int len = std::max(1, (int)std::lround(t.beats * 60.0 / t.bpm * t.sampleRate));
    t.audio.setSize(2, len);
    std::vector<float> l(512), r(512);
    for (int s = 0; s < len; s += 512)
        render(l.data(), r.data(), std::min(512, len - s));
    for (int s = 0; s < len; s += 512)
        render(t.audio.getWritePointer(0, s), t.audio.getWritePointer(1, s), std::min(512, len - s));
}

/* a key on the panel: pressed it makes the file, dragged it hands it over */
class Key : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Kind { WAV, MIDI };
    Key(Kind k, juce::String product_, std::function<bool(Take &)> make_)
        : kind(k), product(std::move(product_)), make(std::move(make_))
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        setTooltip(kind == WAV ? "Drag the pattern into your DAW as audio (WAV)"
                               : "Drag the pattern into your DAW as MIDI notes");
    }
    /* the look: the panel's own colours */
    juce::Colour body{0xff2b2e33}, text{0xffc0c5cb}, lit{0xffff8a1f};
    std::function<juce::Font(float)> fontFn;

    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        const float rad = r.getHeight() * 0.22f;
        const bool down = state == Pressed || state == Dragging;
        /* the key's shadow, its body (a little lighter at the top), its rim */
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(r.translated(0.0f, 1.2f), rad);
        juce::ColourGradient grad(body.brighter(down ? 0.05f : 0.28f), r.getX(), r.getY(),
                                  body.darker(down ? 0.1f : 0.25f), r.getX(), r.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(r.translated(0.0f, down ? 0.8f : 0.0f), rad);
        g.setColour(juce::Colours::white.withAlpha(down ? 0.05f : 0.13f));
        g.drawRoundedRectangle(r.reduced(0.6f).translated(0.0f, down ? 0.8f : 0.0f), rad, 0.8f);
        /* an arrow down into a tray, then the word */
        auto c = r.translated(0.0f, down ? 0.8f : 0.0f);
        const bool hot = state != Idle || juce::Time::getMillisecondCounter() < flashUntil;
        g.setColour(hot ? lit : text);
        /* the icon no taller than 22 px, the word as large as fits beside it */
        const float h = std::min(c.getHeight(), 22.0f), ax = c.getX() + 4.0f + h * 0.4f, ay = c.getCentreY();
        juce::Path p;
        p.startNewSubPath(ax, ay - h * 0.26f);
        p.lineTo(ax, ay + h * 0.1f);
        p.startNewSubPath(ax - h * 0.15f, ay - h * 0.04f);
        p.lineTo(ax, ay + h * 0.12f);
        p.lineTo(ax + h * 0.15f, ay - h * 0.04f);
        p.startNewSubPath(ax - h * 0.22f, ay + h * 0.14f);
        p.lineTo(ax - h * 0.22f, ay + h * 0.25f);
        p.lineTo(ax + h * 0.22f, ay + h * 0.25f);
        p.lineTo(ax + h * 0.22f, ay + h * 0.14f);
        g.strokePath(p, juce::PathStrokeType(h * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const juce::String word = kind == WAV ? "WAV" : "MIDI";
        auto area = c.withLeft(ax + h * 0.3f).withTrimmedRight(3.0f);
        float fh = std::min(h * 0.62f, 15.0f);
        auto mk = [&](float sz) { return fontFn ? fontFn(sz) : juce::Font(juce::FontOptions(sz, juce::Font::bold)); };
        auto f = mk(fh);
        for (int i = 0; i < 12 && juce::GlyphArrangement::getStringWidth(f, word) > area.getWidth(); ++i)
            f = mk(fh *= 0.92f);
        g.setFont(f);
        g.drawText(word, area, juce::Justification::centred, false);
    }

    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        state = Pressed;
        repaint();
        /* the file at once (the drag then starts without a wait) */
        file = juce::File();
        Take t;
        if (make && make(t)) {
            auto f = newFile(product, t, kind == WAV ? ".wav" : ".mid");
            if (kind == WAV ? writeWav(f, t) : writeMidi(f, t))
                file = f;
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (state != Pressed || e.getDistanceFromDragStart() < 4 || !file.existsAsFile())
            return;
        state = Dragging;
        repaint();
        juce::Component::SafePointer<Key> self(this);
        juce::DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, this, [self] {
            if (self) {
                self->state = Idle;
                self->repaint();
            }
        });
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (state == Pressed) {
            /* a click, no drag: it lights, says how it works (the tooltip) */
            flashUntil = juce::Time::getMillisecondCounter() + 600;
            juce::Timer::callAfterDelay(650, [self = juce::Component::SafePointer<Key>(this)] {
                if (self)
                    self->repaint();
            });
        }
        if (state != Dragging)
            state = Idle;
        repaint();
    }
    /* (for tests) the last file it made */
    juce::File lastFile() const { return file; }

private:
    enum State { Idle, Pressed, Dragging };
    State state = Idle;
    Kind kind;
    juce::String product;
    std::function<bool(Take &)> make;
    juce::File file;
    juce::uint32 flashUntil = 0;
};
} // namespace swtd::drag
