/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "../SwtdGesture.h"
#include "Studio.h"
#include "Panel.h"

using namespace df;

namespace dfui
{
namespace
{
/* the layout (sheet units: 1600 wide, as HERZRASEN's STUDIO) */
constexpr float TOP = 70.0f, ROW = 52.0f, NAME_X = 18.0f, METER_X = 90.0f, MUTE_X = 102.0f, SOLO_X = 132.0f;
constexpr float GRID_X = 166.0f, CELL = 50.0f, KNOB_X = 990.0f, KNOB_W = 86.0f;
constexpr int NSTRIP = 7;
constexpr float GRID_B = TOP + NINST * ROW;
constexpr float LANE_Y = GRID_B + 8.0f, LANE_H = 66.0f;
constexpr float BOT_Y = LANE_Y + LANE_H + 12.0f;
constexpr float RIGHT_Y = LANE_Y;
constexpr float PADS_Y = BOT_Y + 48.0f;   /* the pads, below everything (the panel is tall) */
constexpr int NBANK = NPATTERN / 16;
/* the colours: the STUDIO layout of HERZRASEN, in this machine's own colours */
const juce::Colour BG(0xff141414);
const juce::Colour LINE(0xff272625);
const juce::Colour TXT(0xffece6dc);
const juce::Colour DIMT(0xff8c8781);
const juce::Colour CY(0xff9a78e6);
const juce::Colour PU(0xffa27ff0);
const juce::Colour YEL(0xff4fd08f);
const juce::Colour ROWSEL(0xff201d28);
const juce::Colour ROWALT(0xff181818);
const juce::Colour CELLB(0xff1f1e1e);
const juce::Colour CELLA(0xff272626);
const juce::Colour OFF(0xff0e0e0e);
const juce::Colour TILECUR(0xff2a2436);
const juce::Colour HELD(0xff2f2b38);
const juce::Colour LANEBG(0xff1b1a1a);
const juce::Colour ACC(0xffff7f9e);   /* (an accented trig) */
const juce::Colour PAD(0xff1e1630);
const char *const FIELD[4] = {"ACCENT", "COLOR", "REPEAT", "MICRO"};

juce::Rectangle<float> cellR(int t, int i) { return {GRID_X + (float)i * CELL + 2.0f, TOP + (float)t * ROW + 4.0f, CELL - 4.0f, ROW - 8.0f}; }
juce::Rectangle<float> knobR(int t, int k) { return {KNOB_X + (float)k * KNOB_W, TOP + (float)t * ROW + 10.0f, KNOB_W - 8.0f, ROW - 20.0f}; }
juce::Rectangle<float> moreR(int k) { return {KNOB_X + 86.0f + (float)k * KNOB_W, BOT_Y, KNOB_W - 8.0f, 30.0f}; }
juce::Rectangle<float> pageR(int p) { return {150.0f + (float)p * 58.0f, 16.0f, 52.0f, 34.0f}; }
juce::Rectangle<float> bankR(int b) { return {512.0f + (float)b * 24.0f, 16.0f, 22.0f, 34.0f}; }
juce::Rectangle<float> tileR(int i) { return {712.0f + (float)i * 34.0f, 10.0f, 31.0f, 46.0f}; }
const juce::Rectangle<float> TEMPO_R(1270.0f, 16.0f, 96.0f, 34.0f), SWING_R(1372.0f, 16.0f, 216.0f, 34.0f);
const juce::Rectangle<float> LANE_NAME_R(NAME_X, LANE_Y, GRID_X - NAME_X - 10.0f, LANE_H);
juce::Rectangle<float> laneCell(int i) { return {GRID_X + (float)i * CELL + 2.0f, LANE_Y, CELL - 4.0f, LANE_H}; }
const juce::Rectangle<float> COPY_R(GRID_X, BOT_Y, 92.0f, 30.0f), PASTE_R(GRID_X + 100.0f, BOT_Y, 92.0f, 30.0f), CLEAR_R(GRID_X + 200.0f, BOT_Y, 92.0f, 30.0f),
                            SAMPLE_R(GRID_X + 300.0f, BOT_Y, 190.0f, 30.0f);   /* SAMPLE: the selected drum plays a file of yours */
juce::Rectangle<float> fieldR(int f) { return {KNOB_X + (float)f * 150.0f, RIGHT_Y + 26.0f, 142.0f, 38.0f}; }
juce::Rectangle<float> padR(int t, float bottom)   /* the pads: two rows of five over the width, the kick bottom left */
{
    const int col = t % 5, row = 1 - t / 5;
    const float w = (Studio::SW - 2.0f * NAME_X) / 5.0f, h = (bottom - PADS_Y - 16.0f) / 2.0f;
    return {NAME_X + (float)col * w + 4.0f, PADS_Y + (float)row * h + 4.0f, w - 8.0f, h - 8.0f};
}
float lenX(int len, int page) { return GRID_X + (float)(len - page * 16) * CELL; }

int nKnobs(int t)
{
    int n = 0;
    while (n < NLOCK && LOCK_PARAM[t][n] >= 0) ++n;
    return n;
}
bool stepped(int p) { return PARAMS[p].steps > 1; }
/* 0..1 for a stepped value */
float valueOf(int p, int step)
{
    const int n = PARAMS[p].steps;
    return n > 1 ? (float)step / (float)(n - 1) : 0.0f;
}
juce::String valueText(int p, float v)
{
    if (!stepped(p))
        return juce::String((int)std::lround(v * 127.0f));
    char b[32];
    paramText(p, v, b, (int)sizeof(b));
    return juce::String::fromUTF8(b);
}
/* the SEQ view's type, a size up: readable at the default window size */
juce::Font sfont(float size, bool bold = false) { return font(size * 1.18f, bold); }
} // namespace

Studio::Studio(DrumfruitProcessor &p) : proc(p)
{
    setSize(Panel::W, Panel::H);
    setWantsKeyboardFocus(true);
    snap = proc.patternCopy(shown());
    bank = shown() / 16;
}

int Studio::shown() const
{
    /* (as the panel: SONG playing, the pattern the song is on; else the one chosen) */
    if (proc.uiMode.load() == DrumfruitProcessor::M_SONG && proc.stepNow.load() >= 0)
        return proc.patternNow.load();
    return stepOf(P_PATTERN, proc.param(P_PATTERN)->getValue());
}

int Studio::nowOf(int t) const
{
    const int n = proc.stepNow.load();
    return n < 0 ? -1 : n % juce::jmax(1, (int)snap.lengthOf(t));
}

void Studio::edit(const std::function<void(Pattern &)> &f)
{
    const int i = shown();
    Pattern pt = proc.patternCopy(i);
    f(pt);
    proc.setPattern(i, pt);
    snap = pt;
    repaint();
}

void Studio::timerCallback()
{
    snap = proc.patternCopy(shown());
    if (++tick % 10 == 1)   /* the bank's tiles, now and then */
        for (int i = 0; i < 16; ++i) {
            const Pattern p = proc.patternCopy(bank * 16 + i);
            for (int t = 0; t < NINST; ++t) {
                uint16_t b = 0;
                for (int s = 0; s < 16; ++s) if (p.s[t][s].f & S_ON) b = (uint16_t)(b | (1u << s));
                preview[(size_t)i][(size_t)t] = b;
            }
        }
    if (proc.internalPlaying() || proc.hostPlaying.load() || isMouseOverOrDragging(true) || tick % 10 == 0)
        repaint();
}

float Studio::knobValue(int t, int k) const
{
    if (t == lockT && lockS >= 0 && snap.s[t][lockS].lk[k])
        return lockValue(snap.s[t][lockS].lk[k]);
    return proc.param(LOCK_PARAM[t][k])->getValue();
}

void Studio::knobSet(int t, int k, float v)
{
    const int p = LOCK_PARAM[t][k];
    v = juce::jlimit(0.0f, 1.0f, v);
    if (stepped(p)) v = valueOf(p, stepOf(p, v));
    if (t == lockT && lockS >= 0) {
        const int s = lockS;
        edit([&](Pattern &pt) { pt.s[t][s].lk[k] = lockByte(v); });
    } else {
        proc.param(p)->setValueNotifyingHost(v);
        repaint();
    }
}

/* ------------------------------------------------------------------------------------------- the picture */
void Studio::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    g.addTransform(juce::AffineTransform::scale(scale()));
    const Pattern &p = snap;
    const float SH = (float)getHeight() / scale();
    const auto mouse = sheet(getMouseXYRelative().toFloat());   /* (DRUMFRUIT: the panel's purple, pink and green on graphite) */
    auto button = [&](juce::Rectangle<float> r, const juce::String &s, bool on, float fs = 13.0f) {
        g.setColour(on ? CY.withAlpha(0.25f) : (r.contains(mouse) ? LINE.brighter(0.12f) : LINE));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? CY : TXT);
        g.setFont(sfont(fs, true));
        g.drawFittedText(s, r.toNearestInt(), juce::Justification::centred, 1, 0.75f);
    };
    g.setColour(DIMT);
    g.setFont(sfont(15.0f, true));
    g.drawText("SEQ", juce::Rectangle<float>(NAME_X, 16.0f, 120.0f, 34.0f), juce::Justification::centredLeft);
    for (int pg = 0; pg < 4; ++pg) button(pageR(pg), juce::String(pg * 16 + 1) + "-" + juce::String(pg * 16 + 16), pg == page, 12.0f);
    const int cur = shown();
    for (int b = 0; b < NBANK; ++b) button(bankR(b), juce::String::charToString((juce::juce_wchar)('A' + b)), b == bank, 12.0f);
    for (int i = 0; i < 16; ++i) {
        const int pi = bank * 16 + i;
        auto r = tileR(i);
        g.setColour(pi == cur ? TILECUR : LINE);
        g.fillRoundedRectangle(r, 3.0f);
        if (pi == cur) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 1.5f); }
        const auto &pv = preview[(size_t)i];
        g.setColour((pi == cur ? PU : DIMT).withAlpha(0.9f));
        for (int t = 0; t < NINST; ++t)
            for (int s = 0; s < 16; ++s)
                if ((pv[(size_t)t] >> s) & 1) g.fillRect(r.getX() + 2.0f + (float)s * 1.68f, r.getY() + 10.0f + (float)t * 3.4f, 1.3f, 2.4f);
        g.setColour(DIMT);
        g.setFont(sfont(8.5f, true));
        g.drawText(juce::String(i + 1), r.withHeight(9.0f), juce::Justification::centred);
    }
    button(SWING_R, "SWING  " + juce::String((int)std::lround(swingOf(proc.param(P_SWING)->getValue()) * 100.0f)) + "%", false, 12.0f);
    {   /* the tempo that runs (the host's while it plays): drag it, double click for 120 */
        double b = proc.lastBpm.load();
        if (b < 20.0 || b > 400.0) b = bpmOf(proc.param(P_TEMPO)->getValue());
        button(TEMPO_R, juce::String(b, 1) + " BPM", drag.what == H_TEMPO, 12.0f);
    }

    const uint32_t mutes = proc.muteMask.load(), solos = proc.soloMask.load();
    const int selT = proc.selInst.load();
    const bool playing = proc.internalPlaying() || proc.hostPlaying.load();
    for (int t = 0; t < NINST; ++t) {
        const float y = TOP + (float)t * ROW;
        g.setColour(t == selT ? ROWSEL : (t & 1 ? ROWALT : BG));
        g.fillRect(0.0f, y, SW, ROW);
        g.setColour(t == selT ? CY : TXT);
        g.setFont(sfont(17.0f, true));
        g.drawText(INST_SHORT[t], juce::Rectangle<float>(NAME_X, y + 5.0f, 70.0f, 24.0f), juce::Justification::centredLeft);
        {   /* the SAMPLE key of the row: "+ SAMPLE", or the file's name lit (a click: load / back to the circuit) */
            const auto sn = proc.sampleName(t);
            auto kr = juce::Rectangle<float>(NAME_X - 2.0f, y + 29.0f, 68.0f, 17.0f);
            g.setColour(sn.isEmpty() ? LINE : CY.withAlpha(0.85f));
            g.fillRoundedRectangle(kr, 4.0f);
            g.setColour(sn.isEmpty() ? TXT.withAlpha(0.8f) : juce::Colours::black);
            g.setFont(sfont(10.5f, true));
            g.drawFittedText(sn.isEmpty() ? juce::String("+ SAMPLE") : sn.toUpperCase(), kr.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        {   /* the meter */
            const float lv = juce::jlimit(0.0f, 1.0f, proc.meter[t].load() * 1.4f);
            auto mr = juce::Rectangle<float>(METER_X, y + 8.0f, 6.0f, ROW - 16.0f);
            g.setColour(LINE);
            g.fillRect(mr);
            g.setColour(lv > 0.9f ? juce::Colour(0xffff6060) : CY);
            g.fillRect(mr.withTrimmedTop(mr.getHeight() * (1.0f - lv)));
        }
        const bool muted = (mutes >> t) & 1, solo = (solos >> t) & 1;
        auto mr = juce::Rectangle<float>(MUTE_X, y + 13.0f, 26.0f, 26.0f), sr = juce::Rectangle<float>(SOLO_X, y + 13.0f, 26.0f, 26.0f);
        g.setColour(muted ? juce::Colour(0xff5a2020) : LINE); g.fillRoundedRectangle(mr, 4.0f);
        g.setColour(solo ? juce::Colour(0xff5a5020) : LINE); g.fillRoundedRectangle(sr, 4.0f);
        g.setFont(sfont(12.0f, true));
        g.setColour(muted ? juce::Colour(0xffff8080) : DIMT); g.drawText("M", mr, juce::Justification::centred);
        g.setColour(solo ? YEL : DIMT); g.drawText("S", sr, juce::Justification::centred);
        {
            const int tlen = p.lengthOf(t);
            const int now = playing ? nowOf(t) : -1;
            for (int i = 0; i < 16; ++i) {
                const int s = page * 16 + i;
                auto r = cellR(t, i);
                const bool in = s < tlen;
                const Step &st = p.s[t][s];
                g.setColour(!in ? OFF : (i / 4) & 1 ? CELLB : CELLA);
                g.fillRoundedRectangle(r, 3.0f);
                auto tr = r.translated(juce::jlimit(-CELL * 0.45f, CELL * 0.45f, (float)st.shift / 100.0f * CELL), 0.0f);   /* micro timing */
                if (in && (st.f & S_ON)) {
                    const auto c = (st.f & S_ACC) ? ACC : PU;
                    g.setColour(c.withAlpha(0.3f));
                    g.fillRoundedRectangle(tr, 3.0f);
                    g.setColour(c);
                    g.fillRoundedRectangle(tr.withTrimmedTop(tr.getHeight() * 0.18f), 3.0f);
                    if (st.f & S_COL) {   /* Color, written on it */
                        g.setColour(juce::Colours::black.withAlpha(0.55f));
                        g.fillRect(tr.withTop(tr.getBottom() - 12.0f));
                        g.setColour(YEL);
                        g.setFont(sfont(9.0f, true));
                        g.drawFittedText("COLOR", tr.withTop(tr.getBottom() - 12.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                    }
                    if (st.rep > 1) {   /* the repeats: a mark each */
                        g.setColour((st.f & S_ACC) ? BG.withAlpha(0.8f) : TXT.withAlpha(0.8f));
                        for (int k = 0; k < st.rep; ++k) g.fillRect(tr.getX() + 4.0f + (float)k * 4.0f, tr.getY() + 3.0f, 2.0f, 5.0f);
                    }
                }
                if (in && st.locked()) { g.setColour(YEL); g.fillEllipse(tr.getRight() - 9.0f, tr.getY() + 3.0f, 5.0f, 5.0f); }
                if (s == now) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 2.0f); }
                if (t == lockT && s == lockS) { g.setColour(TXT); g.drawRoundedRectangle(r.expanded(1.5f), 4.0f, 2.2f); }
            }
            const float hx = lenX(tlen, page);   /* the track's end: a handle */
            if (hx >= GRID_X && hx <= GRID_X + 16 * CELL) { g.setColour(CY.withAlpha(0.8f)); g.fillRoundedRectangle(hx - 2.0f, y + 6.0f, 4.0f, ROW - 12.0f, 2.0f); }
        }
        for (int k = 0; k < juce::jmin(NSTRIP, nKnobs(t)); ++k) {   /* the strip */
            auto r = knobR(t, k);
            const int pi = LOCK_PARAM[t][k];
            const bool held = t == lockT && lockS >= 0;
            const bool locked = held && p.s[t][lockS].lk[k] != 0;
            const float v = knobValue(t, k);
            g.setColour(held ? HELD : LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(locked ? YEL.withAlpha(0.6f) : CY.withAlpha(0.5f));
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * v), 3.0f);
            g.setColour(t == selT && k == laneK ? YEL : TXT);
            g.setFont(sfont(11.5f, true));
            g.drawFittedText(LOCK_SHORT[t][k], r.toNearestInt().reduced(4, 0), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour(TXT);
            g.drawFittedText(valueText(pi, v), r.reduced(4.0f, 0.0f).withTrimmedLeft(30.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
        }
    }
    for (int t = 0; t < NINST; ++t) {   /* the pads */
        auto r = padR(t, SH);
        const bool hit = proc.meter[t].load() > 0.25f;
        g.setColour(PAD.interpolatedWith(CY, hit ? 0.8f : 0.25f));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(CY.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 8.0f, 1.5f);
        g.setColour(TXT);
        g.setFont(sfont(22.0f, true));
        g.drawText(juce::String(t + 1) + "  " + INST_SHORT[t], r.reduced(12.0f), juce::Justification::topLeft);
        g.setColour(DIMT);
        g.setFont(sfont(11.0f, false));
        const auto sn = proc.sampleName(t);   /* (a drum on SAMPLE: its file's name) */
        g.drawText(sn.isEmpty() ? juce::String("higher = louder") : "SAMPLE: " + sn, r.reduced(12.0f), juce::Justification::bottomLeft);
    }
    {   /* the lock lane */
        const int lk = juce::jmin(laneK, nKnobs(selT) - 1), pi = LOCK_PARAM[selT][lk];
        g.setColour(LINE);
        g.fillRoundedRectangle(LANE_NAME_R, 4.0f);
        g.setColour(YEL);
        g.setFont(sfont(12.0f, true));
        g.drawFittedText("LANE\n" + juce::String(INST_SHORT[selT]) + " " + LOCK_SHORT[selT][lk], LANE_NAME_R.toNearestInt().reduced(6, 4),
                         juce::Justification::centredLeft, 2, 0.8f);
        const float base = proc.param(pi)->getValue();
        for (int i = 0; i < 16; ++i) {
            const int s = page * 16 + i;
            auto r = laneCell(i);
            g.setColour(s < p.lengthOf(selT) ? LANEBG : OFF);
            g.fillRect(r);
            if (p.s[selT][s].lk[lk]) {
                g.setColour(YEL);
                g.fillRect(r.withTrimmedTop(r.getHeight() * (1.0f - lockValue(p.s[selT][s].lk[lk]))));
            }
        }
        g.setColour(CY.withAlpha(0.6f));
        g.fillRect(GRID_X, LANE_Y + LANE_H * (1.0f - base) - 0.5f, 16 * CELL, 1.0f);
    }
    {   /* below: the pattern */
        g.setColour(DIMT);
        g.setFont(sfont(12.5f, true));
        g.drawText("PATTERN", juce::Rectangle<float>(NAME_X, BOT_Y, 140.0f, 30.0f), juce::Justification::centredLeft);
        button(COPY_R, "COPY", false, 12.0f);
        button(PASTE_R, "PASTE", false, 12.0f);
        button(CLEAR_R, "CLEAR", false, 12.0f);
        {
            const int st = juce::jlimit(0, NINST - 1, proc.selInst.load());
            const auto sn = proc.sampleName(st);
            button(SAMPLE_R, sn.isEmpty() ? juce::String("SAMPLE ") + INST_SHORT[st] : juce::String(INST_SHORT[st]) + ": " + sn, sn.isNotEmpty(), 12.0f);
        }
        g.setColour(DIMT);
        g.setFont(sfont(11.5f, true));
        g.drawFittedText("click a step: on / off   right click: hold it   ctrl: accent   shift: Color   alt-drag: micro",
                         juce::Rectangle<float>(GRID_X + 500.0f, BOT_Y, 16 * CELL - 500.0f, 30.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.8f);
    }
    g.setColour(DIMT);
    g.setFont(sfont(12.5f, true));
    if (lockS >= 0 || insS >= 0) {   /* the STEP panel: the held step, else the one just set */
        const int it = lockS >= 0 ? lockT : insT, is = lockS >= 0 ? lockS : insS;
        const Step &st = p.s[it][is];
        g.drawText("STEP " + juce::String(is + 1) + "  " + INST_SHORT[it] + (lockS >= 0 ? "   held: the strip locks it - drag a field, ESC lets go" : "   drag a field up/down - right click: hold it for locks - ESC"),
                   juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f), juce::Justification::centredLeft);
        for (int f = 0; f < 4; ++f) {
            auto r = fieldR(f);
            g.setColour(LINE);
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(DIMT);
            g.setFont(sfont(10.0f, true));
            g.drawText(FIELD[f], r.reduced(6.0f, 3.0f), juce::Justification::topLeft);
            g.setColour(TXT);
            g.setFont(sfont(15.0f, true));
            g.drawFittedText(fieldText(st, f), r.reduced(6, 3).toNearestInt(), juce::Justification::bottomRight, 1, 0.7f);
        }
        juce::String ls;
        for (int k = 0; k < nKnobs(it); ++k)
            if (st.lk[k]) ls << LOCK_SHORT[it][k] << " " << valueText(LOCK_PARAM[it][k], lockValue(st.lk[k])) << "   ";
        g.setColour(YEL);
        g.setFont(sfont(11.0f, true));
        g.drawFittedText(ls.isEmpty() ? juce::String("no locks: drag a knob of the strip") : "LOCKS  " + ls,
                         juce::Rectangle<int>((int)KNOB_X, (int)RIGHT_Y + 70, 600, 16), juce::Justification::centredLeft, 1, 0.7f);
    } else {
        g.drawText("STEP   (right click a step: hold it - the strip locks it)", juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f),
                   juce::Justification::centredLeft);
    }
    if (nKnobs(selT) > NSTRIP) {   /* MORE: the selected track's knobs past the strip */
        const int t = selT;
        g.setColour(DIMT);
        g.setFont(sfont(12.5f, true));
        g.drawText("MORE " + juce::String(INST_SHORT[t]), juce::Rectangle<float>(KNOB_X, BOT_Y, 84.0f, 30.0f), juce::Justification::centredLeft);
        for (int k = NSTRIP; k < nKnobs(t); ++k) {
            auto r = moreR(k - NSTRIP);
            const bool held = t == lockT && lockS >= 0, locked = held && p.s[t][lockS].lk[k] != 0;
            const float v = knobValue(t, k);
            g.setColour(held ? HELD : LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(locked ? YEL.withAlpha(0.6f) : CY.withAlpha(0.5f));
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * v), 3.0f);
            g.setColour(k == laneK ? YEL : TXT);
            g.setFont(sfont(11.5f, true));
            g.drawFittedText(LOCK_SHORT[t][k], r.toNearestInt().reduced(4, 0), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour(TXT);
            g.drawFittedText(valueText(LOCK_PARAM[t][k], v), r.reduced(4.0f, 0.0f).withTrimmedLeft(30.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
        }
    }
}

/* ------------------------------------------------------------------------------------------- the fields */
int Studio::fieldGet(const Step &s, int f) const
{
    switch (f) {
    case 0: return (s.f & S_ACC) ? 1 : 0;
    case 1: return (s.f & S_COL) ? 1 : 0;
    case 2: return s.rep;
    default: return s.shift;
    }
}

juce::String Studio::fieldText(const Step &s, int f) const
{
    const int v = fieldGet(s, f);
    switch (f) {
    case 0:
    case 1: return v ? "ON" : "OFF";
    case 2: return v > 1 ? "x" + juce::String(v) : juce::String("OFF");
    default: return (v > 0 ? "+" : "") + juce::String(v) + "%";
    }
}

/* ------------------------------------------------------------------------------------------- the mouse */
Studio::Where Studio::at(juce::Point<float> q) const
{
    for (int pg = 0; pg < 4; ++pg) if (pageR(pg).contains(q)) return {H_PAGE, -1, pg};
    for (int b = 0; b < NBANK; ++b) if (bankR(b).contains(q)) return {H_BANK, -1, b};
    for (int i = 0; i < 16; ++i) if (tileR(i).contains(q)) return {H_TILE, -1, i};
    if (SWING_R.contains(q)) return {H_SWING, -1, -1};
    if (TEMPO_R.contains(q)) return {H_TEMPO, -1, -1};
    if (COPY_R.contains(q)) return {H_COPY, -1, -1};
    if (PASTE_R.contains(q)) return {H_PASTE, -1, -1};
    if (CLEAR_R.contains(q)) return {H_CLEAR, -1, -1};
    if (SAMPLE_R.contains(q)) return {H_SAMPLE, -1, -1};
    if (LANE_NAME_R.contains(q)) return {H_LANE_NAME, -1, -1};
    if (q.y >= LANE_Y && q.y < LANE_Y + LANE_H && q.x >= GRID_X && q.x < GRID_X + 16 * CELL) return {H_LANE, -1, (int)((q.x - GRID_X) / CELL)};
    if (lockS >= 0 || insS >= 0) for (int f = 0; f < 4; ++f) if (fieldR(f).contains(q)) return {H_FIELD, -1, f};
    const int selT = proc.selInst.load();
    for (int k = NSTRIP; k < nKnobs(selT); ++k) if (moreR(k - NSTRIP).contains(q)) return {H_MORE, selT, k};
    for (int t = 0; t < NINST; ++t) if (padR(t, (float)getHeight() / scale()).contains(q)) return {H_PAD, t, -1};
    for (int t = 0; t < NINST; ++t) {
        const float y = TOP + (float)t * ROW;
        if (q.y < y || q.y >= y + ROW) continue;
        if (q.x < METER_X && q.y >= y + 28.0f) return {H_SAMPLE, t, -1};   /* (the row's SAMPLE key) */
        if (q.x < METER_X) return {H_NAME, t, -1};
        if (q.x >= MUTE_X && q.x < MUTE_X + 26.0f) return {H_MUTE, t, -1};
        if (q.x >= SOLO_X && q.x < SOLO_X + 26.0f) return {H_SOLO, t, -1};
        for (int k = 0; k < juce::jmin(NSTRIP, nKnobs(t)); ++k) if (knobR(t, k).contains(q)) return {H_KNOB, t, k};
        if (std::fabs(q.x - lenX(snap.lengthOf(t), page)) < 5.0f) return {H_LEN, t, -1};
        if (q.x >= GRID_X && q.x < GRID_X + 16 * CELL) return {H_STEP, t, juce::jlimit(0, 15, (int)((q.x - GRID_X) / CELL))};
    }
    return {};
}

void Studio::mouseDown(const juce::MouseEvent &e)
{
    grabKeyboardFocus();
    const auto q = sheet(e.position);
    drag = at(q);
    downPos = q;
    dragStart = q.y;
    moved = false;
    const int t = drag.track;
    if (e.mods.isPopupMenu() && (drag.what == H_TEMPO || drag.what == H_SWING)) {   /* the host's menu (MIDI learn) */
        hostMenu(*this, drag.what == H_TEMPO ? proc.param(P_TEMPO) : proc.param(P_SWING));
        drag = {};
        return;
    }
    switch (drag.what) {
    case H_PAGE: page = drag.idx; break;
    case H_BANK: bank = drag.idx; tick = 0; timerCallback(); break;
    case H_TILE: {
        auto *par = proc.param(P_PATTERN);
        swtd::gestureBegin(par);
        par->setValueNotifyingHost(valueOf(P_PATTERN, bank * 16 + drag.idx));
        swtd::gestureEnd(par);
        lockT = lockS = -1;
        snap = proc.patternCopy(shown());
        break;
    }
    case H_SWING: dragVal = proc.param(P_SWING)->getValue(); swtd::gestureBegin(proc.param(P_SWING)); break;
    case H_TEMPO:
        dragVal = proc.param(P_TEMPO)->getValue();
        grip.take(proc.param(P_TEMPO));
        if (e.getNumberOfClicks() > 1) proc.param(P_TEMPO)->setValueNotifyingHost((120.0f - 30.0f) / 270.0f);
        break;
    case H_NAME:
        if (e.mods.isPopupMenu()) trackMenu(t);
        else { proc.selInst.store(t); proc.pad(t, 0.85f, false, false); }
        break;
    case H_MUTE: proc.muteMask = proc.muteMask.load() ^ (1u << t); break;
    case H_SOLO: proc.soloMask = proc.soloMask.load() ^ (1u << t); break;
    case H_LANE_NAME: {
        const int n = juce::jmax(1, nKnobs(proc.selInst.load()));
        laneK = (juce::jmin(laneK, n - 1) + 1) % n;
        break;
    }
    case H_LANE: lanePaint(q, e.mods.isPopupMenu() || e.mods.isAltDown()); break;
    case H_PAD: {
        const auto r = padR(t, (float)getHeight() / scale());
        proc.pad(t, juce::jlimit(0.2f, 1.0f, 1.2f - (q.y - r.getY()) / r.getHeight()), false, false);
        proc.selInst.store(t);
        break;
    }
    case H_FIELD: dragVal = (float)(lockS >= 0 ? fieldGet(snap.s[lockT][lockS], drag.idx) : fieldGet(snap.s[insT][insS], drag.idx)); break;
    case H_COPY: clip = snap; clipOk = true; break;
    case H_PASTE: if (clipOk) { const Pattern c = clip; edit([&](Pattern &pt) { pt = c; }); } break;
    case H_SAMPLE: sampleMenu(juce::jlimit(0, NINST - 1, drag.track >= 0 ? drag.track : proc.selInst.load())); break;
    case H_CLEAR:
        edit([&](Pattern &pt) { const auto nm = juce::String::fromUTF8(pt.name); pt.clear(); nm.copyToUTF8(pt.name, sizeof(pt.name)); });
        lockT = lockS = -1;
        break;
    case H_KNOB:
    case H_MORE: {
        const int k = drag.idx;
        if (e.mods.isPopupMenu()) { laneK = k; proc.selInst.store(t); drag = {}; break; }   /* right click: into the lane */
        dragStart = q.x;
        dragVal = knobValue(t, k);
        if (!(t == lockT && lockS >= 0)) swtd::gestureBegin(proc.param(LOCK_PARAM[t][k]));
        break;
    }
    case H_STEP: {
        const int s = page * 16 + drag.idx;
        if (e.mods.isPopupMenu()) {   /* hold the step (again: let go) */
            const bool same = lockT == t && lockS == s;
            lockT = same ? -1 : t;
            lockS = same ? -1 : s;
            if (!same) proc.selInst.store(t);
            drag = {};
            break;
        }
        if (e.mods.isAltDown()) { dragStart = q.x; dragVal = snap.s[t][s].shift; break; }
        const bool acc = e.mods.isCommandDown() || e.mods.isCtrlDown(), col = e.mods.isShiftDown() && hasColor(t);
        /* a plain click starts a paint: swiping sideways sets every step passed like this one became */
        paintLast = (acc || col) ? -1 : s;
        paintOn = !(snap.s[t][s].f & S_ON);
        edit([&](Pattern &pt) {
            Step &st = pt.s[t][s];
            if (acc) { st.f |= S_ON; st.f = (uint8_t)(st.f ^ S_ACC); }
            else if (col) { st.f |= S_ON; st.f = (uint8_t)(st.f ^ S_COL); }
            else if (st.f & S_ON) st.f = (uint8_t)(st.f & ~S_ON);   /* off: its locks wait for it (CLEAR wipes them) */
            else st.f |= S_ON;
        });
        if (snap.s[t][s].f & S_ON) { insT = t; insS = s; }
        else if (insT == t && insS == s) insT = insS = -1;
        if (lockT == t && lockS == s && !(snap.s[t][s].f & S_ON)) lockT = lockS = -1;
        break;
    }
    default:
        break;
    }
    repaint();
}

void Studio::mouseDrag(const juce::MouseEvent &e)
{
    const auto q = sheet(e.position);
    if (q.getDistanceFrom(downPos) > 3.0f) moved = true;
    const int t = drag.track;
    switch (drag.what) {
    case H_LANE: lanePaint(q, e.mods.isPopupMenu() || e.mods.isAltDown()); break;
    case H_SWING: proc.param(P_SWING)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, dragVal + (q.x - downPos.x) / SWING_R.getWidth())); break;
    case H_TEMPO:   /* up/down: 1 BPM every 3 pixels (Alt: a tenth) */
        proc.param(P_TEMPO)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, dragVal + (downPos.y - q.y) / 3.0f / 270.0f * (e.mods.isAltDown() ? 0.1f : 1.0f)));
        break;
    case H_FIELD: {
        const int f = drag.idx, ts = lockS >= 0 ? lockT : insT, ss = lockS >= 0 ? lockS : insS;
        if (ss < 0) break;
        const int v = (int)std::lround(dragVal + (dragStart - q.y) / (f == 3 ? 2.0f : 12.0f));
        edit([&](Pattern &pt) {
            Step &st = pt.s[ts][ss];
            st.f |= S_ON;
            if (f == 0) st.f = (uint8_t)(v > 0 ? (st.f | S_ACC) : (st.f & ~S_ACC));
            else if (f == 1) st.f = (uint8_t)(v > 0 && hasColor(ts) ? (st.f | S_COL) : (st.f & ~S_COL));
            else if (f == 2) st.rep = (uint8_t)juce::jlimit(1, 4, v);
            else st.shift = (int8_t)juce::jlimit(-50, 50, v);
        });
        break;
    }
    case H_LEN: {
        const int len = juce::jlimit(1, MAXSTEP, page * 16 + (int)std::lround((q.x - GRID_X) / CELL));
        if (len != snap.lengthOf(t)) edit([&](Pattern &pt) { if (pt.poly) pt.trackLen[t] = (uint8_t)len; else pt.length = (uint8_t)len; });
        break;
    }
    case H_KNOB:
    case H_MORE:
        knobSet(t, drag.idx, dragVal + (q.x - dragStart) / KNOB_W * (e.mods.isAltDown() ? 0.2f : 1.0f));
        break;
    case H_STEP: {
        if (!e.mods.isAltDown()) {
            if (paintLast < 0) break;
            const int to = page * 16 + juce::jlimit(0, 15, (int)std::floor((q.x - GRID_X) / CELL));
            if (to == paintLast) break;
            const int a = juce::jmin(to, paintLast), b = juce::jmax(to, paintLast);   /* a fast swipe skips no step */
            edit([&](Pattern &pt) {
                for (int i = a; i <= b; ++i) {
                    Step &st = pt.s[t][i];
                    if (paintOn) st.f |= S_ON;
                    else if (st.f & S_ON) st.f = (uint8_t)(st.f & ~S_ON);
                }
            });
            paintLast = to;
            break;
        }
        const int s = page * 16 + drag.idx;
        const int m = juce::jlimit(-50, 50, (int)std::lround(dragVal + (q.x - dragStart) / CELL * 100.0f));
        edit([&](Pattern &pt) { pt.s[t][s].shift = (int8_t)m; });
        break;
    }
    default: return;
    }
    repaint();
}

