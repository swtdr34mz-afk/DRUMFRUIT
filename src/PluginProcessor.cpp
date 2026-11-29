/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace df;

namespace
{
juce::String textOf(int p, float v)
{
    char b[32];
    paramText(p, v, b, (int)sizeof b);
    return b;
}

/* a pattern into a stream and back (the project's state); version 1 */
void writePattern(juce::OutputStream &o, const Pattern &p)
{
    o.writeByte((char)p.length);
    o.writeBool(p.poly);
    o.writeString(p.name);
    for (int t = 0; t < NINST; ++t) {
        o.writeByte((char)p.trackLen[t]);
        o.writeByte((char)p.trackSwing[t]);
        for (int s = 0; s < MAXSTEP; ++s) {
            o.writeByte((char)p.s[t][s].f);
            o.writeByte((char)p.s[t][s].rep);
            o.writeByte((char)p.s[t][s].shift);
        }
    }
}

bool readPattern(juce::InputStream &in, Pattern &p)
{
    p.clear();
    p.length = (uint8_t)juce::jlimit(1, MAXSTEP, (int)(uint8_t)in.readByte());
    p.poly = in.readBool();
    in.readString().copyToUTF8(p.name, sizeof(p.name));
    for (int t = 0; t < NINST; ++t) {
        p.trackLen[t] = (uint8_t)juce::jlimit(1, MAXSTEP, (int)(uint8_t)in.readByte());
        p.trackSwing[t] = (uint8_t)juce::jlimit(0, 75, (int)(uint8_t)in.readByte());
        for (int s = 0; s < MAXSTEP; ++s) {
            p.s[t][s].f = (uint8_t)(in.readByte() & 7);
            p.s[t][s].rep = (uint8_t)juce::jlimit(1, 4, (int)(uint8_t)in.readByte());
            p.s[t][s].shift = (int8_t)juce::jlimit(-50, 50, (int)(int8_t)in.readByte());
        }
    }
    return !in.isExhausted() || in.getPosition() > 0;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout DrumfruitProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; ++p) {
        const ParamDef &d = PARAMS[p];
        juce::ParameterID id{d.id, 1};
        switch (d.kind) {
        case K_ONOFF:
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, d.def >= 0.5f));
            break;
        case K_FTYPE:
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, juce::StringArray("LP", "BP", "HP"), stepOf(p, d.def)));
            break;
        case K_CHOICE: {
            juce::StringArray c;
            for (int i = 0; i < NDIV; ++i)
                c.add(DIV_NAME[i]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, c, stepOf(p, d.def)));
            break;
        }
        case K_PATTERN:
            layout.add(std::make_unique<juce::AudioParameterInt>(id, d.name, 0, NPATTERN - 1, 0,
                juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) {
                    return juce::String::charToString((juce::juce_wchar)('A' + v / 16)) + juce::String(v % 16 + 1).paddedLeft('0', 2);
                })));
            break;
        case K_PCT:
        case K_SWING:
        case K_BPM:
        case K_DB:
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, juce::NormalisableRange<float>(0.0f, 1.0f),
                d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction([p](float v, int) { return textOf(p, v); })));
            break;
        }
    }
    return layout;
}

DrumfruitProcessor::DrumfruitProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DRUMFRUIT", createLayout())
{
    for (int p = 0; p < NPARAM; ++p)
        params[p] = apvts.getParameter(PARAMS[p].id);
    engine.prepare(48000.0f);
    loadFactoryPatterns(engine.patterns);
}

bool DrumfruitProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void DrumfruitProcessor::prepareToPlay(double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType l(patLock);
    engine.prepare((float)sampleRate);          /* (the patterns stay) */
    internalPpq = 0.0;
}

Pattern DrumfruitProcessor::patternCopy(int i) const
{
    const juce::SpinLock::ScopedLockType l(patLock);
    return engine.patterns[juce::jlimit(0, NPATTERN - 1, i)];
}

void DrumfruitProcessor::setPattern(int i, const Pattern &p)
{
    const juce::SpinLock::ScopedLockType l(patLock);
    engine.patterns[juce::jlimit(0, NPATTERN - 1, i)] = p;
}

void DrumfruitProcessor::pad(int inst, float vel, bool accent, bool color)
{
    int a, n, b, m;
    padFifo.prepareToWrite(1, a, n, b, m);
    if (n > 0) {
        pads[(size_t)a] = {inst, vel, accent, color};
        padFifo.finishedWrite(1);
    }
}

