/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* DRUMFRUIT INSECT as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h),
 * its parameters for the host (automation, saved with the project), the 64 patterns saved with the project too.
 * MIDI in: each instrument's note plays it (velocity 100 and up: accented), its Color note plays it with Color.
 * The sequencer runs on the host's transport; with the host stopped (and in the standalone app) on its own clock,
 * started and stopped from the panel. */
#pragma once
#include "HostClock.h"
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "Kits.h"
#include "SwtdRemote.h"
#include "SwtdDrag.h"
#include "SwtdLink.h"
#include "../common/SwtdUndo.h"
#include "../common/SwtdStems.h"

class DrumfruitProcessor : public juce::AudioProcessor, public swtd::stems::Host
{
public:
    /* STEMS: every track as its own WAV, and the mix (common/SwtdStems.h) */
    swtd::stems::Job stemJob() override;
    void stemSetup(juce::AudioProcessor &copy, bool split) override;
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    DrumfruitProcessor();
    ~DrumfruitProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    static BusesProperties buses();
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DRUMFRUIT INSECT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    /* the kits (dsp/Kits.h): the factory ones, then the user's own (SAVE), as the host's programs */
    int getNumPrograms() override { return df::NKITS + (int)userKits.size(); }
    int getCurrentProgram() override { return currentKit.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    struct UserKit {
        juce::String name;
        std::vector<float> v;    /* every parameter's value (the ones not in a kit: unused) */
        juce::String samples[df::NINST];   /* (a kit of the user's brings its samples along) */
    };
    std::vector<UserKit> userKits;
    static juce::File kitFolder();     /* Documents/DRUMFRUIT INSECT/Kits */
    void loadUserKits();
    int saveKit(const juce::String &name);   /* the kit's program number, -1: not written */
    bool kitEdited() const;                  /* a knob turned since the kit was loaded */

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }

    /* the panel's own transport (the host stopped, or the standalone app) and pads */
    void setInternalPlay(bool on) { internalPlay.store(on); }
    bool internalPlaying() const { return internalPlay.load(); }
    void pad(int inst, float vel, bool accent, bool color);
    int seqMode() const { return df::stepOf(df::P_SEQ_MODE, params[df::P_SEQ_MODE]->getValue()); }
    void setSeqMode(int m);

    /* the panel's state (kept while it is closed): its mode, the instrument selected, the TYPE switches, the page */
    enum Mode { M_SONG, M_BANK, M_PTRN, M_STEP, M_ACCNT };
    std::atomic<int> uiMode{M_STEP}, selInst{df::I_KICK}, tomType{0}, cymType{0}, page{0};
    std::atomic<float> uiScale{0.75f};
    std::atomic<bool> seqOpen{false};              /* the SEQ view open (kept with the song) */
    std::atomic<bool> uiScaleSet{false};
    /* DARK: the case in graphite (kept with the project; set: chosen for this project, else the last choice anywhere) */
    std::atomic<bool> darkCase{false}, darkCaseSet{false};
    /* the sequencer's live controls from the panel (the engine's Live, set each block) */
    std::atomic<bool> recording{false}, unquantized{false}, atEnd{true}, rollerMode{true};
    std::atomic<bool> muteOn{false}, soloOn{false};
    std::atomic<bool> gmMap{true};
    /* OUTS: MIX (every drum in the main mix, its own output a copy - hosts that switch the outputs on by themselves
       stay audible) or SPLIT (a drum on its own output leaves the main mix) */
    std::atomic<bool> splitOuts{false};
    /* SAMPLE (as in T000R!): a drum plays a sound file of the user's instead of its circuit */
    bool loadSample(int inst, const juce::File &f);
    void clearSample(int inst);
    juce::String sampleName(int inst) const;   /* empty: the circuit */
    juce::String samplePath[df::NINST], sampleMissing[df::NINST];
    std::vector<std::shared_ptr<df::SampleData>> sampleStore;   /* (kept alive: the audio thread may still read one) */    /* MIDI notes: the General MIDI drum map, or the old one (36-45, Color 48-57) */
    int noteOf(int inst, bool color) const
    {
        const int *plain = gmMap.load() ? df::GM_NOTE : df::INST_NOTE, *col = gmMap.load() ? df::GM_COLOR_NOTE : df::INST_COLOR_NOTE;
        return color && col[inst] >= 0 ? col[inst] : plain[inst];
    }
    std::atomic<uint32_t> muteMask{0}, soloMask{0};
    std::atomic<int> stripZone{-1};
    std::atomic<bool> followPage{false};         /* << >> both lit: the step buttons follow the playing page */
    std::atomic<juce::uint32> midiSeen{0};       /* (the MIDI LED: lit until then) */              /* the touch strip: -1 untouched, 0..3 (1/4 .. 1/32) */
    std::atomic<bool> stripRolls{true};          /* (false while it sets a step's repeat) */
    /* SONG: the chain of patterns */
    void songAppend(int pattern);
    void songClear();
    std::vector<int> songCopy() const;
    /* SAVE / REVERT: the pattern as last saved (or as the project loaded it) */
    void savePattern(int i);
    void saveBank(int bank);
    void revertPattern(int i);
    /* the effective mute: the mute group, or all but the solo group */
    uint32_t silenced() const;

