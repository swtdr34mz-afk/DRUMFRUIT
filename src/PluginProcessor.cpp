/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "SwtdGesture.h"
#include "PluginProcessor.h"
#include "SwtdLink.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "SwtdFolder.h"

using namespace df;

namespace
{
juce::String textOf(int p, float v)
{
    char b[32];
    paramText(p, v, b, (int)sizeof b);
    return b;
}

/* a pattern into a stream and back (the project's state); version 3 (2: without the steps' parameter locks, 1: without
 * the tracks' randomness either) */
void writePattern(juce::OutputStream &o, const Pattern &p)
{
    o.writeByte((char)p.length);
    o.writeBool(p.poly);
    o.writeString(p.name);
    for (int t = 0; t < NINST; ++t) {
        o.writeByte((char)p.trackLen[t]);
        o.writeByte((char)p.trackSwing[t]);
        o.writeByte((char)p.trackRandom[t]);
        for (int s = 0; s < MAXSTEP; ++s) {
            o.writeByte((char)p.s[t][s].f);
            o.writeByte((char)p.s[t][s].rep);
            o.writeByte((char)p.s[t][s].shift);
        }
    }
    /* (version 3) the locks: how many steps have any, then each: track, step, which (a bit each), their values */
    int n = 0;
    for (int t = 0; t < NINST; ++t)
        for (int s = 0; s < MAXSTEP; ++s)
            n += p.s[t][s].locked() ? 1 : 0;
    o.writeShort((short)n);
    for (int t = 0; t < NINST; ++t)
        for (int s = 0; s < MAXSTEP; ++s) {
            const Step &st = p.s[t][s];
            if (!st.locked())
                continue;
            o.writeByte((char)t);
            o.writeByte((char)s);
            int mask = 0;
            for (int k = 0; k < NLOCK; ++k)
                mask |= st.lk[k] ? 1 << k : 0;
            o.writeByte((char)mask);
            for (int k = 0; k < NLOCK; ++k)
                if (st.lk[k])
                    o.writeByte((char)st.lk[k]);
        }
}

bool readPattern(juce::InputStream &in, Pattern &p, int version)
{
    p.clear();
    p.length = (uint8_t)juce::jlimit(1, MAXSTEP, (int)(uint8_t)in.readByte());
    p.poly = in.readBool();
    in.readString().copyToUTF8(p.name, sizeof(p.name));
    for (int t = 0; t < NINST; ++t) {
        p.trackLen[t] = (uint8_t)juce::jlimit(1, MAXSTEP, (int)(uint8_t)in.readByte());
        p.trackSwing[t] = (uint8_t)juce::jlimit(0, 75, (int)(uint8_t)in.readByte());
        p.trackRandom[t] = version >= 2 ? (uint8_t)juce::jlimit(0, 100, (int)(uint8_t)in.readByte()) : (uint8_t)0;
        for (int s = 0; s < MAXSTEP; ++s) {
            p.s[t][s].f = (uint8_t)(in.readByte() & 7);
            p.s[t][s].rep = (uint8_t)juce::jlimit(1, 4, (int)(uint8_t)in.readByte());
            p.s[t][s].shift = (int8_t)juce::jlimit(-50, 50, (int)(int8_t)in.readByte());
        }
    }
    if (version >= 3) {
        int n = juce::jlimit(0, NINST * MAXSTEP, (int)in.readShort());
        for (int i = 0; i < n && !in.isExhausted(); ++i) {
            int t = (uint8_t)in.readByte(), s = (uint8_t)in.readByte(), mask = (uint8_t)in.readByte();
            for (int k = 0; k < 8; ++k)
                if ((mask >> k) & 1) {
                    auto v = (uint8_t)in.readByte();
                    if (t < NINST && s < MAXSTEP && k < NLOCK && LOCK_PARAM[t][k] >= 0)
                        p.s[t][s].lk[k] = v;
                }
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
        case K_SEQMODE:
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, juce::StringArray("DAW Sync", "Free", "Pads only"), stepOf(p, d.def)));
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
    : AudioProcessor(buses()),
      apvts(*this, nullptr, "DRUMFRUIT", createLayout())
{
    for (int p = 0; p < NPARAM; ++p)
        params[p] = apvts.getParameter(PARAMS[p].id);
    engine.prepare(48000.0f);
    loadFactoryPatterns(engine.patterns);
    factory.assign(engine.patterns, engine.patterns + 16);
    for (int i = 0; i < NPATTERN; ++i)
        saved[(size_t)i] = engine.patterns[i];
    loadUserKits();
    kitLoaded = kitOf(0);
    setupRemote();
}

/* ======================================================================================== the kits === */
std::vector<float> DrumfruitProcessor::kitOf(int index) const
{
    std::vector<float> v((size_t)NPARAM);
    if (index >= NKITS && index - NKITS < (int)userKits.size())
        v = userKits[(size_t)(index - NKITS)].v;
    else
        kitValues(index, v.data());
    v.resize((size_t)NPARAM, 0.0f);
    return v;
}

void DrumfruitProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    if (juce::MessageManager::existsAndIsCurrentThread() && index != currentKit.load())
        beforeKit();
    currentKit = index;
    kitLoaded = kitOf(index);
    for (int p = 0; p < NPARAM; ++p)
        if (isKitParam(p)) {
            swtd::gestureBegin(params[p]);
            params[p]->setValueNotifyingHost(kitLoaded[(size_t)p]);
            swtd::gestureEnd(params[p]);
        }
    /* a kit of the user's brings its samples along; the factory kits leave them where they are */
    if (index >= NKITS)
        for (int t = 0; t < NINST; ++t) {
            const auto &path = userKits[(size_t)(index - NKITS)].samples[t];
            if (path.isNotEmpty() && path != samplePath[t])
                loadSample(t, juce::File(path));
        }
}

/* ---------------------------------------------------------------------------- the samples */
bool DrumfruitProcessor::loadSample(int t, const juce::File &f)
{
    if (t < 0 || t >= NINST)
        return false;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(f.existsAsFile() ? fm.createReaderFor(f) : nullptr);
    if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples < 2) {
        if (!f.existsAsFile() && f.getFullPathName().isNotEmpty()) {
            samplePath[t] = f.getFullPathName();   /* (a project's sample that is gone: its path kept, the circuit plays) */
            sampleMissing[t] = f.getFileName();
            engine.samples[t].store(nullptr, std::memory_order_release);
        }
        return false;
    }
    /* mono, at most 30 seconds, its peak at -2 dB so every sample sits like the circuits */
    const int n = (int)std::min<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 30.0));
    juce::AudioBuffer<float> b((int)r->numChannels, n);
    r->read(&b, 0, n, 0, true, true);
    auto sd = std::make_shared<SampleData>();
    sd->rate = (float)r->sampleRate;
    sd->d.resize((size_t)n);
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        float x = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c)
            x += b.getSample(c, i);
        x /= (float)b.getNumChannels();
        sd->d[(size_t)i] = x;
        peak = std::max(peak, std::fabs(x));
    }
    if (peak > 1e-5f)
        for (auto &x : sd->d)
            x *= 0.8f / peak;
    sampleStore.push_back(sd);
    engine.samples[t].store(sd.get(), std::memory_order_release);
    samplePath[t] = f.getFullPathName();
    sampleMissing[t] = {};
    return true;
}

