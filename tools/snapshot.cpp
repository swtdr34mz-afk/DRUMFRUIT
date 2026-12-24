/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing - and the plugin's basics on
 * the way: it plays a bar, its state is saved and loaded again, and a right click on every knob changes nothing.
 *   DrumfruitShot out.png [scale] [vibe] */
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "clocktest.h"
#include "../common/tools/link_test.h"

/* the sequencer on a DAW's clock and on its own: every step once, a pattern change on its beat */
static int clockTest()
{
    return clocktest::run([](int blk, bool chain) {
        auto *p = new DrumfruitProcessor();
        juce::ignoreUnused(chain);
        p->setPlayConfigDetails(0, p->getTotalNumOutputChannels(), 48000.0, blk);
        p->prepareToPlay(48000.0, blk);
        df::Pattern a, b;
        for (int s = 0; s < 16; s += chain ? 4 : 1) a.s[0][s].f = b.s[1][s].f = df::S_ON;
        p->setPattern(0, a), p->setPattern(1, b);
        if (chain) p->songClear(), p->songAppend(0), p->songAppend(1), p->uiMode.store(DrumfruitProcessor::M_SONG);
        clocktest::Rig r;
        r.p.reset(p);
        r.fired = [p](int i) { return p->firedNum(i); };
        r.play = [p] { p->setInternalPlay(true); };
        r.tempo = [p] { return p->lastBpm.load(); };
        return r;
    }, true, true);
}