void Studio::mouseUp(const juce::MouseEvent &)
{
    grip.letGo();
    paintLast = -1;
    if (drag.what == H_SWING) swtd::gestureEnd(proc.param(P_SWING));
    if (drag.what == H_KNOB || drag.what == H_MORE) {
        const int t = drag.track, k = drag.idx, p = LOCK_PARAM[t][k];
        if (!moved && stepped(p))   /* a switch clicked: its next position */
            knobSet(t, k, valueOf(p, (stepOf(p, knobValue(t, k)) + 1) % PARAMS[p].steps));
        if (!(t == lockT && lockS >= 0)) swtd::gestureEnd(proc.param(p));
    }
    drag = {};
    repaint();
}

void Studio::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(sheet(e.position));
    if (w.what != H_KNOB && w.what != H_MORE) return;
    const int t = w.track, k = w.idx;
    if (t == lockT && lockS >= 0) {   /* the lock off: the knob again */
        const int s = lockS;
        edit([&](Pattern &pt) { pt.s[t][s].lk[k] = 0; });
    } else {
        auto *p = proc.param(LOCK_PARAM[t][k]);
        swtd::gestureBegin(p);
        p->setValueNotifyingHost(PARAMS[LOCK_PARAM[t][k]].def);
        swtd::gestureEnd(p);
    }
}