void DrumfruitProcessor::clearSample(int t)
{
    if (t < 0 || t >= NINST)
        return;
    engine.samples[t].store(nullptr, std::memory_order_release);
    samplePath[t] = {};
    sampleMissing[t] = {};
}

juce::String DrumfruitProcessor::sampleName(int t) const
{
    if (t < 0 || t >= NINST || samplePath[t].isEmpty())
        return {};
    if (sampleMissing[t].isNotEmpty())
        return "(missing) " + sampleMissing[t];
    return juce::File(samplePath[t]).getFileNameWithoutExtension();
}

const juce::String DrumfruitProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NKITS)
        return KITS[index].name;
    if (index >= NKITS && index - NKITS < (int)userKits.size())
        return userKits[(size_t)(index - NKITS)].name;
    return {};
}

bool DrumfruitProcessor::kitEdited() const
{
    if ((int)kitLoaded.size() != NPARAM)
        return false;
    for (int p = 0; p < NPARAM; ++p)
        if (isKitParam(p) && std::fabs(params[p]->getValue() - kitLoaded[(size_t)p]) > 0.002f)
            return true;
    return false;
}

juce::File DrumfruitProcessor::kitFolder()
{
    return swtd::folder::of("DRUMFRUIT INSECT").getChildFile("Kits");
}

void DrumfruitProcessor::loadUserKits()
{
    userKits.clear();
    auto files = kitFolder().findChildFiles(juce::File::findFiles, false, "*.dfkit");
    files.sort();
    for (auto &f : files) {
        std::unique_ptr<juce::XmlElement> x(juce::XmlDocument::parse(f));
        if (!x || !x->hasTagName("DRUMFRUIT_KIT"))
            continue;
        UserKit k;
        k.name = x->getStringAttribute("name", f.getFileNameWithoutExtension());
        k.v.resize((size_t)NPARAM);
        for (int p = 0; p < NPARAM; ++p)
            k.v[(size_t)p] = (float)juce::jlimit(0.0, 1.0, x->getDoubleAttribute(PARAMS[p].id, PARAMS[p].def));
        for (int t = 0; t < NINST; ++t)
            k.samples[t] = x->getStringAttribute(juce::String("sample_") + INST_SHORT[t]);
        userKits.push_back(std::move(k));
    }
}

int DrumfruitProcessor::saveKit(const juce::String &name)
{
    auto n = name.trim().isEmpty() ? juce::String("MY KIT") : name.trim().toUpperCase().substring(0, 24);
    juce::XmlElement x("DRUMFRUIT_KIT");
    x.setAttribute("name", n);
    for (int p = 0; p < NPARAM; ++p)
        if (isKitParam(p))
            x.setAttribute(PARAMS[p].id, (double)params[p]->getValue());
    for (int t = 0; t < NINST; ++t)
        if (samplePath[t].isNotEmpty())
            x.setAttribute(juce::String("sample_") + INST_SHORT[t], samplePath[t]);
    auto dir = kitFolder();
    if (!dir.createDirectory())
        return -1;
    if (!x.writeTo(dir.getChildFile(juce::File::createLegalFileName(n) + ".dfkit")))
        return -1;
    loadUserKits();
    for (int i = 0; i < (int)userKits.size(); ++i)
        if (userKits[(size_t)i].name == n) {
            currentKit = NKITS + i;
            kitLoaded = userKits[(size_t)i].v;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return NKITS + i;
        }
    return -1;
}