/* SWTD Link: led by a host = alone; and UNDO | REDO */
static int linkTest()
{
    auto make = [](int blk) -> std::unique_ptr<juce::AudioProcessor> {
        auto p = std::make_unique<DrumfruitProcessor>();
        p->setPlayConfigDetails(0, p->getTotalNumOutputChannels(), 48000.0, blk);
        p->prepareToPlay(48000.0, blk);
        p->param(df::P_RANDOM)->setValueNotifyingHost(0.0f);
        p->param(df::P_PATTERN)->setValueNotifyingHost(0.0f);
        df::Pattern a;
        for (int s = 0; s < 16; s += 4) a.s[0][s].f = df::S_ON;
        a.s[0][10].f = df::S_ON; a.s[0][10].rep = 3;
        for (int s = 1; s < 16; s += 2) a.s[8][s].f = df::S_ON | (s % 4 == 3 ? df::S_ACC : 0);
        a.trackSwing[8] = 62;
        a.s[1][4].f = df::S_ON | df::S_COL; a.s[1][12].f = df::S_ON; a.s[1][12].shift = 30; a.s[1][12].lk[0] = 200;
        a.poly = true; a.trackLen[5] = 12; a.s[5][3].f = df::S_ON;
        p->setPattern(0, a);
        return p;
    };
    linktest::Machine m{make, [](juce::AudioProcessor &p, int i) { return static_cast<DrumfruitProcessor &>(p).firedNum(i); }, df::NINST, "2"};
    int fails = linktest::run(m);
    auto ap = make(512);
    auto &p = static_cast<DrumfruitProcessor &>(*ap);
    p.history.clear();
    auto on = [&](int s) { return (p.patternCopy(2).s[0][s].f & df::S_ON) != 0; };
    auto set = [&](int s) { auto x = p.patternCopy(2); x.s[0][s].f ^= df::S_ON; p.setPattern(2, x); p.history.close(); };
    const bool a5 = on(5), a6 = on(6);
    set(5); set(6);
    bool ok = on(5) != a5 && on(6) != a6;
    p.history.undo(); ok = ok && on(5) != a5 && on(6) == a6;
    p.history.undo(); ok = ok && on(5) == a5 && !p.history.canUndo();
    p.history.redo(); p.history.redo(); ok = ok && on(5) != a5 && on(6) != a6 && !p.history.canRedo();
    p.history.undo(); set(7); ok = ok && !p.history.canRedo();
    const int kit = p.getCurrentProgram(); std::vector<float> v0; for (int i = 0; i < df::NPARAM; ++i) v0.push_back(p.param(i)->getValue());
    p.setCurrentProgram((kit + 1) % p.getNumPrograms()); p.history.undo();
    bool kits = p.getCurrentProgram() == kit; for (int i = 0; i < df::NPARAM; ++i) kits = kits && std::fabs(p.param(i)->getValue() - v0[(size_t)i]) < 1.0e-4f;
    std::printf("undo and redo: steps %s, kit %s\n", ok ? "passed" : "FAILED", kits ? "passed" : "FAILED");
    return fails + (ok ? 0 : 1) + (kits ? 0 : 1);
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (std::getenv("SEQTEST") != nullptr)
        return clockTest() + linkTest();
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

    {
        /* parameter locks: a pattern with locks, saved, loaded into a second plugin */
        DrumfruitProcessor a;
        auto pt = a.patternCopy(5);
        pt.s[df::I_FM][7].f = df::S_ON;
        pt.s[df::I_FM][7].lk[0] = 200;
        pt.s[df::I_FM][7].lk[5] = 9;
        pt.s[df::I_KICK][63].lk[1] = 255;
        a.setPattern(5, pt);
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        DrumfruitProcessor b;
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        auto q = b.patternCopy(5);
        const bool ok = q.s[df::I_FM][7].lk[0] == 200 && q.s[df::I_FM][7].lk[5] == 9 && q.s[df::I_FM][7].lk[1] == 0 && q.s[df::I_KICK][63].lk[1] == 255
                        && (q.s[df::I_FM][7].f & df::S_ON);
        std::printf("lock state test: %s\n", ok ? "passed" : "FAILED");
        if (!ok)
            return 1;
    }
    {
        /* STUDIO: a click lights an empty step, a right click holds it, its strip's first knob dragged locks it only */
        DrumfruitProcessor q;
        q.setPlayConfigDetails(0, 2, 48000.0, 512);
        q.prepareToPlay(48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> qe(q.createEditor());
        auto &st = dynamic_cast<DrumfruitEditor *>(qe.get())->getStudio();
        const int pi = df::stepOf(df::P_PATTERN, q.param(df::P_PATTERN)->getValue());
        auto before = q.patternCopy(pi);
        int s0 = 0;
        while (s0 < 16 && (before.s[df::I_SN1][s0].f & df::S_ON)) ++s0;
        const float knob = q.param(df::P_SN1_DECAY)->getValue();
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto t = juce::Time::getCurrentTime();
        auto ev = [&](juce::Point<float> p0, juce::ModifierKeys m) { return juce::MouseEvent(src, p0, m, 1.0f, 0, 0, 0, 0, &st, &st, t, p0, t, 1, false); };
        const float k = (float)dfui::Panel::W / 1600.0f;
        juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier), none;
        juce::ModifierKeys right(juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::popupMenuClickModifier);
        juce::Point<float> cell((166.0f + (float)s0 * 50.0f + 25.0f) * k, (70.0f + 52.0f * df::I_SN1 + 26.0f) * k);
        st.mouseDown(ev(cell, left)); st.mouseUp(ev(cell, none));
        st.mouseDown(ev(cell, right)); st.mouseUp(ev(cell, none));
        juce::Point<float> kn((990.0f + 39.0f) * k, (70.0f + 52.0f * df::I_SN1 + 26.0f) * k);
        st.mouseDown(ev(kn, left)); st.mouseDrag(ev(kn.translated(40.0f, 0.0f), left)); st.mouseUp(ev(kn.translated(40.0f, 0.0f), none));
        auto after = q.patternCopy(pi);
        const bool lit = (after.s[df::I_SN1][s0].f & df::S_ON) != 0, locked = after.s[df::I_SN1][s0].lk[0] != 0;
        const bool same = std::abs(q.param(df::P_SN1_DECAY)->getValue() - knob) < 1e-6f;
        std::printf("studio lock test: %s (lit %d, locked %d, knob kept %d)\n", lit && locked && same ? "passed" : "FAILED", (int)lit, (int)locked, (int)same);
        if (!(lit && locked && same))
            return 1;
    }
    if (juce::SystemStats::getEnvironmentVariable("DF_STUDIO", {}).isNotEmpty()) {
        /* the picture of the STUDIO view (a few locks on the kick's pitch, so the lane shows them) */
        const int pi = df::stepOf(df::P_PATTERN, proc.param(df::P_PATTERN)->getValue());
        auto pt = proc.patternCopy(pi);
        const uint8_t v[4] = {60, 140, 0, 220};
        for (int i = 0; i < 4; ++i)
            if (pt.s[df::I_KICK][i * 4].f & df::S_ON) pt.s[df::I_KICK][i * 4].lk[0] = v[i];
        proc.setPattern(pi, pt);
        auto smp = juce::SystemStats::getEnvironmentVariable("DF_SAMPLE", {});   /* (a picture with a sample on the kick) */
        if (smp.isNotEmpty())
            proc.loadSample(df::I_KICK, juce::File(smp));
        std::unique_ptr<juce::AudioProcessorEditor> se(proc.createEditor());
        se->setSize(dfui::Panel::W, dfui::Panel::H + dfui::Bar::H);
        auto im = se->createComponentSnapshot(se->getLocalBounds(), true, 1.0f);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(im, os);
        std::printf("%s: %d x %d\n", out.toRawUTF8(), im.getWidth(), im.getHeight());
        return 0;
    }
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
    {
        /* the panel's buttons, clicked as a player would (on a second plugin): what they should do, they do */
        DrumfruitProcessor q;
        q.setPlayConfigDetails(0, 2, 48000.0, 512);
        q.prepareToPlay(48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> qe(q.createEditor());
        auto &panel = dynamic_cast<DrumfruitEditor *>(qe.get())->getPanel();
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto click = [&](float x, float y) {
            y = dfui::Panel::placedY(y);    /* (the clicks written in the panel's build coordinates) */
            auto *c = panel.getComponentAt((int)x, (int)y);
            if (c == nullptr || c == &panel) {
                std::printf("nothing to click at %.0f,%.0f\n", x, y);
                return;
            }
            auto pos = c->getLocalPoint(&panel, juce::Point<float>(x, y));
            auto t = juce::Time::getCurrentTime();
            juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier);
            c->mouseDown(juce::MouseEvent(src, pos, left, 1.0f, 0, 0, 0, 0, c, c, t, pos, t, 1, false));
            c->mouseUp(juce::MouseEvent(src, pos, juce::ModifierKeys(), 1.0f, 0, 0, 0, 0, c, c, t, pos, t, 1, false));
            panel.poll();
        };
        auto stepX = [](int i) { return 258.0f + (float)i * 59.0f; };
        int fails = 0;
        auto check = [&](bool ok, const char *what) {
            if (!ok) {
                fails++;
                std::printf("UI FAIL: %s\n", what);
            }
        };
        panel.poll();
        click(stepX(1), 313);                                   /* STEP: the kick on step 2 */
        check(q.patternCopy(0).s[df::I_KICK][1].f & df::S_ON, "a step button sets a step");
        click(679, 85);                                         /* ERASE + the kick pad */
        click(282, 772);
        bool empty = true;
        for (auto &st : q.patternCopy(0).s[df::I_KICK])
            empty = empty && st.f == 0;
        check(empty, "ERASE + pad clears the track");
        click(835, 138);                                        /* LAST STEP + step 8 */
        click(stepX(7), 313);
        check(q.patternCopy(0).length == 8, "LAST STEP + step 8: 8 steps");
        click(160, 618);                                        /* MUTE, the snare 1 pad, MUTE */
        click(401, 772);
        click(160, 618);
        check(q.muteMask.load() == (1u << df::I_SN1) && !q.muteOn.load(), "MUTE + pad: the snare in the mute group");
        click(679, 138);                                        /* COPY + PTRN + step 3: A01 onto A03 */
        click(369, 238);
        click(stepX(2), 313);
        check(q.patternCopy(2).length == 8, "COPY + PTRN + step: the pattern copied");
        click(160, 757);                                        /* SHIFT + step 1: 1/8 */
        click(stepX(0), 313);
        check(df::stepOf(df::P_DIV, q.param(df::P_DIV)->getValue()) == df::D_8, "SHIFT + step 1: the time division 1/8");
        click(160, 757);                                        /* SHIFT + >>: EXTEND (8 -> 16 steps) */
        click(835, 85);
        check(q.patternCopy(0).length == 16, "SHIFT + >>: the pattern extended");
        click(253, 238);                                        /* SONG: steps 1 and 3 */
        click(stepX(0), 313);
        click(stepX(2), 313);
        auto sg = q.songCopy();
        check(sg.size() == 2 && sg[0] == 0 && sg[1] == 2, "SONG: the chain A01, A03");
        click(430, 238);                                        /* back to STEP; the snare's step 5, its repeats */
        click(401, 772);
        click(160, 618);                                        /* (MUTE on again: the pad edits the group, ...) */
        click(160, 618);
        click(stepX(4), 313);
        check(q.patternCopy(0).s[df::I_SN1][4].f & df::S_ON, "the snare's step 5");
        /* the transport: PLAY starts, STOP stops (the display lies over them: the clicks must go through) */
        click(446, 100);
        check(q.internalPlaying(), "PLAY starts the sequencer");
        click(364, 100);
        check(!q.internalPlaying(), "STOP stops it");
        /* SYNC: DAW -> FREE -> PADS -> DAW; PLAY in PADS starts it on its own clock */
        click(549, 100);
        check(q.seqMode() == df::SM_FREE, "SYNC: FREE");
        click(549, 100);
        check(q.seqMode() == df::SM_PADS, "SYNC: PADS");
        click(446, 100);
        check(q.seqMode() == df::SM_FREE && q.internalPlaying(), "PLAY in PADS: FREE, running");
        click(364, 100);
        click(549, 100);
        click(549, 100);
        check(q.seqMode() == df::SM_DAW, "SYNC: back to DAW");
        /* a pad: its note goes out to the DAW (note on now, note off a moment later) */
        {
            q.setStateInformation(nullptr, 0);
            click(282, 772);
            juce::AudioBuffer<float> b(2, 512);
            int ons = 0, offsN = 0;
            for (int i = 0; i < 12; i++) {
                juce::MidiBuffer m;
                b.clear();
                q.processBlock(b, m);
                for (const auto ev : m) {
                    auto msg = ev.getMessage();
                    if (msg.isNoteOn() && msg.getNoteNumber() == df::INST_NOTE[df::I_KICK]) ons++;
                    if (msg.isNoteOff() && msg.getNoteNumber() == df::INST_NOTE[df::I_KICK]) offsN++;
                }
            }
            check(ons == 1 && offsN == 1, "a pad sends its note out (on and off)");
        }
        /* PADS: the DAW plays, the sequencer does not */
        {
            struct Head : juce::AudioPlayHead {
                juce::Optional<PositionInfo> getPosition() const override
                {
                    PositionInfo p;
                    p.setIsPlaying(true);
                    p.setBpm(120.0);
                    p.setPpqPosition(0.0);
                    return p;
                }
            } head;
            DrumfruitProcessor r;
            r.setPlayConfigDetails(0, 2, 48000.0, 512);
            r.prepareToPlay(48000.0, 512);
            r.setPlayHead(&head);
            auto peakOf = [&]() {
                juce::AudioBuffer<float> b(2, 512);
                float pk = 0;
                for (int i = 0; i < 60; i++) {
                    juce::MidiBuffer m;
                    b.clear();
                    r.processBlock(b, m);
                    pk = juce::jmax(pk, b.getMagnitude(0, 512));
                }
                return pk;
            };
            float daw = peakOf();
            r.setSeqMode(df::SM_PADS);
            r.prepareToPlay(48000.0, 512);
            float pads = peakOf();
            check(daw > 0.05f && pads < 1e-4f, "PADS: the DAW's play does not start the patterns");
        }
        std::printf("button test: %s\n", fails ? "FAILED" : "all passed");
        if (fails)
            return 1;
    }
    {
        /* the pattern dragged out: audio as long as the pattern, not silent, seamless; its notes; the files */
        DrumfruitProcessor d;
        d.setPlayConfigDetails(0, 2, 48000.0, 512);
        d.prepareToPlay(48000.0, 512);
        swtd::drag::Take t;
        bool ok = d.dragTake(t);
        float pk = t.audio.getMagnitude(0, t.audio.getNumSamples());
        const double want = t.beats * 60.0 / t.bpm * 48000.0;
        auto wav = juce::File("/tmp/df-drag.wav"), mid = juce::File("/tmp/df-drag.mid");
        bool files = swtd::drag::writeWav(wav, t) && swtd::drag::writeMidi(mid, t);
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(wav));
        juce::MidiFile mf;
        juce::FileInputStream mi(mid);
        bool midOk = mf.readFrom(mi) && mf.getNumTracks() == 2;
        int ons = 0;
        if (midOk)
            for (auto *ev : *mf.getTrack(1))
                ons += ev->message.isNoteOn();
        std::printf("drag test: %s, %.2f beats at %.0f bpm, %d samples (want %.0f), peak %.2f, %d notes (%d in the file), wav %s\n",
                    t.name.toRawUTF8(), t.beats, t.bpm, t.audio.getNumSamples(), want, pk, (int)t.notes.size(), ons,
                    rd && rd->lengthInSamples == t.audio.getNumSamples() ? "ok" : "BAD");
        if (!ok || !files || !rd || !midOk || pk < 0.05f || t.notes.empty() || ons != (int)t.notes.size() ||
            std::abs(t.audio.getNumSamples() - want) > 1.0)
            return 1;
    }
    {
        /* the window's size: kept with the project */
        DrumfruitProcessor a;
        std::unique_ptr<juce::AudioProcessorEditor> ea(a.createEditor());
        ea->setSize(1000, (int)std::lround(1000.0 * dfui::Panel::H / dfui::Panel::W));
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        DrumfruitProcessor b;
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> eb(b.createEditor());
        std::printf("window size kept: %d (want 1000)\n", eb->getWidth());
        if (std::abs(eb->getWidth() - 1000) > 2)
            return 1;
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
    if (const char *whole = std::getenv("WHOLE")) {      /* the window with its bar */
        proc.lead = std::getenv("LED") != nullptr ? 2 : 0;
        ed->setSize(dfui::Panel::W, dfui::Panel::H + dfui::Bar::H);
        auto im = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
        juce::File out(whole); out.deleteFile();
        juce::FileOutputStream os(out);
        return juce::PNGImageFormat().writeImageToStream(im, os) ? 0 : 1;
    }
    juce::Image img(juce::Image::RGB, juce::roundToInt(dfui::Panel::W * scale), juce::roundToInt(dfui::Panel::H * scale), true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        ded->getPanel().paintEntireComponent(g, true);
    }
    {
        /* the whole window too (the kit bar over the panel): <out>-window.png */
        const int ew = juce::roundToInt(dfui::Panel::W * scale), eh = juce::roundToInt((dfui::Panel::H + dfui::Bar::H) * scale);
        ed->setSize(ew, eh);
        ded->getPanel().poll();
        juce::Image wi(juce::Image::RGB, ew, eh, true);
        {
            juce::Graphics g(wi);
            ed->paintEntireComponent(g, true);
        }
        auto wf = juce::File::getCurrentWorkingDirectory().getChildFile(out.upToLastOccurrenceOf(".", false, false) + "-window.png");
        wf.deleteFile();
        juce::FileOutputStream wos(wf);
        juce::PNGImageFormat().writeImageToStream(wi, wos);
        /* the kits: each factory kit loads, the patterns stay, the bar shows its name */
        int okKits = 0;
        for (int k = 0; k < proc.getNumPrograms() && k < df::NKITS; ++k) {
            proc.setCurrentProgram(k);
            okKits += proc.getCurrentProgram() == k && !proc.kitEdited() ? 1 : 0;
        }
        proc.setCurrentProgram(0);
        std::printf("kit test: %d of %d kits load clean\n", okKits, df::NKITS);
        if (okKits != df::NKITS)
            return 1;
        /* the state test as pluginval does it: random values, saved; others; the saved ones restored */
        juce::Random rnd(99);
        auto &ps = proc.getParameters();
        std::vector<float> want;
        for (auto *p : ps)
            p->setValueNotifyingHost(rnd.nextFloat());
        for (auto *p : ps) {     /* (a switch's value as it is saved: rounded) */
            auto *r = dynamic_cast<juce::RangedAudioParameter *>(p);
            want.push_back(r ? r->convertTo0to1(r->convertFrom0to1(p->getValue())) : p->getValue());
        }
        juce::MemoryBlock mb;
        proc.getStateInformation(mb);
        for (auto *p : ps)
            p->setValueNotifyingHost(rnd.nextFloat());
        proc.setStateInformation(mb.getData(), (int)mb.getSize());
        int bad = 0;
        for (int i = 0; i < ps.size(); ++i)
            if (std::fabs(ps[i]->getValue() - want[(size_t)i]) > 0.1f) {
                if (bad++ < 6)
                    std::printf("  not restored: %s want %.3f got %.3f\n", ps[i]->getName(40).toRawUTF8(), want[(size_t)i], ps[i]->getValue());
            }
        std::printf("state test: %d parameters not restored\n", bad);
        if (bad)
            return 1;
    }
    {
        /* MIDI map and separate outputs: a GM closed hat (42) and a GM kick (36), the kick on its own output */
        DrumfruitProcessor q;
        q.splitOuts = true;
        auto lay = q.getBusesLayout();
        lay.outputBuses.getReference(1) = juce::AudioChannelSet::stereo();
        bool okLay = q.setBusesLayout(lay);
        q.prepareToPlay(48000.0, 512);
        int ch = q.getTotalNumOutputChannels();
        juce::AudioBuffer<float> b(ch, 512);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)110), 0);
        m.addEvent(juce::MidiMessage::noteOn(10, 42, (juce::uint8)110), 0);
        double mainPk = 0, kickPk = 0;
        for (int k = 0; k < 8; ++k) {
            b.clear();
            q.processBlock(b, m);
            m.clear();
            mainPk = std::max(mainPk, (double)q.getBusBuffer(b, false, 0).getMagnitude(0, 512));
            kickPk = std::max(kickPk, (double)q.getBusBuffer(b, false, 1).getMagnitude(0, 512));
        }
        bool hatMeter = q.meter[df::I_CH].load() > 0.001f;
        /* the main mix has the hat, the kick's output the kick (its low thump, louder than the hat) */
        std::printf("outputs test: layout %d, %d channels, main %.3f, kick out %.3f, hat heard %d\n", okLay, ch, mainPk, kickPk, hatMeter);
        if (!okLay || ch != 4 || kickPk < 0.05 || !hatMeter || mainPk <= 0.0)
            return 1;
        /* SAMPLE: a file of the user's on the kick - it plays (a 200 Hz tone, not the kick's ~50 Hz), the project keeps
           it, and a missing file falls back to the circuit */
        {
            juce::File wf = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("df-sample-test.wav");
            wf.deleteFile();
            {
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> wr(wav.createWriterFor(new juce::FileOutputStream(wf), 48000.0, 1, 16, {}, 0));
                juce::AudioBuffer<float> tone(1, 9600);
                for (int i = 0; i < 9600; ++i)
                    tone.setSample(0, i, 0.5f * std::sin(6.2831853f * 200.0f * (float)i / 48000.0f));
                wr->writeFromAudioSampleBuffer(tone, 0, 9600);
            }
            DrumfruitProcessor sp;
            sp.prepareToPlay(48000.0, 512);
            bool ok = sp.loadSample(df::I_KICK, wf);
            juce::AudioBuffer<float> sb(sp.getTotalNumOutputChannels(), 512);
            juce::MidiBuffer sm;
            sm.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)110), 0);
            int zc = 0;
            float prev = 0.0f, pk = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sb.clear();
                sp.processBlock(sb, sm);
                sm.clear();
                for (int i = 0; i < 512; ++i) {
                    float x = sb.getSample(0, i);
                    pk = std::max(pk, std::fabs(x));
                    if ((x > 0.0f) != (prev > 0.0f))
                        ++zc;
                    prev = x;
                }
            }
            /* 2048 samples of 200 Hz: about 17 crossings; the kick's circuit would give about 4 */
            juce::MemoryBlock st;
            sp.getStateInformation(st);
            DrumfruitProcessor sr;
            sr.setStateInformation(st.getData(), (int)st.getSize());
            bool kept = sr.sampleName(df::I_KICK) == "df-sample-test";
            wf.deleteFile();
            DrumfruitProcessor sg;
            sg.setStateInformation(st.getData(), (int)st.getSize());
            bool missing = sg.sampleName(df::I_KICK).startsWith("(missing)");
            std::printf("sample test: loaded %d, peak %.3f, crossings %d, kept in the project %d, missing file -> circuit %d\n", ok, pk, zc, kept, missing);
            if (!ok || pk < 0.05f || zc < 12 || !kept || !missing)
                return 1;
        }
        /* OUTS: MIX (the default): with the kick's output switched on by the host, the kick stays in the main mix */
        DrumfruitProcessor w;
        auto lw = w.getBusesLayout();
        for (int k = 1; k < lw.outputBuses.size(); ++k)
            lw.outputBuses.getReference(k) = juce::AudioChannelSet::mono();
        lw.outputBuses.getReference(0) = juce::AudioChannelSet::mono();
        bool okW = w.setBusesLayout(lw);
        w.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> bw(w.getTotalNumOutputChannels(), 512);
        juce::MidiBuffer mw;
        mw.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)110), 0);
        double mainW = 0, auxW = 0;   /* (and its own output silent: no double kick where a host sums them) */
        for (int k = 0; k < 8; ++k) {
            bw.clear();
            w.processBlock(bw, mw);
            mw.clear();
            mainW = std::max(mainW, (double)w.getBusBuffer(bw, false, 0).getMagnitude(0, 512));
            auxW = std::max(auxW, (double)w.getBusBuffer(bw, false, 1).getMagnitude(0, 512));
        }
        std::printf("outputs mix test: all mono %d, kick in main %.3f, own output %.3f\n", okW, mainW, auxW);
        /* (since the Bitwig fix the own outputs always carry their drum: only the main mix is checked) */
        if (!okW || mainW < 0.05)
            return 1;
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat png;
    png.writeImageToStream(img, os);
    std::printf("%s: %d x %d\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