void DrumfruitProcessor::handleMidi(const juce::MidiMessage &m)
{
    if (m.isController()) {
        /* CC 74: the filter's cutoff, around its knob (64: where the knob is); CC 121: back to the knob */
        if (m.getControllerNumber() == 74)
            engine.setCc74(m.getControllerValue());
        else if (m.getControllerNumber() == 121)
            engine.setCc74(64);
        return;
    }
    if (!m.isNoteOn())
        return;
    int note = m.getNoteNumber();
    for (int i = 0; i < NINST; ++i) {
        bool plain = note == INST_NOTE[i], col = note == INST_COLOR_NOTE[i];
        if (plain || col) {
            Hit h;
            int v = m.getVelocity();
            h.vel = (float)v / 127.0f;
            h.accent = v >= 100;           /* the accent velocity threshold */
            h.color = col;
            engine.play(i, h);
        }
    }
}

void DrumfruitProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int p = 0; p < NPARAM; ++p)
        engine.setParam(p, params[p]->getValue());

    /* the clock: the host's while it plays; else the panel's own (the host's tempo if it has one) */
    Transport t;
    double bpm = bpmOf(params[P_TEMPO]->getValue());
    bool hostPlay = false;
    double hostPpq = 0.0;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                if (wrapperType != wrapperType_Standalone)
                    bpm = *b;
            hostPlay = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition())
                hostPpq = *q;
        }
    if (wrapperType == wrapperType_Standalone)
        hostPlay = false;
    if (hostPlay) {
        t.playing = true;
        t.ppq = hostPpq;
        internalPlay.store(false);
    } else if (internalPlay.load()) {
        if (!engineWasInternal)
            internalPpq = 0.0;
        t.playing = true;
        t.ppq = internalPpq;
    }
    engineWasInternal = !hostPlay && internalPlay.load();
    t.bpm = bpm;
    hostPlaying.store(hostPlay);

    {
        int a, cnt, b, m2;
        padFifo.prepareToRead(padFifo.getNumReady(), a, cnt, b, m2);
        auto playPad = [&](const PadHit &h) {
            Hit hit;
            hit.vel = h.vel;
            hit.accent = h.accent;
            hit.color = h.color;
            engine.play(h.inst, hit);
        };
        for (int i = 0; i < cnt; ++i)
            playPad(pads[(size_t)(a + i)]);
        for (int i = 0; i < m2; ++i)
            playPad(pads[(size_t)(b + i)]);
        padFifo.finishedRead(cnt + m2);
    }

    float *L = buffer.getWritePointer(0);
    float *R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    const double spb = t.bpm / 60.0 / getSampleRate();
    const juce::SpinLock::ScopedTryLockType lock(patLock);
    if (!lock.isLocked()) {
        /* the panel is writing a pattern this instant: this block plays nothing new from the sequencer */
        Transport idle;
        engine.process(L, R, n, idle);
    } else {
        int at = 0;
        for (const auto meta : midi) {
            int pos = juce::jlimit(0, n, meta.samplePosition);
            if (pos > at) {
                Transport seg = t;
                seg.ppq = t.ppq + at * spb;
                engine.process(L + at, R ? R + at : nullptr, pos - at, seg);
                at = pos;
            }
            handleMidi(meta.getMessage());
        }
        if (at < n) {
            Transport seg = t;
            seg.ppq = t.ppq + at * spb;
            engine.process(L + at, R ? R + at : nullptr, n - at, seg);
        }
    }
    if (t.playing && !hostPlay)
        internalPpq += n * spb;
    for (int c = 2; c < buffer.getNumChannels(); ++c)
        buffer.clear(c, 0, n);
    stepNow.store(engine.stepNow.load());
    for (int i = 0; i < NINST; ++i)
        meter[i].store(engine.meter[i].load());
}

void DrumfruitProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    juce::MemoryOutputStream pats;
    pats.writeInt(1);
    {
        const juce::SpinLock::ScopedLockType l(patLock);
        for (int i = 0; i < NPATTERN; ++i)
            writePattern(pats, engine.patterns[i]);
    }
    xml->setAttribute("patterns", pats.getMemoryBlock().toBase64Encoding());
    copyXmlToBinary(*xml, destData);
}

void DrumfruitProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    juce::MemoryBlock mb;
    if (mb.fromBase64Encoding(xml->getStringAttribute("patterns"))) {
        juce::MemoryInputStream in(mb, false);
        if (in.readInt() == 1) {
            std::vector<Pattern> ps((size_t)NPATTERN);
            bool ok = true;
            for (auto &p : ps)
                ok = ok && readPattern(in, p);
            if (ok) {
                const juce::SpinLock::ScopedLockType l(patLock);
                for (int i = 0; i < NPATTERN; ++i)
                    engine.patterns[i] = ps[(size_t)i];
            }
        }
    }
    xml->removeAttribute("patterns");
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DrumfruitProcessor(); }