/* the phone remote: what a phone on the Wi-Fi gets (no pads to play: the Wi-Fi is not tight enough for that) */
void DrumfruitProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    remote.addValue("play", "Play", "PERFORM", K::toggle, [this] { return internalPlay.load() || hostPlaying.load() ? 1.0f : 0.0f; },
                    [this](float v) { setInternalPlay(v >= 0.5f); });
    remote.addParam("pattern", "Pattern", "PERFORM", K::choice);
    static const char *const REP[4] = {"Repeat 1/4", "Repeat 1/8", "Repeat 1/16", "Repeat 1/32"};
    for (int z = 0; z < 4; ++z)
        remote.addValue("rep" + juce::String(z), REP[z], "PERFORM", K::hold, [this, z] { return stripZone.load() == z ? 1.0f : 0.0f; },
                        [this, z](float v) {
                            if (v >= 0.5f)
                                stripZone = z;
                            else if (stripZone.load() == z)
                                stripZone = -1;
                        });
    remote.addValue("looper", "Looper", "PERFORM", K::toggle, [this] { return rollerMode.load() ? 0.0f : 1.0f; },
                    [this](float v) { rollerMode = v < 0.5f; }, [this] { return juce::String(rollerMode.load() ? "Roller" : "Looper"); });
    remote.addParam("swing", "Swing", "PERFORM");
    remote.addParam("random", "Random", "PERFORM");
    for (int i = 0; i < NINST; ++i)
        remote.addValue("mute" + juce::String(i), INST_SHORT[i], "MUTES", K::toggle,
                        [this, i] { return muteOn.load() && (muteMask.load() >> i & 1u) ? 1.0f : 0.0f; },
                        [this, i](float v) {
                            uint32_t m = muteOn.load() ? muteMask.load() : 0u;
                            m = v >= 0.5f ? (m | 1u << i) : (m & ~(1u << i));
                            muteMask = m;
                            muteOn = m != 0;
                        },
                        [this, i] { return juce::String(muteOn.load() && (muteMask.load() >> i & 1u) ? "MUTED" : INST_SHORT[i]); });
    for (auto [id, label] : {std::pair{"kick_level", "Kick"}, {"sn1_level", "Snare 1"}, {"sn2_level", "Snare 2"}, {"tom_level", "Toms"},
                             {"cym_level", "Cymbal"}, {"cow_level", "Cowbell"}, {"ch_level", "Cl Hat"}, {"oh_level", "Op Hat"}, {"fm_level", "FM"}})
        remote.addParam(id, label, "LEVELS");
    for (auto [id, label] : {std::pair{"filt_cut", "Cutoff"}, {"filt_res", "Reso"}, {"rev_return", "Reverb"}, {"rev_decay", "Rev Decay"},
                             {"dist", "Distortion"}, {"accent", "Accent"}, {"master", "Master"}})
        remote.addParam(id, label, "MIX");
    remote.addParam("filt_type", "Filter", "MIX", K::choice);
    remote.addParam("dist_on", "Dist On", "MIX", K::toggle);
    remote.setStatusGetter([this] {
        juce::String s = params[P_PATTERN]->getCurrentValueAsText() + " - " + params[P_TEMPO]->getCurrentValueAsText();
        return s + (internalPlay.load() || hostPlaying.load() ? " - PLAYING" : "");
    });
    remote.start();
}

void DrumfruitProcessor::songAppend(int pattern)
{
    beforeSong("SONG");
    const juce::SpinLock::ScopedLockType l(patLock);
    if ((int)song.size() < 16)
        song.push_back(juce::jlimit(0, NPATTERN - 1, pattern));
}

void DrumfruitProcessor::songClear()
{
    beforeSong("SONG");
    const juce::SpinLock::ScopedLockType l(patLock);
    song.clear();
}

std::vector<int> DrumfruitProcessor::songCopy() const
{
    const juce::SpinLock::ScopedLockType l(patLock);
    return song;
}

void DrumfruitProcessor::savePattern(int i)
{
    const juce::SpinLock::ScopedLockType l(patLock);
    i = juce::jlimit(0, NPATTERN - 1, i);
    saved[(size_t)i] = engine.patterns[i];
}

void DrumfruitProcessor::saveBank(int bank)
{
    const juce::SpinLock::ScopedLockType l(patLock);
    for (int i = bank * 16; i < bank * 16 + 16 && i < NPATTERN; ++i)
        saved[(size_t)i] = engine.patterns[i];
}

void DrumfruitProcessor::revertPattern(int i)
{
    beforePattern(juce::jlimit(0, NPATTERN - 1, i), "REVERT");
    const juce::SpinLock::ScopedLockType l(patLock);
    i = juce::jlimit(0, NPATTERN - 1, i);
    engine.patterns[i] = saved[(size_t)i];
}

uint32_t DrumfruitProcessor::silenced() const
{
    uint32_t m = 0;
    if (muteOn.load())
        m |= muteMask.load();
    if (soloOn.load() && soloMask.load())
        m |= ~soloMask.load() & ((1u << NINST) - 1u);
    return m;
}

/* the main output and, switched off until the host turns them on, a stereo output for each drum */
juce::AudioProcessor::BusesProperties DrumfruitProcessor::buses()
{
    auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
    for (int i = 0; i < NINST; ++i)
        b = b.withOutput(INST_NAME[i], juce::AudioChannelSet::stereo(), false);
    return b;
}

bool DrumfruitProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        auto s = layouts.getChannelSet(false, b);
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void DrumfruitProcessor::prepareToPlay(double sampleRate, int maxBlock)
{
    outScratch.assign((size_t)(df::NINST * juce::jmax(1, maxBlock)), 0.0f);
    const juce::SpinLock::ScopedLockType l(patLock);
    engine.prepare((float)sampleRate);          /* (the patterns stay) */
    internalPpq = 0.0;
}

Pattern DrumfruitProcessor::patternCopy(int i) const
{
    const juce::SpinLock::ScopedLockType l(patLock);
    return engine.patterns[juce::jlimit(0, NPATTERN - 1, i)];
}

void DrumfruitProcessor::beforePattern(int i, const char *what)
{
    history.before("pattern " + juce::String(i), what, [this, i]() -> swtd::History::Restore {
        return [this, i, p = std::make_shared<Pattern>(patternCopy(i))] {
            const juce::SpinLock::ScopedLockType l(patLock);
            engine.patterns[juce::jlimit(0, NPATTERN - 1, i)] = *p;
        };
    });
}