    /* what the panel shows */
    std::atomic<int> stepNow{-1}, patternNow{0};
    std::atomic<long long> stepCount{-1};
    std::atomic<float> meter[df::NINST] = {};
    std::vector<float> outScratch;   /* the drums' own outputs, before they are copied to the host */
    std::atomic<bool> hostPlaying{false};

    /* the patterns: read and written under the lock (the panel edits them, the audio thread plays them) */
    df::Pattern patternCopy(int i) const;
    void setPattern(int i, const df::Pattern &p);

    /* the pattern chosen, rendered offline (with the knobs as they are, at the tempo) for dragging into the DAW:
     * its audio and its notes (swtd-drag/). On the message thread. */
    bool dragTake(swtd::drag::Take &t);
    std::atomic<double> lastBpm{120.0};

    /* UNDO | REDO: every change of a pattern, the song or the kit (message thread) */
    swtd::History history;
    void beforePattern(int i, const char *what);
    void beforeSong(const char *what);
    void beforeRecording();     /* what gets played in, whatever pattern the song is on: one step back */
    void beforeKit();
    /* who plays the pattern: this machine (DAWLESS), the DAW by notes (the own sequencer quiet), or D4WN's BEAT, which
       leads: it says when, this machine adds the steps' details (SWTD Link) */
    enum Lead { LEAD_OWN, LEAD_NOTES, LEAD_HOST };
    std::atomic<int> lead{LEAD_OWN};

    /* the phone remote (swtd-remote/): PLAY, the pattern, the repeats, the mutes and the mix from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"DRUMFRUIT INSECT", juce::Colour(0xffff8a1f), this};

    uint32_t firedNum(int i) const { return engine.fired[i].load(); }   /* (the clock's test) */

private:
    void setupRemote();
    df::Engine engine;
    std::atomic<int> currentKit{0};
    std::vector<float> kitLoaded;
    std::vector<float> kitOf(int index) const;
    juce::RangedAudioParameter *params[df::NPARAM] = {};
    std::atomic<bool> internalPlay{false};
    double internalPpq = 0.0;
    double late = std::nan("");                  /* the panel was writing a pattern: the steps from here are still due */
    HostClock clock;                             /* (the DAW's, without its rounding) */
    bool lastHostPlaying = false;
    bool engineWasInternal = false;
    std::vector<df::Pattern> saved = std::vector<df::Pattern>((size_t)df::NPATTERN);
    std::vector<int> song;
    uint32_t heldNotes = 0;                      /* instruments whose MIDI note is held (the roller rolls them) */
    double blockPpq = 0.0;
    /* the pads' notes out to the DAW (recordable): each note off a moment after its note on */
    struct NoteOff {
        int note, left;
    };
    std::array<NoteOff, 32> offs{};
    int nOffs = 0;
    juce::MidiBuffer midiOut;
    mutable juce::SpinLock patLock;

    struct PadHit {
        int inst;
        float vel;
        bool accent, color;
    };
    juce::AbstractFifo padFifo{64};
    std::array<PadHit, 64> pads;

    void handleMidi(const juce::MidiMessage &m, double beats);
    bool hostMessage(const juce::MidiMessage &m);
    void writeLink(juce::XmlElement &xml) const;
    std::vector<df::Pattern> factory;            /* bank A as it came: untouched and not used by the song or a host, it is free for one */
    std::atomic<juce::uint32> hostUses{0};       /* the patterns a host has played or written (bit 0: A1) */
    bool freeForHost(int i, const df::Pattern &now, const std::vector<int> &sg) const;
    swtd::link::LateMidi waiting;                /* (notes that came while the panel was writing a pattern) */
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumfruitProcessor)
};