void Studio::lanePaint(juce::Point<float> q, bool erase)
{
    const int t = proc.selInst.load(), i = juce::jlimit(0, 15, (int)((q.x - GRID_X) / CELL)), s = page * 16 + i;
    const int k = juce::jmin(laneK, nKnobs(t) - 1), p = LOCK_PARAM[t][k];
    if (!erase && !(snap.s[t][s].f & S_ON)) return;   /* (locks ride on hits) */
    float v = juce::jlimit(0.0f, 1.0f, 1.0f - (q.y - LANE_Y) / LANE_H);
    if (stepped(p)) v = valueOf(p, stepOf(p, v));
    const uint8_t b = erase ? 0 : lockByte(v);
    if (snap.s[t][s].lk[k] != b) edit([&](Pattern &pt) { pt.s[t][s].lk[k] = b; });
}

void Studio::trackMenu(int t)
{
    juce::PopupMenu m, len;
    for (int l : {4, 8, 12, 16, 24, 32, 48, 64})
        len.addItem(100 + l, juce::String(l) + " steps", true, snap.lengthOf(t) == l);
    m.addSectionHeader(juce::String::fromUTF8(INST_NAME[t]));
    m.addSubMenu(snap.poly ? "Length (this track)" : "Length (the pattern)", len);
    m.addItem(1, "Clear the track's locks");
    m.addItem(2, "Clear the track");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, t](int r) {
        if (r >= 100) edit([&](Pattern &pt) { if (pt.poly) pt.trackLen[t] = (uint8_t)(r - 100); else pt.length = (uint8_t)(r - 100); });
        else if (r == 1) edit([&](Pattern &pt) { for (auto &st : pt.s[t]) for (auto &v : st.lk) v = 0; });
        else if (r == 2) { edit([&](Pattern &pt) { for (auto &st : pt.s[t]) st = Step(); }); if (lockT == t) lockT = lockS = -1; }
    });
}