void DrumfruitProcessor::beforeRecording()
{
    history.close();
    history.before("recording", "RECORDING", [this]() -> swtd::History::Restore {
        auto all = std::make_shared<std::vector<Pattern>>();
        for (int i = 0; i < NPATTERN; ++i) all->push_back(patternCopy(i));
        return [this, all] {
            const juce::SpinLock::ScopedLockType l(patLock);
            for (int i = 0; i < NPATTERN; ++i) engine.patterns[i] = (*all)[(size_t)i];
        };
    });
    history.close();
}

void DrumfruitProcessor::beforeSong(const char *what)
{
    history.before("song", what, [this]() -> swtd::History::Restore {
        return [this, s = songCopy()] { const juce::SpinLock::ScopedLockType l(patLock); song = s; };
    });
}

void DrumfruitProcessor::beforeKit()
{
    history.before("kit", "KIT", [this]() -> swtd::History::Restore {
        std::vector<float> v;
        for (int p = 0; p < NPARAM; ++p) v.push_back(params[p]->getValue());
        juce::StringArray smp;
        for (auto &s : samplePath) smp.add(s);
        return [this, v, smp, k = currentKit.load(), base = kitLoaded] {
            currentKit = k;
            kitLoaded = base;
            for (int p = 0; p < NPARAM; ++p)
                if (isKitParam(p) && params[p]->getValue() != v[(size_t)p]) {
                    swtd::gestureBegin(params[p]);
                    params[p]->setValueNotifyingHost(v[(size_t)p]);
                    swtd::gestureEnd(params[p]);
                }
            for (int t = 0; t < NINST; ++t)
                if (samplePath[t] != smp[t]) { if (smp[t].isEmpty()) clearSample(t); else loadSample(t, juce::File(smp[t])); }
        };
    });
}

void DrumfruitProcessor::setPattern(int i, const Pattern &p)
{
    i = juce::jlimit(0, NPATTERN - 1, i);
    { const Pattern now = patternCopy(i); if (std::memcmp(&now, &p, sizeof(Pattern)) == 0) return; }
    beforePattern(i, "STEPS");
    const juce::SpinLock::ScopedLockType l(patLock);
    engine.patterns[juce::jlimit(0, NPATTERN - 1, i)] = p;
}

void DrumfruitProcessor::setSeqMode(int m)
{
    auto *p = params[P_SEQ_MODE];
    swtd::gestureBegin(p);
    p->setValueNotifyingHost((float)juce::jlimit(0, NSEQMODE - 1, m) / (float)(NSEQMODE - 1));
    swtd::gestureEnd(p);
}

bool DrumfruitProcessor::dragTake(swtd::drag::Take &t)
{
    /* the tempo: the host's (as last seen) - or the knob's in the standalone app */
    double bpm = lastBpm.load();
    if (bpm < 20.0 || bpm > 400.0)
        bpm = bpmOf(params[P_TEMPO]->getValue());
    const int pat = stepOf(P_PATTERN, params[P_PATTERN]->getValue());
    const Pattern pc = patternCopy(pat);
    auto e = std::make_unique<Engine>();
    t.sampleRate = getSampleRate() > 8000.0 ? getSampleRate() : 48000.0;
    e->prepare((float)t.sampleRate);
    for (int p = 0; p < NPARAM; ++p)
        e->setParam(p, params[p]->getValue());
    e->setParam(P_METRO_ON, 0.0f);
    for (int i = 0; i < NINST; ++i)   /* (the drums on SAMPLE in the dragged file too) */
        e->samples[i].store(engine.samples[i].load());
    e->patterns[pat] = pc;
    e->live.mute = silenced();
    t.bpm = bpm;
    t.beats = std::max(1, (int)pc.length) * (double)DIV_BEATS[stepOf(P_DIV, params[P_DIV]->getValue())];
    t.name = juce::String(pc.name).trim();
    if (t.name.isEmpty())
        t.name = "Pattern " + juce::String::charToString((juce::juce_wchar)('A' + pat / 16)) + juce::String(pat % 16 + 1);
    t.channel = 10;
    std::vector<Engine::Logged> hits;
    e->log = &hits;
    Transport tr;
    tr.playing = true;
    tr.bpm = bpm;
    const double spb = bpm / 60.0 / t.sampleRate;
    swtd::drag::renderLoop(t, [&](float *L, float *R, int n) {
        e->process(L, R, n, tr);
        tr.ppq += n * spb;
    });
    /* the notes of the pass kept (the second) */
    const long long len = t.audio.getNumSamples();
    for (const auto &h : hits) {
        if (h.at < len || h.at >= 2 * len)
            continue;
        swtd::drag::Note n;
        n.beat = (double)(h.at - len) * spb;
        n.note = noteOf(h.inst, h.h.color);
        n.vel = h.h.accent ? 127 : juce::jlimit(1, 126, (int)std::lround(h.h.vel * 100.0f));
        n.len = 0.0625;
        t.notes.push_back(n);
    }
    return true;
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

static bool same(const df::Pattern &a, const df::Pattern &b)
{
    static_assert(alignof(df::Pattern) == 1, "bytes only, no gaps");
    return std::memcmp(a.s, b.s, sizeof(a.s)) == 0 && a.length == b.length && a.poly == b.poly && std::memcmp(a.trackLen, b.trackLen, sizeof(a.trackLen)) == 0 &&
           std::memcmp(a.trackSwing, b.trackSwing, sizeof(a.trackSwing)) == 0 && std::memcmp(a.trackRandom, b.trackRandom, sizeof(a.trackRandom)) == 0 &&
           std::strncmp(a.name, b.name, sizeof(a.name)) == 0;
}

/* a factory pattern nobody has touched counts as free: the bank is full, else no clip in the host could get one of its own */
bool DrumfruitProcessor::freeForHost(int i, const df::Pattern &now, const std::vector<int> &sg) const
{
    return i != stepOf(P_PATTERN, params[P_PATTERN]->getValue()) && !(hostUses.load() >> i & 1u) &&
           std::find(sg.begin(), sg.end(), i) == sg.end() && same(now, factory[(size_t)i]);
}

/* SWTD Link, for a host that leads: every pattern in use (the first 16) and the song */
void DrumfruitProcessor::writeLink(juce::XmlElement &xml) const
{
    using namespace swtd::link;
    std::vector<swtd::link::Pattern> ps;
    std::vector<Part> parts;
    const auto sg = songCopy();
    const bool songOn = uiMode.load() == M_SONG && !sg.empty();
    const int cur = stepOf(P_PATTERN, params[P_PATTERN]->getValue());
    auto fit = [this](int i) {
        if (i >= 16) return 0;
        const df::Pattern p = patternCopy(i);
        for (int t = 0; t < NINST; ++t) if (p.trackRandom[t] > 0) return 0;
        return leadLength(p);
    };
    /* (another step length or random hits: no grid of steps can show it, this machine plays itself) */
    bool fits = DIV_BEATS[stepOf(P_DIV, params[P_DIV]->getValue())] == 0.25f && params[P_RANDOM]->getValue() <= 0.0f;
    if (songOn)
        for (int i : sg) {
            const int len = i < 16 ? (int)patternCopy(i).length : 0;
            fits = fits && fit(i) > 0 && len % 16 == 0;
            Part q;
            q.name = "A" + juce::String(i + 1); q.pattern = i; q.bars = juce::jmax(1, len / 16);
            parts.push_back(q);
        }
    else
        fits = fits && fit(cur) > 0;
    if (!fits) { whole(xml, false); return; }
    auto add = [&](int i) {
        const df::Pattern p = patternCopy(i);
        swtd::link::Pattern q;
        q.n = i; q.length = leadLength(p);
        q.name = juce::String(p.name).trim();
        if (q.name.isEmpty()) q.name = "A" + juce::String(i + 1);
        bool any = false;
        for (int t = 0; t < NINST; ++t) {
            Row w;
            w.note = noteOf(t, false);
            const int len = juce::jmax(1, p.lengthOf(t));
            for (int s = 0; s < q.length; ++s) {
                const auto f = p.s[t][s % len].f;
                w.steps.push_back((f & S_ON) == 0 ? 0 : (f & S_ACC) ? 127 : 100);
                w.chance.push_back(100);
                any = any || (f & S_ON) != 0;
            }
            q.rows.push_back(w);
        }
        if (any || i == cur) ps.push_back(q);
    };
    if (cur < 16) add(cur);          /* first: without a song it is the one a host lays out */
    std::vector<int> none;
    for (int i = 0; i < 16; ++i) {
        if (i != cur && freeForHost(i, patternCopy(i), sg)) continue;
        if (fit(i) == 0) none.push_back(i);                    /* (no grid can show it: a host must not write over it) */
        else if (i != cur) add(i);
    }
    whole(xml, true, ps, parts);
    swtd::link::taken(xml, none);
    if (auto *x = xml.getChildByName(tag.toString())) x->setAttribute("dawValue", LEAD_HOST);
}

/* SWTD Link: a voice of one of the patterns as the host has it now, or a pattern copied with everything in it (audio
   thread, under the lock) */
bool DrumfruitProcessor::hostMessage(const juce::MidiMessage &m)
{
    int pn = 0, note = 0, len = 0;
    juce::uint8 vel[MAXSTEP], prob[MAXSTEP];
    const int kind = swtd::link::readHost(m, pn, note, len, vel, prob, MAXSTEP);
    if (kind == 0) return false;
    if (kind == 3) { engine.patterns[note] = engine.patterns[pn]; hostUses.fetch_or(1u << pn | 1u << note); return true; }
    int t = -1;
    for (int i = 0; i < NINST; ++i) if (noteOf(i, false) == note) t = i;
    if (t < 0) return true;
    df::Pattern &p = engine.patterns[pn];
    if (freeForHost(pn, p, song)) p.clear();                   /* (the host took it for an empty one) */
    hostUses.fetch_or(1u << pn);
    int own = juce::jmax(1, p.lengthOf(t));
    bool round = len == leadLength(p);
    for (int i = own; i < len && round; ++i) round = vel[i] == vel[i % own];
    if (!round) {                /* a step that does not go round: the whole pattern written out at the host's length */
        for (int k = 0; k < NINST; ++k) {
            const int l = juce::jmax(1, p.lengthOf(k));
            for (int i = l; i < len; ++i) p.s[k][i] = p.s[k][i % l];
        }
        for (int k = 0; k < NINST; ++k) p.trackLen[k] = (uint8_t)len;
        p.length = (uint8_t)len;
        own = len;
    }
    for (int i = 0; i < own && i < len; ++i) {
        auto &f = p.s[t][i].f;
        if (vel[i] == 0) f &= (uint8_t)~S_ON;
        else f = (uint8_t)((f & ~S_ACC) | S_ON | (vel[i] >= 114 ? S_ACC : 0));
    }
    return true;
}

void DrumfruitProcessor::handleMidi(const juce::MidiMessage &m, double beats)
{
    if (m.isSysEx()) { hostMessage(m); return; }
    if (engine.led && m.isNoteOn()) {
        for (int i = 0; i < NINST; ++i)
            if (noteOf(i, false) == m.getNoteNumber() && engine.hostHit(i, m.getChannel() - 1, beats)) {
                hostUses.fetch_or(1u << (m.getChannel() - 1));
                return;
            }
    }
    if (m.isController()) {
        /* CC 74: the filter's cutoff, around its knob (64: where the knob is); CC 121: back to the knob */
        if (m.getControllerNumber() == 74)
            engine.setCc74(m.getControllerValue());
        else if (m.getControllerNumber() == 121)
            engine.setCc74(64);
        return;
    }
    bool col = false;
    const int i = instOfNote(m.getNoteNumber(), gmMap.load(), col);
    if (m.isNoteOff()) {
        if (i >= 0)
            heldNotes &= ~(1u << i);
        return;
    }
    if (!m.isNoteOn())
        return;
    {
        if (i >= 0) {
            Hit h;
            int v = m.getVelocity();
            h.vel = (float)v / 127.0f;
            h.accent = v >= 100;           /* the accent velocity threshold */
            h.color = col;
            engine.play(i, h);
            heldNotes |= 1u << i;
            midiSeen = juce::Time::getMillisecondCounter() + 120;
            if (recording.load())
                engine.record(i, h, blockPpq, !unquantized.load());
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
    bool hostPlay = false, daw = false;
    double hostPpq = 0.0;
    bool hostTells = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                if (wrapperType != wrapperType_Standalone && seqMode() == SM_DAW)
                    bpm = *b;                   /* (FREE and PADS: the panel's own tempo, as shown) */
            hostPlay = pos->getIsPlaying();
            daw = hostPlay && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition())
                hostPpq = *q, hostTells = true;
        }
    /* SYNC: the DAW's transport; FREE: only its own clock (PLAY); PADS: no sequencer at all */
    const int mode = seqMode();
    if (wrapperType == wrapperType_Standalone || mode != SM_DAW)
        hostPlay = false;
    const int who = lead.load();
    engine.led = who == LEAD_HOST && daw;            /* (linked and the DAW stands: PLAY plays the own pattern, to try things) */
    if (engine.led)
        hostPlay = true;
    else if (who == LEAD_NOTES)
        hostPlay = false;
    if ((mode == SM_PADS && !engine.led) || who == LEAD_NOTES)
        internalPlay.store(false);
    const double len = juce::jmax(0.0, bpm) / 60.0 / getSampleRate() * n;   /* this block, in beats */
    if (hostPlay) {
        t.playing = true;
        clock.block(hostTells, hostPpq, len, n / (0.05 * getSampleRate()));
        if (clock.jumped)
            engine.rebase(clock.lap);
        t.ppq = clock.from;
        t.end = clock.to;
        internalPlay.store(false);
    } else if (internalPlay.load()) {
        if (!engineWasInternal)
            internalPpq = 0.0;
        t.playing = true;
        t.ppq = internalPpq;
        t.end = internalPpq + len;
    }
    if (!hostPlay)
        clock.stop();
    engineWasInternal = !hostPlay && internalPlay.load();
    t.bpm = bpm;
    lastBpm.store(bpm);
    hostPlaying.store(hostPlay);

    /* the panel's live controls */
    {
        Live &lv = engine.live;
        lv.mute = silenced();
        int zone = stripZone.load();
        static const float STRIP_BEATS[4] = {1.0f, 0.5f, 0.25f, 0.125f};
        bool strip = zone >= 0 && zone < 4 && stripRolls.load();
        lv.roll = strip && rollerMode.load() ? ((1u << juce::jlimit(0, NINST - 1, selInst.load())) | heldNotes) : 0u;
        lv.loop = strip && !rollerMode.load();
        if (strip)
            lv.rollBeats = lv.loopBeats = STRIP_BEATS[zone];
        lv.atEnd = atEnd.load();
        lv.rec = recording.load();
        const juce::SpinLock::ScopedTryLockType l(patLock);
        if (l.isLocked()) {
            lv.songOn = uiMode.load() == M_SONG && !song.empty();
            lv.songLen = (int)song.size();
            for (size_t i = 0; i < song.size() && i < 16; ++i)
                lv.song[i] = song[i];
        }
    }
    auto mainOut = getBusBuffer(buffer, false, 0);
    float *L = mainOut.getWritePointer(0);
    float *R = mainOut.getNumChannels() > 1 ? mainOut.getWritePointer(1) : nullptr;
    /* the drums with their own output switched on in the host: written into our own memory first and copied out at
       the end (some hosts - Bitwig on Linux - hand over outputs that share memory with others, or with the mix).
       Every drum stays in the main mix and its own output gets a copy (Bitwig and others count every output as on,
       routed or not); OUTS: SPLIT takes a drum on its own output out of the main mix */
    if ((int)outScratch.size() < NINST * n)
        outScratch.assign((size_t)(NINST * n), 0.0f);
    for (int i = 0; i < NINST; ++i) {
        engine.sep[i] = nullptr;
        if (i + 1 < getBusCount(false) && getBus(false, i + 1)->isEnabled()
            && getBusBuffer(buffer, false, i + 1).getNumChannels() > 0) {
            engine.sep[i] = outScratch.data() + (size_t)(i * n);
            std::fill(engine.sep[i], engine.sep[i] + n, 0.0f);
        }
    }
    engine.sepAt = 0;
    engine.sepOnly = splitOuts.load();
    double spb = n > 0 && t.playing ? (t.end - t.ppq) / n : 0.0;
    auto beatAt = [&](int i) { return i >= n ? t.end : t.ppq + i * spb; };      /* (every seam has one value) */
    const juce::SpinLock::ScopedTryLockType lock(patLock);
    if (!lock.isLocked()) {
        /* the panel is writing a pattern this instant: its steps come with the next block (none is
           lost, and a song stays where it is) */
        waiting.keep(midi, n, t.ppq);
        Transport idle = t;
        idle.end = t.ppq;
        if (std::isnan(late) && t.playing)
            late = t.ppq;
        engine.sepAt = 0;
        engine.process(L, R, n, idle);
    } else {
        if (t.playing && !clock.jumped && t.ppq >= late && t.ppq - late < 0.5 && n > 0)   /* (what the last block left) */
            t.ppq = late, spb = (t.end - t.ppq) / n;
        late = std::nan("");
        /* the pads (and their recording) under the lock: the panel may be copying the pattern */
        blockPpq = t.ppq;
        {
            int a, cnt, b, m2;
            padFifo.prepareToRead(padFifo.getNumReady(), a, cnt, b, m2);
            auto playPad = [&](const PadHit &h) {
                Hit hit;
                hit.vel = h.vel;
                hit.accent = h.accent;
                hit.color = h.color;
                engine.play(h.inst, hit);
                /* the pad's note out to the DAW: the drum map's note (its Color note), accented: velocity 127 */
                int note = noteOf(h.inst, hit.color);
                midiOut.addEvent(juce::MidiMessage::noteOn(10, note, (juce::uint8)(hit.accent ? 127 : 96)), 0);
                if (nOffs < (int)offs.size())
                    offs[(size_t)nOffs++] = {note, (int)(getSampleRate() * 0.06)};
                if (recording.load() && !engine.live.roll)
                    engine.record(h.inst, hit, t.ppq, !unquantized.load());
            };
            for (int i = 0; i < cnt; ++i)
                playPad(pads[(size_t)(a + i)]);
            for (int i = 0; i < m2; ++i)
                playPad(pads[(size_t)(b + i)]);
            padFifo.finishedRead(cnt + m2);
        }
        waiting.give(t.bpm / 60.0 / getSampleRate(), [this](const juce::MidiMessage &m, double beats) { handleMidi(m, beats); });
        int at = 0;
        for (const auto meta : midi) {
            int pos = juce::jlimit(0, n, meta.samplePosition);
            if (pos > at) {
                Transport seg = t;
                seg.ppq = beatAt(at);
                seg.end = beatAt(pos);
                engine.sepAt = at;
                engine.process(L + at, R ? R + at : nullptr, pos - at, seg);
                at = pos;
            }
            blockPpq = beatAt(at);
            handleMidi(meta.getMessage(), beatAt(at));
        }
        if (at < n) {
            Transport seg = t;
            seg.ppq = beatAt(at);
            seg.end = beatAt(n);
            engine.sepAt = at;
            engine.process(L + at, R ? R + at : nullptr, n - at, seg);
        }
    }
    if (t.playing && !hostPlay)
        internalPpq = t.end;
    /* a drum's own output: its sound on both sides - never into a channel that is the main mix's memory */
    for (int i = 0; i < NINST; ++i)
        if (engine.sep[i] != nullptr) {
            auto o = getBusBuffer(buffer, false, i + 1);
            for (int c = 0; c < o.getNumChannels(); ++c) {
                float *d = o.getWritePointer(c);
                if (d != L && d != R)
                    std::memcpy(d, engine.sep[i], sizeof(float) * (size_t)n);
            }
        }
    /* the notes out: the pads' (their note offs when due); what came in is not sent back */
    for (int i = 0; i < nOffs;) {
        if (offs[(size_t)i].left < n) {
            midiOut.addEvent(juce::MidiMessage::noteOff(10, offs[(size_t)i].note), juce::jmax(0, offs[(size_t)i].left));
            offs[(size_t)i] = offs[(size_t)--nOffs];
        } else
            offs[(size_t)i++].left -= n;
    }
    midi.swapWith(midiOut);
    midiOut.clear();
    stepNow.store(engine.stepNow.load());
    stepCount.store(engine.stepCount.load());
    patternNow.store(engine.activePattern());
    for (int i = 0; i < NINST; ++i)
        meter[i].store(engine.meter[i].load());
}

void DrumfruitProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    juce::MemoryOutputStream pats;
    pats.writeInt(3);
    {
        const juce::SpinLock::ScopedLockType l(patLock);
        for (int i = 0; i < NPATTERN; ++i)
            writePattern(pats, engine.patterns[i]);
    }
    xml->setAttribute("patterns", pats.getMemoryBlock().toBase64Encoding());
    juce::StringArray sg;
    for (int i : songCopy())
        sg.add(juce::String(i));
    xml->setAttribute("song", sg.joinIntoString(","));
    xml->setAttribute("kit", currentKit.load());
    xml->setAttribute("midiMap", gmMap.load() ? "GM" : "CLASSIC");
    xml->setAttribute("outs", splitOuts.load() ? "SPLIT" : "MIX");
    for (int t = 0; t < NINST; ++t)
        if (samplePath[t].isNotEmpty())
            xml->setAttribute(juce::String("sample_") + INST_SHORT[t], samplePath[t]);
    xml->setAttribute("kitName", getProgramName(currentKit.load()));
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("daw", lead.load());
    xml->setAttribute("hostUses", (int)hostUses.load());
    xml->setAttribute("seq", seqOpen.load() ? 1 : 0);
    xml->setAttribute("uiScaleSet", uiScaleSet.load());
    if (darkCaseSet.load())
        xml->setAttribute("darkCase", darkCase.load());
    {                                            /* SWTD Link: D4WN reads the voices and their knobs from here */
        static const char *const words[] = {"kick","sn1","sn2","tomh tom","toml tom","cym","cow","ch hat","oh hat","fm"};
        std::vector<swtd::link::Voice> vs;
        for (int i = 0; i < NINST; ++i) {
            swtd::link::Voice v;
            v.name = INST_NAME[i];
            v.note = (gmMap.load() ? GM_NOTE : INST_NOTE)[i];
            v.params = swtd::link::knobs(*this, juce::StringArray::fromTokens(words[i], " ", ""));
            vs.push_back(v);
        }
        swtd::link::write(*xml, vs, "daw");
        swtd::link::seqView(*xml, "seq", "1");
        writeLink(*xml);
    }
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
        int version = in.readInt();
        if (version >= 1 && version <= 3) {
            std::vector<Pattern> ps((size_t)NPATTERN);
            bool ok = true;
            for (auto &p : ps)
                ok = ok && readPattern(in, p, version);
            if (ok) {
                const juce::SpinLock::ScopedLockType l(patLock);
                for (int i = 0; i < NPATTERN; ++i)
                    engine.patterns[i] = saved[(size_t)i] = ps[(size_t)i];
            }
        }
    }
    xml->removeAttribute("patterns");
    {
        juce::StringArray sg;
        sg.addTokens(xml->getStringAttribute("song"), ",", "");
        sg.removeEmptyStrings();
        const juce::SpinLock::ScopedLockType l(patLock);
        song.clear();
        for (auto &s : sg)
            if ((int)song.size() < 16)
                song.push_back(juce::jlimit(0, NPATTERN - 1, s.getIntValue()));
    }
    xml->removeAttribute("song");
    lead = juce::jlimit(0, 2, xml->getIntAttribute("daw", 0));
    xml->removeAttribute("daw");
    hostUses = xml->hasAttribute("hostUses") ? (juce::uint32)xml->getIntAttribute("hostUses") : lead.load() == LEAD_HOST ? 0xffffu : 0u;   /* (a song from before: all are the host's) */
    xml->removeAttribute("hostUses");
    if (juce::MessageManager::existsAndIsCurrentThread())
        history.clear();
    if (xml->hasAttribute("uiScale")) {
        uiScale = (float)xml->getDoubleAttribute("uiScale", 0.75);
        seqOpen = xml->getBoolAttribute("seq", false);
        uiScaleSet = xml->getBoolAttribute("uiScaleSet", false);
    }
    if (xml->hasAttribute("darkCase")) {
        darkCase = xml->getBoolAttribute("darkCase", false);
        darkCaseSet = true;
    }
    xml->removeAttribute("darkCase");
    xml->removeAttribute("uiScale");
    xml->removeAttribute("uiScaleSet");
    /* the kit the project had (by its name: the user's kits may have changed since); its knobs come with the state */
    int kit = xml->getIntAttribute("kit", 0);
    const auto kitName = xml->getStringAttribute("kitName");
    /* projects from before the General MIDI map keep the old notes */
    gmMap = xml->getStringAttribute("midiMap", "CLASSIC") == "GM";
    xml->removeAttribute("midiMap");
    splitOuts = xml->getStringAttribute("outs", "MIX") == "SPLIT";
    for (int t = 0; t < NINST; ++t) {
        juce::String key = juce::String("sample_") + INST_SHORT[t], path = xml->getStringAttribute(key);
        xml->removeAttribute(key);
        if (path.isEmpty())
            clearSample(t);
        else if (path != samplePath[t] || engine.samples[t].load() == nullptr)
            loadSample(t, juce::File(path));
    }
    xml->removeAttribute("outs");
    xml->removeAttribute("kit");
    xml->removeAttribute("kitName");
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    /* every parameter set to its saved value, also a switch whose (unsnapped) value would round to it already -
       replaceState leaves those, and a host that set 0.3 on a switch reads 0.3 back instead of the saved 0 */
    for (int p = 0; p < NPARAM; ++p) {
        auto *v = apvts.getRawParameterValue(PARAMS[p].id);
        if (v != nullptr) {
            float n = params[p]->convertTo0to1(v->load());
            if (n != params[p]->getValue())
                params[p]->setValueNotifyingHost(n);
        }
    }
    for (int i = 0; i < getNumPrograms(); ++i)
        if (kitName.isNotEmpty() && getProgramName(i) == kitName)
            kit = i;
    currentKit = juce::jlimit(0, getNumPrograms() - 1, kit);
    kitLoaded = kitOf(currentKit.load());
}