bool Studio::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::escapeKey && (lockS >= 0 || insS >= 0)) {
        if (lockS >= 0) lockT = lockS = -1; else insT = insS = -1;
        repaint();
        return true;
    }
    return onKey ? onKey(k) : false;
}
} // namespace dfui

/* SAMPLE: load a sound file of yours for a drum (WAV, AIFF, FLAC, MP3, OGG), or back to its circuit */
void dfui::Studio::sampleMenu(int t)
{
    auto load = [this, t] {
        chooser = std::make_unique<juce::FileChooser>(juce::String("A sample for ") + df::INST_SHORT[t],
                                                      juce::File::getSpecialLocation(juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        juce::Component::SafePointer<dfui::Studio> self(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self, t](const juce::FileChooser &c) {
            if (self == nullptr)
                return;
            auto f = c.getResult();
            if (f.existsAsFile())
                self->proc.loadSample(t, f);
            self->repaint();
        });
    };
    if (proc.sampleName(t).isEmpty()) {
        load();
        return;
    }
    juce::PopupMenu m;
    m.addSectionHeader(juce::String(df::INST_SHORT[t]) + ": " + proc.sampleName(t));
    m.addItem(1, "Load another sample ...");
    m.addItem(2, "Back to the analog circuit");
    juce::Component::SafePointer<dfui::Studio> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, t, load](int r) {
        if (self == nullptr)
            return;
        if (r == 1)
            load();
        else if (r == 2) {
            self->proc.clearSample(t);
            self->repaint();
        }
    });
}