/* ---------------------------------------------------------------------------------------- the stems --- */
swtd::stems::Job DrumfruitProcessor::stemJob()
{
    double bpm = lastBpm.load();
    if (bpm < 20.0 || bpm > 400.0) bpm = bpmOf(params[P_TEMPO]->getValue());
    swtd::stems::Job j;
    j.product = "DRUMFRUIT INSECT";
    j.bpm = bpm;
    const double div = DIV_BEATS[stepOf(P_DIV, params[P_DIV]->getValue())];
    const auto sg = songCopy();
    j.song = uiMode.load() == M_SONG && !sg.empty();
    if (j.song) {
        j.beats = 0.0;
        for (int p : sg) j.beats += juce::jmax(1, (int)patternCopy(p).length) * div;
    } else {
        const int pat = stepOf(P_PATTERN, params[P_PATTERN]->getValue());
        const Pattern pc = patternCopy(pat);
        j.beats = juce::jmax(1, (int)pc.length) * div;
        j.name = juce::String(pc.name).trim();
        if (j.name.isEmpty()) j.name = "Pattern " + juce::String::charToString((juce::juce_wchar)('A' + pat / 16)) + juce::String(pat % 16 + 1);
    }
    return j;
}

void DrumfruitProcessor::stemSetup(juce::AudioProcessor &copy, bool split)
{
    auto &c = static_cast<DrumfruitProcessor &>(copy);
    c.lead = LEAD_OWN;
    c.params[P_SEQ_MODE]->setValueNotifyingHost((float)SM_DAW / (float)(NSEQMODE - 1));
    c.params[P_METRO_ON]->setValueNotifyingHost(0.0f);
    c.splitOuts = split;
    c.muteOn = muteOn.load();
    c.soloOn = soloOn.load();
    c.muteMask = muteMask.load();
    c.soloMask = soloMask.load();
    c.uiMode = uiMode.load();
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DrumfruitProcessor(); }
