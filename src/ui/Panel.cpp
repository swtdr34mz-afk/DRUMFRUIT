/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DRUMFRUIT INSECT) */
#include "Panel.h"
#include "Render.h"
#include "BinaryData.h"
#include <cmath>

using namespace df;

namespace dfui
{
juce::Font font(float size, bool bold)
{
    static juce::Typeface::Ptr semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
    static juce::Typeface::Ptr bld = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
    return juce::Font(juce::FontOptions(bold ? bld : semi).withHeight(size));
}

namespace
{
const juce::Colour INK(0xff38393b);          /* the print */
const juce::Colour INK_LIGHT(0xff6a6b6d);
const juce::Colour BLUE(0xff3f8fd8);         /* the shift functions */
const juce::Colour HEADER(0xffcfcdc7);       /* the grey bars over the instruments */
const juce::Colour ORANGE(0xffee6a1f);
const juce::Colour RED(0xffff3b4e), GREEN(0xff35e08a), WHITE_LIT(0xffeef4ff), PURPLE(0xffa86cff), PINK(0xffff6f7d);
constexpr float KNOB_ARC = 2.618f;           /* +-150 degrees */

float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = false, float w = 160.0f)
{
    g.setColour(c);
    g.setFont(font(size, bold));
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f, cy - size, w, size * 2.0f), juce::Justification::centred, false);
}
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component
{
    DrumfruitProcessor &proc;
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    KnobStyle style;
    uint32_t seed;
    float value = 0.0f, dragStart = 0.0f;
    int dragY = 0;
    bool endless;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;

    Knob(DrumfruitProcessor &p, int paramIndex, float cx, float cy, float dia, KnobStyle st, uint32_t sd, bool endlessTurns = false)
        : proc(p), param(p.param(paramIndex)), d(dia), style(st), seed(sd), endless(endlessTurns)
    {
        float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        attach(param);
    }
    void attach(juce::RangedAudioParameter *p)
    {
        param = p;
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    float angle() const
    {
        /* the endless encoders: three turns over the range; the others: +-150 degrees */
        return endless ? value * 6.2831853f * 3.0f : (value * 2.0f - 1.0f) * KNOB_ARC;
    }
    void paint(juce::Graphics &g) override
    {
        float sc = physScale(g);
        float a = angle();
        if (cache.isNull() || std::fabs(a - cacheAngle) > 0.004f || std::fabs(sc - cacheScale) > 0.01f) {
            cache = renderKnob(d, style, seed, sc, a);
            cacheAngle = a;
            cacheScale = sc;
        }
        float m = shadowMargin(d);
        auto r = juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m)
                     .withCentre(getLocalBounds().toFloat().getCentre());
        g.drawImage(cache, r);
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return c.getDistanceFrom({(float)x, (float)y}) < d * 0.55f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            /* the host's own menu for this parameter (MIDI learn, automation, ...): never a change of value */
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(param))
                        menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        att->beginGesture();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float range = e.mods.isShiftDown() ? 900.0f : 220.0f;
        float v = juce::jlimit(0.0f, 1.0f, dragStart + (float)(dragY - e.getScreenY()) / range);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->endGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        float v = juce::jlimit(0.0f, 1.0f, value + w.deltaY * 0.05f);
        att->setValueAsCompleteGesture(param->convertFrom0to1(v));
    }
};

/* ====================================================================================== Buttons === */
struct Panel::Btn : juce::Component
{
    juce::String label, label2;
    bool round, dark;
    float w, h;
    uint32_t seed;
    juce::Colour ring, textColour;
    std::function<float()> lit;
    std::function<juce::Colour()> litColour;
    std::function<void()> onDown, onUp;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f;
    juce::Colour cacheColour;
    float litNow = 0.0f;
    int icon = 0;                 /* 1 record, 2 stop, 3 play/pause */

    Btn(float cx, float cy, float bw, float bh, juce::String l, uint32_t sd, bool isRound = false, bool isDark = false,
        juce::Colour ringColour = juce::Colours::transparentBlack)
        : label(std::move(l)), round(isRound), dark(isDark), w(bw), h(bh), seed(sd), ring(ringColour)
    {
        textColour = dark ? juce::Colour(0xffe9e6df) : INK;
        if (label.contains("\n")) {
            label2 = label.fromFirstOccurrenceOf("\n", false, false);
            label = label.upToFirstOccurrenceOf("\n", false, false);
        }
        float m = round ? shadowMargin(w) + w * 0.35f : shadowMargin(h) + h * 0.35f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        float sc = physScale(g);
        float l = std::round(litNow * 20.0f) / 20.0f;
        juce::Colour c = litColour ? litColour() : RED;
        if (cache.isNull() || l != cacheLit || std::fabs(sc - cacheScale) > 0.01f || c != cacheColour) {
            cache = round ? renderRoundButton(w, seed, sc, ring, c, l, dark) : renderRectButton(w, h, seed, sc, c, l, dark);
            cacheLit = l;
            cacheScale = sc;
            cacheColour = c;
        }
        auto ctr = getLocalBounds().toFloat().getCentre();
        float iw = (float)cache.getWidth() / sc, ih = (float)cache.getHeight() / sc;
        g.drawImage(cache, juce::Rectangle<float>(iw, ih).withCentre(ctr));
        if (icon) {
            /* the transport's symbols, printed */
            g.setColour(juce::Colour(0xff2a2626).withAlpha(0.75f));
            if (icon == 1)
                g.fillEllipse(juce::Rectangle<float>(13.0f, 13.0f).withCentre(ctr));
            else if (icon == 2)
                g.fillRect(juce::Rectangle<float>(12.0f, 12.0f).withCentre(ctr));
            else {
                g.fillRect(juce::Rectangle<float>(ctr.x - 11.0f, ctr.y - 6.5f, 2.6f, 13.0f));
                g.fillRect(juce::Rectangle<float>(ctr.x - 6.8f, ctr.y - 6.5f, 2.6f, 13.0f));
                g.drawLine(ctr.x - 0.5f, ctr.y + 7.0f, ctr.x + 2.5f, ctr.y - 7.0f, 1.2f);
                juce::Path tri;
                tri.addTriangle(ctr.x + 4.5f, ctr.y - 6.5f, ctr.x + 4.5f, ctr.y + 6.5f, ctr.x + 12.5f, ctr.y);
                g.fillPath(tri);
            }
        }
        if (label.isNotEmpty()) {
            /* the legend printed on the rubber, a little worn */
            juce::Colour tc = l > 0.3f ? juce::Colour(0xff2a2626).withAlpha(0.8f) : textColour.withAlpha(0.88f);
            float sz = label2.isNotEmpty() ? 9.5f : 10.5f;
            if (label2.isNotEmpty()) {
                text(g, label, ctr.x, ctr.y - 6.5f, sz, tc, true, w);
                g.setColour(tc.withAlpha(0.6f));
                g.drawLine(ctr.x - 7.0f, ctr.y, ctr.x + 7.0f, ctr.y, 0.8f);
                text(g, label2, ctr.x, ctr.y + 7.0f, sz, tc, true, w);
            } else
                text(g, label, ctr.x, ctr.y, sz, tc, true, w);
        }
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.55f && std::fabs((float)y - c.y) < h * 0.55f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onDown)
            onDown();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onUp)
            onUp();
    }
    void update()
    {
        float l = lit ? lit() : 0.0f;
        if (std::fabs(l - litNow) > 0.02f) {
            litNow = l;
            repaint();
        }
    }
};

/* ========================================================================================= Pads === */
struct Panel::Pad : juce::Component
{
    juce::String name;
    float w, h;
    uint32_t seed;
    float glow = 0.0f;
    juce::Image cache;
    float cacheGlow = -1.0f, cacheScale = 0.0f;
    std::function<void()> onHit;

    Pad(float cx, float cy, float pw, float ph, juce::String n, uint32_t sd) : name(std::move(n)), w(pw), h(ph), seed(sd)
    {
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - 6.0f, cy - h * 0.5f - 6.0f, w + 12.0f, h + 12.0f).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        float sc = physScale(g);
        float q = std::round(glow * 12.0f) / 12.0f;
        if (cache.isNull() || q != cacheGlow || std::fabs(sc - cacheScale) > 0.01f) {
            cache = renderPad(w, h, seed, sc, q);
            cacheGlow = q;
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre();
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / sc, (float)cache.getHeight() / sc).withCentre(ctr));
        /* the name on its white tab at the pad's foot */
        auto tab = juce::Rectangle<float>(w * 0.62f, 12.0f).withCentre({ctr.x, ctr.y + h * 0.5f - 9.0f});
        g.setColour(juce::Colour(0xffe9ebee).withAlpha(0.92f));
        g.fillRoundedRectangle(tab, 2.5f);
        text(g, name, tab.getCentreX(), tab.getCentreY(), 8.5f, juce::Colour(0xff202124), true, tab.getWidth());
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onHit)
            onHit();
    }
    void setGlow(float v)
    {
        if (std::fabs(v - glow) > 0.04f) {
            glow = v;
            repaint();
        }
    }
};

/* ========================================================================================== LEDs === */
struct Panel::Led : juce::Component
{
    juce::Colour colour;
    std::function<bool()> on;
    bool state = false;
    Led(float cx, float cy, juce::Colour c) : colour(c) { setBounds((int)(cx - 9), (int)(cy - 9), 18, 18); }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        /* the LED's window: a small square, dark when off */
        auto r = juce::Rectangle<float>(9.0f, 6.0f).withCentre(c);
        if (state) {
            g.setColour(colour.withAlpha(0.10f));
            g.fillEllipse(r.expanded(3.0f, 3.0f));
            g.setColour(colour);
            g.fillRoundedRectangle(r, 1.5f);
            g.setColour(juce::Colours::white.withAlpha(0.55f));
            g.fillRoundedRectangle(r.reduced(2.0f, 1.8f), 1.0f);
        } else {
            g.setColour(juce::Colour(0xff4a4c50));
            g.fillRoundedRectangle(r, 1.5f);
            g.setColour(juce::Colours::white.withAlpha(0.12f));
            g.drawLine(r.getX() + 1.0f, r.getY() + 1.0f, r.getRight() - 1.0f, r.getY() + 1.0f, 0.6f);
        }
    }
    void update()
    {
        bool s = on && on();
        if (s != state) {
            state = s;
            repaint();
        }
    }
};

/* ======================================================================================= Display === */
struct Panel::Display : juce::Component
{
    DrumfruitProcessor &proc;
    juce::String shown;
    juce::Image glass;
    float glassScale = 0.0f;
    explicit Display(DrumfruitProcessor &p) : proc(p) { setBounds(72, 25, 551, 134); }
    static void segments(juce::Graphics &g, juce::Rectangle<float> r, int digit, juce::Colour on, juce::Colour off)
    {
        /* seven segments: a b c d e f g */
        static const uint8_t SEG[11] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x40};
        uint8_t m = digit < 0 ? 0 : SEG[digit];
        float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), t = w * 0.16f, sk = w * 0.12f;
        auto seg = [&](int i, float x0, float y0, float x1, float y1) {
            juce::Path p;
            bool hor = std::fabs(y1 - y0) < 0.5f;
            float hx = hor ? t * 0.5f : 0.0f, hy = hor ? 0.0f : t * 0.5f;
            float s0 = sk * (1.0f - (y0 - y) / h), s1 = sk * (1.0f - (y1 - y) / h);
            if (hor) {
                p.startNewSubPath(x0 + s0 + hx, y0);
                p.lineTo(x0 + s0 + t, y0 - t * 0.5f);
                p.lineTo(x1 + s1 - t, y1 - t * 0.5f);
                p.lineTo(x1 + s1 - hx, y1);
                p.lineTo(x1 + s1 - t, y1 + t * 0.5f);
                p.lineTo(x0 + s0 + t, y0 + t * 0.5f);
            } else {
                p.startNewSubPath(x0 + s0, y0 + hy);
                p.lineTo(x0 + s0 + t * 0.5f, y0 + t);
                p.lineTo(x1 + s1 + t * 0.5f, y1 - t);
                p.lineTo(x1 + s1, y1 - hy);
                p.lineTo(x1 + s1 - t * 0.5f, y1 - t);
                p.lineTo(x0 + s0 - t * 0.5f, y0 + t);
            }
            p.closeSubPath();
            bool lit = (m >> i) & 1;
            g.setColour(lit ? on : off);
            g.fillPath(p);
            if (lit) {
                g.setColour(on.withAlpha(0.18f));
                g.strokePath(p, juce::PathStrokeType(t * 0.9f));
            }
        };
        float mid = y + h * 0.5f;
        seg(0, x, y, x + w, y);
        seg(1, x + w, y, x + w, mid);
        seg(2, x + w, mid, x + w, y + h);
        seg(3, x, y + h, x + w, y + h);
        seg(4, x, mid, x, y + h);
        seg(5, x, y, x, mid);
        seg(6, x, mid, x + w, mid);
    }
    void paint(juce::Graphics &g) override
    {
        auto on = juce::Colour(0xffff3a2e), off = juce::Colour(0xff2a1210);
        int v = shown.getIntValue();
        int dg[3] = {v / 100 % 10, v / 10 % 10, v % 10};
        if (v < 100)
            dg[0] = -1;
        for (int i = 0; i < 3; i++)
            segments(g, juce::Rectangle<float>(44.0f + (float)i * 33.0f, 57.0f, 22.0f, 42.0f), dg[i], on, off);
        /* the glass over it all: the lamp's reflection, a smudge */
        float sc = physScale(g);
        if (glass.isNull() || std::fabs(sc - glassScale) > 0.01f) {
            glass = renderGlass((float)getWidth(), (float)getHeight(), sc, 4242u);
            glassScale = sc;
        }
        g.drawImage(glass, getLocalBounds().toFloat());
    }
    void update()
    {
        juce::String s = juce::String((int)std::lround(bpmOf(proc.param(P_TEMPO)->getValue())));
        if (s != shown) {
            shown = s;
            repaint();
        }
    }
};

/* ========================================================================================= Panel === */
Panel::Panel(DrumfruitProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    poll();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); }

int Panel::padInstrument(int pad) const
{
    switch (pad) {
    case 0: return I_KICK;
    case 1: return I_SN1;
    case 2: return I_SN2;
    case 3: return proc.tomType.load() ? I_TOML : I_TOMH;
    case 4: return proc.cymType.load() ? I_COW : I_CYM;
    case 5: return I_CH;
    case 6: return I_OH;
    default: return I_FM;
    }
}

void Panel::padPressed(int pad)
{
    int inst = padInstrument(pad);
    if (shiftHeld) {
        proc.selInst = inst;          /* (Shift + pad: select it without playing it) */
        return;
    }
    proc.selInst = inst;
    bool acc = proc.uiMode.load() == DrumfruitProcessor::M_ACCNT;
    proc.pad(inst, 1.0f, acc, colorHeld && hasColor(inst));
}

void Panel::stepPressed(int i)
{
    int mode = proc.uiMode.load();
    auto *pp = proc.param(P_PATTERN);
    int pat = stepOf(P_PATTERN, pp->getValue());
    auto setPattern = [&](int n) {
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->convertTo0to1((float)juce::jlimit(0, NPATTERN - 1, n)));
        pp->endChangeGesture();
    };
    if (mode == DrumfruitProcessor::M_BANK) {
        if (i < 4)
            setPattern(i * 16 + pat % 16);
        return;
    }
    if (mode == DrumfruitProcessor::M_PTRN || mode == DrumfruitProcessor::M_SONG) {
        setPattern(pat / 16 * 16 + i);
        return;
    }
    /* STEP and ACCNT: the selected instrument's track */
    Pattern p = proc.patternCopy(pat);
    int s = proc.page.load() * 16 + i;
    if (s >= MAXSTEP)
        return;
    Step &st = p.s[proc.selInst.load()][s];
    if (mode == DrumfruitProcessor::M_ACCNT) {
        if (st.f & S_ON)
            st.f ^= S_ACC;
        else
            st.f = S_ON | S_ACC;
    } else if (colorHeld && hasColor(proc.selInst.load())) {
        if (st.f & S_ON)
            st.f ^= S_COL;
        else
            st.f = S_ON | S_COL;
    } else
        st.f = (st.f & S_ON) ? 0 : S_ON;
    proc.setPattern(pat, p);
}

float Panel::stepLit(int i) const
{
    int mode = proc.uiMode.load();
    int pat = stepOf(P_PATTERN, proc.param(P_PATTERN)->getValue());
    if (mode == DrumfruitProcessor::M_BANK)
        return i == pat / 16 ? 1.0f : 0.0f;
    if (mode == DrumfruitProcessor::M_PTRN || mode == DrumfruitProcessor::M_SONG)
        return i == pat % 16 ? 1.0f : 0.0f;
    int s = proc.page.load() * 16 + i;
    int now = proc.stepNow.load();
    if (now == s)
        return 1.0f;
    Pattern p = proc.patternCopy(pat);
    const Step &st = p.s[proc.selInst.load()][s];
    if (!(st.f & S_ON) || s >= p.length)
        return 0.0f;
    if (mode == DrumfruitProcessor::M_ACCNT)
        return (st.f & S_ACC) ? 0.9f : 0.25f;
    return 0.85f;
}

juce::Colour Panel::stepColour(int i) const
{
    int mode = proc.uiMode.load();
    if (mode == DrumfruitProcessor::M_BANK || mode == DrumfruitProcessor::M_PTRN || mode == DrumfruitProcessor::M_SONG)
        return PINK;
    int s = proc.page.load() * 16 + i;
    if (proc.stepNow.load() == s)
        return RED;
    int pat = stepOf(P_PATTERN, proc.param(P_PATTERN)->getValue());
    Pattern p = proc.patternCopy(pat);
    const Step &st = p.s[proc.selInst.load()][s];
    if (st.f & S_COL)
        return ORANGE;
    if (st.f & S_ACC)
        return PURPLE;
    return WHITE_LIT;
}

void Panel::build()
{
    using M = DrumfruitProcessor;
    uint32_t sd = 1000;
    auto knob = [&](int param, float x, float y, float d = 46.0f, KnobStyle st = KS_WHITE, bool endless = false) {
        auto *k = add<Knob>(proc, param, x, y, d, st, sd++, endless);
        knobs.push_back(k);
        return k;
    };
    /* the instruments */
    knob(P_KICK_DECAY, 282, 468);
    knob(P_KICK_PITCH, 282, 572);
    knob(P_KICK_LEVEL, 282, 672);
    knob(P_SN1_DECAY, 401, 468);
    knob(P_SN1_TONE, 401, 572);
    knob(P_SN1_LEVEL, 401, 672);
    knob(P_SN2_DECAY, 521, 468);
    knob(P_SN2_TONE, 521, 572);
    knob(P_SN2_LEVEL, 521, 672);
    knob(P_TOM_PITCH, 641, 572);
    knob(P_TOM_LEVEL, 641, 672);
    knob(P_CYM_DECAY, 761, 572);
    cymLevel = knob(P_CYM_LEVEL, 761, 672);
    knob(P_FM_MOD, 882, 466);
    knob(P_FM_AMOUNT, 1002, 466);
    knob(P_FM_DECAY, 1122, 466);
    knob(P_HAT_TONE, 882, 576);
    knob(P_CH_LEVEL, 882, 672);
    knob(P_OH_DECAY, 1002, 576);
    knob(P_OH_LEVEL, 1002, 672);
    knob(P_FM_CAR, 1122, 576);
    knob(P_FM_LEVEL, 1122, 672);
    /* the output circuit */
    knob(P_DIST, 946, 98, 50.0f);
    knob(P_MASTER, 1107, 98, 54.0f, KS_BLACK_POINTER);
    /* the encoders: tempo, swing, random */
    knob(P_TEMPO, 157, 216, 50.0f, KS_ENCODER, true);
    knob(P_SWING, 598, 214, 46.0f, KS_ENCODER, true);
    knob(P_RANDOM, 777, 214, 46.0f, KS_ENCODER, true);

    /* the transport and the buttons above the steps */
    auto btn = [&](float x, float y, float w, float h, const juce::String &l, bool dark = false) {
        return add<Btn>(x, y, w, h, l, sd++, false, dark);
    };
    auto *rec = btn(287, 100, 56, 54, "");
    rec->icon = 1;
    rec->litColour = [] { return RED; };
    rec->lit = [] { return 0.55f; };
    auto *stop = btn(364, 100, 56, 54, "");
    stop->icon = 2;
    stop->litColour = [] { return WHITE_LIT; };
    stop->lit = [this] { return proc.internalPlaying() || proc.hostPlaying.load() ? 0.25f : 0.9f; };
    stop->onDown = [this] { proc.setInternalPlay(false); };
    auto *play = btn(446, 100, 64, 54, "");
    play->icon = 3;
    play->litColour = [] { return GREEN; };
    play->lit = [this] { return proc.internalPlaying() || proc.hostPlaying.load() ? 1.0f : 0.3f; };
    play->onDown = [this] { proc.setInternalPlay(!proc.internalPlaying()); };
    btn(549, 100, 56, 28, "Sync");
    btn(679, 85, 54, 28, "Erase");
    auto *prev = btn(761, 85, 54, 28, "<<");
    prev->onDown = [this] { proc.page = juce::jmax(0, proc.page.load() - 1); };
    auto *next = btn(835, 85, 54, 28, ">>");
    next->onDown = [this] { proc.page = juce::jmin(3, proc.page.load() + 1); };
    btn(679, 138, 54, 28, "Copy");
    btn(761, 138, 54, 28, "Save", true);
    btn(835, 138, 54, 28, "Last Step");
    auto *on = add<Btn>(1026.0f, 98.0f, 34.0f, 34.0f, "", sd++, true, false, ORANGE);
    on->litColour = [] { return juce::Colour(0xffff5a2a); };
    on->lit = [this] { return proc.param(P_DIST_ON)->getValue() >= 0.5f ? 0.9f : 0.0f; };
    on->onDown = [this] {
        auto *pp = proc.param(P_DIST_ON);
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->getValue() >= 0.5f ? 0.0f : 1.0f);
        pp->endChangeGesture();
    };
    /* rate / tap */
    btn(157, 316, 50, 32, "Tap\nTempo");
    /* the modes */
    struct ModeDef {
        const char *name;
        float x;
        int mode;
    };
    const ModeDef MODES[] = {{"Song", 253, M::M_SONG}, {"Bank", 311, M::M_BANK}, {"Ptrn", 369, M::M_PTRN}, {"Step", 430, M::M_STEP}, {"Accnt", 490, M::M_ACCNT}};
    for (auto &md : MODES) {
        auto *b = btn(md.x, 238, 46, 40, md.name);
        int mode = md.mode;
        b->litColour = [] { return PINK; };
        b->lit = [this, mode] { return proc.uiMode.load() == mode ? 0.85f : 0.0f; };
        b->onDown = [this, mode] { proc.uiMode = mode; };
    }
    /* current track (swing, random) */
    add<Btn>(681.0f, 214.0f, 22.0f, 22.0f, "", sd++, true);
    add<Btn>(858.0f, 214.0f, 22.0f, 22.0f, "", sd++, true);
    /* the 16 steps */
    for (int i = 0; i < 16; i++) {
        juce::String l = i < 4 ? juce::String::charToString((juce::juce_wchar)('A' + i)) + "\n" + juce::String(i + 1) : juce::String(i + 1);
        auto *b = btn(258.0f + (float)i * 59.0f, 313.0f, 44.0f, 40.0f, l);
        b->lit = [this, i] { return stepLit(i); };
        b->litColour = [this, i] { return stepColour(i); };
        b->onDown = [this, i] { stepPressed(i); };
        steps.push_back(b);
    }
    /* left column: metronome, mute, solo, shift, color */
    auto *mOn = btn(160, 554, 50, 26, "On");
    mOn->litColour = [] { return WHITE_LIT; };
    mOn->lit = [this] { return proc.param(P_METRO_ON)->getValue() >= 0.5f ? 0.8f : 0.0f; };
    mOn->onDown = [this] {
        auto *pp = proc.param(P_METRO_ON);
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->getValue() >= 0.5f ? 0.0f : 1.0f);
        pp->endChangeGesture();
    };
    knob(P_METRO_VOL, 160, 470);
    btn(160, 618, 50, 26, "Mute");
    btn(160, 680, 50, 26, "Solo");
    auto *shift = add<Btn>(160.0f, 757.0f, 38.0f, 38.0f, "Shift", sd++, true, true, juce::Colour(0xff3d8fe0));
    shift->onDown = [this] { shiftHeld = true; };
    shift->onUp = [this] { shiftHeld = false; };
    auto *color = btn(160, 826, 50, 26, "Color", true);
    color->textColour = ORANGE.brighter(0.2f);
    color->litColour = [] { return ORANGE; };
    color->lit = [this] { return colorHeld ? 0.8f : 0.0f; };
    color->onDown = [this] { colorHeld = true; };
    color->onUp = [this] { colorHeld = false; };
    /* TYPE: which tom, cymbal or cowbell */
    auto *tt = btn(641, 500, 50, 26, "Type");
    tt->onDown = [this] { proc.tomType = 1 - proc.tomType.load(); };
    auto *ct = btn(761, 500, 50, 26, "Type");
    ct->onDown = [this] {
        proc.cymType = 1 - proc.cymType.load();
        cymLevel->attach(proc.param(proc.cymType.load() ? P_COW_LEVEL : P_CYM_LEVEL));
    };
    auto led = [&](float x, float y, juce::Colour c, std::function<bool()> f) {
        auto *l = add<Led>(x, y, c);
        l->on = std::move(f);
        leds.push_back(l);
    };
    const juce::Colour LW(0xfff4f8ff), LR(0xffff4040), LO(0xffff8a2a);
    led(616, 438, LW, [this] { return proc.tomType.load() == 0; });
    led(616, 462, LW, [this] { return proc.tomType.load() == 1; });
    led(736, 438, LW, [this] { return proc.cymType.load() == 0; });
    led(736, 462, LW, [this] { return proc.cymType.load() == 1; });
    led(512, 50, LW, [] { return true; });                                         /* INT */
    led(540, 50, LW, [] { return false; });
    led(568, 50, LW, [] { return false; });
    led(597, 50, LW, [] { return false; });
    for (int i = 0; i < 4; i++) {
        led(752.0f + (float)i * 30.0f, 49.0f, i == 0 ? LO : LW, [this, i] {
            int pat = stepOf(P_PATTERN, proc.param(P_PATTERN)->getValue());
            Pattern p = proc.patternCopy(pat);
            return i == proc.page.load() || (p.length > i * 16 && i != proc.page.load() && false);
        });
        led(958.0f + (float)i * 56.5f, 183.0f, LW, [i] { return i == 0; });         /* step repeat */
    }
    /* the pads */
    const char *PADN[8] = {"Kick", "Snare 1", "Snare 2", "Tom Hi / Low", "Cym / Cow", "Closed Hat", "Open Hat", "FM Drum"};
    const float PADX[8] = {282, 401, 521, 641, 761, 882, 1002, 1122};
    for (int i = 0; i < 8; i++) {
        auto *p = add<Pad>(PADX[i], 772.0f, 92.0f, 84.0f, PADN[i], sd++);
        p->onHit = [this, i] { padPressed(i); };
        pads.push_back(p);
    }
    display = add<Display>(proc);

    /* the VIBE strip */
    auto *vibe = btn(150, 893, 54, 28, "VIBE", true);
    vibe->textColour = juce::Colour(0xffffb347);
    vibe->litColour = [] { return juce::Colour(0xffffa030); };
    vibe->lit = [this] { return proc.param(P_VIBE)->getValue() >= 0.5f ? 0.9f : 0.0f; };
    vibe->onDown = [this] {
        auto *pp = proc.param(P_VIBE);
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->getValue() >= 0.5f ? 0.0f : 1.0f);
        pp->endChangeGesture();
    };
    vibeParts.push_back(knob(P_FILT_CUT, 252, 890, 34.0f));
    vibeParts.push_back(knob(P_FILT_RES, 318, 890, 28.0f));
    auto *ft = btn(380, 890, 40, 22, "Type");
    ft->onDown = [this] {
        auto *pp = proc.param(P_FILT_TYPE);
        int t = (stepOf(P_FILT_TYPE, pp->getValue()) + 1) % NFTYPE;
        pp->beginChangeGesture();
        pp->setValueNotifyingHost((float)t / (float)(NFTYPE - 1));
        pp->endChangeGesture();
    };
    vibeParts.push_back(ft);
    for (int i = 0; i < NFTYPE; i++) {
        auto *l = add<Led>(418.0f, 876.0f + (float)i * 14.0f, juce::Colour(0xffffa030));
        l->on = [this, i] { return stepOf(P_FILT_TYPE, proc.param(P_FILT_TYPE)->getValue()) == i; };
        leds.push_back(l);
        vibeParts.push_back(l);
    }
    vibeParts.push_back(knob(P_REV_DECAY, 512, 890, 28.0f));
    vibeParts.push_back(knob(P_REV_RETURN, 574, 890, 28.0f));
    for (int i = 0; i < 8; i++)
        vibeParts.push_back(knob(P_SEND_KICK + i, 670.0f + (float)i * 68.0f, 889.0f, 26.0f));
}

void Panel::poll()
{
    for (auto &c : parts)
        if (auto *b = dynamic_cast<Btn *>(c.get()))
            b->update();
    for (auto *l : leds)
        l->update();
    /* the pads glow while their instruments sound */
    const int padInst[8][2] = {{I_KICK, -1}, {I_SN1, -1}, {I_SN2, -1}, {I_TOMH, I_TOML}, {I_CYM, I_COW}, {I_CH, -1}, {I_OH, -1}, {I_FM, -1}};
    for (int i = 0; i < 8; i++) {
        float m = proc.meter[padInst[i][0]].load();
        if (padInst[i][1] >= 0)
            m = juce::jmax(m, proc.meter[padInst[i][1]].load());
        pads[(size_t)i]->setGlow(juce::jlimit(0.0f, 1.0f, m * 5.0f));
    }
    display->update();
    float v = proc.param(P_VIBE)->getValue() >= 0.5f ? 1.0f : 0.0f;
    if (v != vibeShown) {
        vibeShown = v;
        for (auto *p : vibeParts)
            p->setAlpha(v > 0.5f ? 1.0f : 0.45f);
    }
}

/* ============================================================================ the printed panel === */
void Panel::renderBackground(float sc)
{
    /* where hands go: the knobs, the pads, the transport */
    std::vector<juce::Point<float>> hot;
    for (auto *k : knobs)
        hot.push_back(k->getBounds().toFloat().getCentre());
    for (auto *p : pads)
        hot.push_back(p->getBounds().toFloat().getCentre());
    hot.push_back({364, 100});
    hot.push_back({446, 100});
    bg = renderFace((float)W, (float)H, sc, hot);
    /* fingerprints: on the paint, near what is touched most (never on a part: those are drawn above) */
    addFingerprints(bg, sc, {{318, 520}, {565, 728}, {1052, 515}, {205, 778}, {980, 165}, {700, 360}, {1180, 610}}, 77u);
    juce::Graphics g(bg);
    g.addTransform(juce::AffineTransform::scale(sc));

    auto frame = [&](juce::Rectangle<float> r) {
        g.setColour(INK_LIGHT.withAlpha(0.85f));
        g.drawRoundedRectangle(r, 2.0f, 1.1f);
    };
    auto tab = [&](juce::Rectangle<float> r, const juce::String &s) {
        g.setColour(juce::Colour(0xffe2e0da));
        g.fillRect(r);
        g.setColour(INK_LIGHT.withAlpha(0.85f));
        g.drawRect(r, 1.0f);
        text(g, s, r.getCentreX(), r.getCentreY(), 9.5f, INK, true, r.getWidth());
    };

    /* the display window: black, glossy, its bevel */
    {
        auto r = juce::Rectangle<float>(72, 25, 551, 134);
        g.setColour(juce::Colour(0xff8f8c86));
        g.fillRoundedRectangle(r.expanded(1.6f), 6.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff121314), r.getX(), r.getY(), juce::Colour(0xff050505), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.5f);
        g.setColour(juce::Colour(0xffeceae4));
        g.setFont(font(23.0f, true));
        g.drawText("DRUMFRUIT INSECT", juce::Rectangle<float>(101, 28, 320, 28), juce::Justification::centredLeft, false);
        g.setColour(juce::Colour(0xffbdbab3));
        g.setFont(font(6.8f, true));
        g.drawText("ANALOG DRUM SYNTHESIZER", juce::Rectangle<float>(102, 53, 200, 10), juce::Justification::centredLeft, false);
        text(g, "Tempo / Value", 145, 141, 9.5f, juce::Colour(0xffdedbd4), true);
        text(g, "Unquantized", 287, 141, 9.5f, BLUE.brighter(0.2f), true);
        const char *IO[4] = {"INT", "USB", "MIDI", "CLK"};
        for (int i = 0; i < 4; i++)
            text(g, IO[i], 512.0f + (float)i * 28.5f, 36, 7.5f, juce::Colour(0xffdedbd4), true, 30);
    }
    /* the pattern length LEDs, the page buttons */
    const char *LEN[4] = {"16", "32", "48", "64"};
    for (int i = 0; i < 4; i++)
        text(g, LEN[i], 752.0f + (float)i * 30.0f, 36, 8.0f, INK, true, 30);
    text(g, "Extend", 835, 111, 9.0f, BLUE, true);
    /* the output circuit */
    frame({882, 30, 330, 132});
    tab({985, 30, 120, 15}, "OUTPUT CIRCUIT");
    {
        /* the distortion's orange disc and its scale */
        g.setColour(ORANGE.withAlpha(0.92f));
        g.fillEllipse(juce::Rectangle<float>(80, 80).withCentre({946, 98}));
        g.setColour(ORANGE.darker(0.25f));
        g.drawEllipse(juce::Rectangle<float>(80, 80).withCentre({946, 98}), 0.8f);
    }
    text(g, "Distortion", 946, 148, 10.0f, INK, true);
    text(g, "On", 1026, 134, 10.0f, INK, true);
    text(g, "Master Volume", 1107, 148, 10.0f, INK, true);
    /* step repeat, the roller strip */
    for (int i = 0; i < 4; i++)
        text(g, juce::String(i + 1), 958.0f + (float)i * 56.5f, 170, 8.0f, INK, true, 20);
    g.setColour(INK_LIGHT);
    g.drawLine(966, 183, 1121, 183, 0.8f);
    text(g, "Step", 1042, 189, 7.5f, INK, true, 40);
    text(g, "Repeat", 1042, 197, 7.5f, INK, true, 40);
    {
        auto strip = juce::Rectangle<float>(928, 207, 232, 52);
        g.setColour(juce::Colour(0xffd9d7d1));
        g.fillRoundedRectangle(strip, 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.12f));
        g.drawRoundedRectangle(strip.translated(0.0f, -0.6f), 2.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.5f));
        g.drawLine(strip.getX() + 2, strip.getBottom() + 0.5f, strip.getRight() - 2, strip.getBottom() + 0.5f, 0.8f);
        const char *RL[4] = {"1/4", "1/8", "1/16", "1/32"};
        for (int i = 0; i < 4; i++) {
            float cx = strip.getX() + 29.0f + (float)i * 58.0f;
            text(g, RL[i], cx, 233, 10.0f, juce::Colour(0xffbab8b2), true, 50);
            if (i > 0) {
                g.setColour(juce::Colour(0xffc8c6c0));
                g.drawLine(strip.getX() + (float)i * 58.0f, strip.getY() + 6, strip.getX() + (float)i * 58.0f, strip.getBottom() - 6, 0.8f);
            }
        }
    }
    /* rate, modes, swing, random, the steps' frame */
    frame({105, 177, 104, 192});
    text(g, "Rate /", 147, 260, 10.0f, INK, true, 60);
    text(g, "Fine", 177, 260, 10.0f, BLUE, true, 40);
    frame({215, 177, 306, 95});
    tab({297, 177, 142, 14}, "MODES");
    g.setColour(BLUE);
    g.drawLine(232, 201, 332, 201, 0.9f);
    text(g, "Revert", 282, 196, 9.0f, BLUE, true, 60);
    g.setColour(INK_LIGHT);
    g.drawLine(400, 214, 400, 262, 0.9f);
    {
        juce::Path p;     /* the step row's frame, open to the modes box */
        p.startNewSubPath(521, 272);
        p.lineTo(1176, 272);
        p.lineTo(1176, 369);
        p.lineTo(215, 369);
        p.lineTo(215, 272);
        g.setColour(INK_LIGHT.withAlpha(0.85f));
        g.strokePath(p, juce::PathStrokeType(1.1f));
        g.drawLine(521, 177, 521, 272, 1.1f);
        g.drawLine(521, 177, 880, 177, 1.1f);
    }
    text(g, "Swing /", 590, 262, 10.0f, INK, true, 60);
    text(g, "Shift", 624, 262, 10.0f, BLUE, true, 40);
    text(g, "Current", 681, 238, 8.5f, INK, true, 50);
    text(g, "Track", 681, 248, 8.5f, INK, true, 50);
    text(g, "Random", 777, 262, 10.0f, INK, true);
    text(g, "Current", 858, 238, 8.5f, INK, true, 50);
    text(g, "Track", 858, 248, 8.5f, INK, true, 50);
    const char *SUB[16] = {"1/8", "1/8T", "1/16", "1/16T", "1/32", "", "", "", "", "", "", "", "", "At End", "Global BPM", "Polyrhythm"};
    for (int i = 0; i < 16; i++)
        if (*SUB[i])
            text(g, SUB[i], 258.0f + (float)i * 59.0f, 352, 9.0f, BLUE, true, 70);
    g.setColour(BLUE);
    g.drawLine(258 + 8 * 59 - 18, 345, 258 + 11 * 59 + 18, 345, 0.9f);
    text(g, "Roller", 258 + 8.5f * 59 + 30, 353, 9.0f, BLUE, true);
    g.setColour(INK_LIGHT);
    g.drawLine(258 + 3.5f * 59 + 9, 340, 258 + 3.5f * 59 + 9, 362, 0.9f);
    g.drawLine(258 + 11.5f * 59, 340, 258 + 11.5f * 59, 362, 0.9f);
    /* the instruments' heads and columns */
    struct Col {
        float x0, x1;
        const char *name;
    };
    const Col COLS[6] = {{227, 337, "Kick"}, {345, 457, "Snare 1"}, {465, 577, "Snare 2"}, {585, 697, "Tom Hi / Low"}, {705, 817, "Cym / Cow"}, {827, 1178, "FM Drum"}};
    for (auto &c : COLS) {
        g.setColour(HEADER);
        g.fillRect(juce::Rectangle<float>(c.x0, 404, c.x1 - c.x0, 17));
        text(g, c.name, (c.x0 + c.x1) * 0.5f, 412.5f, 10.5f, INK, true, c.x1 - c.x0);
    }
    g.setColour(HEADER);
    g.fillRect(juce::Rectangle<float>(827, 510, 113, 16));
    g.fillRect(juce::Rectangle<float>(948, 510, 112, 16));
    text(g, "Closed Hat", 883, 518, 10.0f, INK, true);
    text(g, "Open Hat", 1004, 518, 10.0f, INK, true);
    g.setColour(INK_LIGHT.withAlpha(0.7f));
    for (float x : {341.0f, 461.0f, 581.0f, 701.0f, 821.0f})
        g.drawLine(x, 404, x, 728, 0.9f);
    g.drawLine(1064, 510, 1064, 728, 0.9f);
    {
        juce::Path dash;
        dash.startNewSubPath(944, 526);
        dash.lineTo(944, 728);
        float dl[2] = {3.0f, 3.0f};
        juce::PathStrokeType(0.9f).createDashedStroke(dash, dash, dl, 2);
        g.fillPath(dash);
    }
    /* the VIBE strip: a graphite plate screwed on under the orange strip */
    {
        auto plate = juce::Rectangle<float>(100, 853, 1082, 76);
        g.setColour(juce::Colours::black.withAlpha(0.22f));
        g.fillRoundedRectangle(plate.translated(1.2f, 2.0f).expanded(0.6f), 4.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff34363a), plate.getX(), plate.getY(), juce::Colour(0xff222326), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle(plate, 3.5f);
        /* its brushed grain, its lit top edge */
        juce::Random rr(4711);
        for (int i = 0; i < 260; i++) {
            float y = plate.getY() + 2.0f + rr.nextFloat() * (plate.getHeight() - 4.0f);
            float x = plate.getX() + rr.nextFloat() * plate.getWidth(), l = 20.0f + rr.nextFloat() * 120.0f;
            g.setColour(juce::Colours::white.withAlpha(0.012f + 0.02f * rr.nextFloat()));
            g.drawLine(x, y, juce::jmin(plate.getRight() - 2.0f, x + l), y, 0.4f);
        }
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawLine(plate.getX() + 3, plate.getY() + 0.6f, plate.getRight() - 3, plate.getY() + 0.6f, 0.8f);
        /* its four screws */
        for (auto pt : {juce::Point<float>(108, 861), juce::Point<float>(1174, 861), juce::Point<float>(108, 921), juce::Point<float>(1174, 921)}) {
            auto s = juce::Rectangle<float>(7.0f, 7.0f).withCentre(pt);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xffb9bbbe), s.getX(), s.getY(), juce::Colour(0xff55575b), s.getRight(), s.getBottom(), false));
            g.fillEllipse(s);
            g.setColour(juce::Colour(0xff2a2b2d));
            float a = jitter((uint32_t)(pt.x * 7 + pt.y), 1) * 0.8f;
            g.drawLine(pt.x - 2.4f * std::cos(a), pt.y - 2.4f * std::sin(a), pt.x + 2.4f * std::cos(a), pt.y + 2.4f * std::sin(a), 1.0f);
            g.drawLine(pt.x + 2.4f * std::sin(a), pt.y - 2.4f * std::cos(a), pt.x - 2.4f * std::sin(a), pt.y + 2.4f * std::cos(a), 1.0f);
        }
        const juce::Colour LT(0xffd9d6cf), AMB(0xffffb347);
        text(g, "ORIGINAL | VIBE", 150, 866, 7.5f, LT, true, 90);
        text(g, "MASTER FILTER", 333, 864, 8.0f, AMB, true, 160);
        text(g, "Cutoff", 252, 917, 8.0f, LT, true, 60);
        text(g, "Reso", 318, 917, 8.0f, LT, true, 60);
        const char *FT[3] = {"LP", "BP", "HP"};
        for (int i = 0; i < 3; i++)
            text(g, FT[i], 438, 876.0f + (float)i * 14.0f, 7.5f, LT, true, 24);
        g.setColour(LT.withAlpha(0.25f));
        g.drawLine(463, 862, 463, 920, 0.8f);
        text(g, "REVERB", 543, 864, 8.0f, AMB, true, 100);
        text(g, "Decay", 512, 917, 8.0f, LT, true, 60);
        text(g, "Return", 574, 917, 8.0f, LT, true, 60);
        g.drawLine(622, 862, 622, 920, 0.8f);
        text(g, "REVERB SEND", 908, 864, 8.0f, AMB, true, 160);
        const char *SN[8] = {"Kick", "Snare 1", "Snare 2", "Toms", "Cym / Cow", "Cl Hat", "Op Hat", "FM"};
        for (int i = 0; i < 8; i++)
            text(g, SN[i], 670.0f + (float)i * 68.0f, 917, 8.0f, LT, true, 66);
    }
    /* the knobs' labels and scales */
    struct KL {
        float x, y;
        const char *l;
    };
    const KL LABELS[] = {{282, 514, "Decay"}, {282, 617, "Pitch"}, {282, 717, "Level"}, {401, 514, "Decay"}, {401, 617, "Tone / Snap"},
                         {401, 717, "Level"}, {521, 514, "Decay"}, {521, 617, "Tone"}, {521, 717, "Level"}, {641, 617, "Pitch"},
                         {641, 717, "Level"}, {761, 617, "Cym Decay"}, {761, 717, "Level"}, {1122, 514, "Decay"}, {882, 617, "Hats Tone"},
                         {882, 717, "Level"}, {1002, 617, "Open Hat Decay"}, {1002, 717, "Level"}, {1122, 617, "Carrier Pitch"},
                         {1122, 717, "Level"}, {160, 514, "Metro Volume"}};
    for (auto &l : LABELS)
        text(g, l.l, l.x, l.y, 10.0f, INK, true, 110);
    text(g, "Mod", 940, 461, 10.0f, INK, true, 40);
    text(g, "Pitch", 940, 473, 10.0f, INK, true, 40);
    text(g, "FM", 1058, 461, 10.0f, INK, true, 40);
    text(g, "Amt", 1058, 473, 10.0f, INK, true, 40);
    text(g, "Tom Hi", 648, 438, 8.5f, INK, true, 50);
    text(g, "Tom Low", 650, 462, 8.5f, INK, true, 54);
    text(g, "Cym", 760, 438, 8.5f, INK, true, 40);
    text(g, "Cow", 760, 462, 8.5f, INK, true, 40);
    for (auto *k : knobs) {
        if (k->style == KS_ENCODER)
            continue;
        /* the scale: 21 ticks round it, longer at both ends and the middle */
        auto c = k->getBounds().toFloat().getCentre();
        const bool onPlate = c.y > 850.0f;
        float r0 = k->d * 0.5f + (onPlate ? 2.5f : 4.0f);
        g.setColour(k->param == proc.param(P_DIST) ? juce::Colour(0xff3a1c0c) : onPlate ? juce::Colour(0xffb8b5ae) : INK);
        for (int i = 0; i <= 20; i++) {
            float a = -KNOB_ARC + (float)i * KNOB_ARC / 10.0f;
            float len = ((i == 0 || i == 10 || i == 20) ? 7.5f : 5.0f) * (onPlate ? 0.6f : 1.0f);
            g.drawLine(c.x + std::sin(a) * r0, c.y - std::cos(a) * r0, c.x + std::sin(a) * (r0 + len), c.y - std::cos(a) * (r0 + len), 1.0f);
        }
    }
    /* the metronome's box, mute, solo, shift */
    frame({108, 404, 103, 180});
    tab({112, 404, 95, 15}, "METRONOME");
    text(g, "Clear", 160, 638, 9.0f, BLUE, true);
    text(g, "Clear", 160, 700, 9.0f, BLUE, true);
    text(g, "Hold", 160, 786, 8.5f, BLUE, true);
    g.setColour(BLUE.withAlpha(0.8f));
    g.drawLine(160, 792, 160, 811, 1.0f);
    /* the orange strip: Color's names under the pads */
    {
        auto strip = juce::Rectangle<float>(100, 806, 1082, 40);
        g.setColour(ORANGE);
        g.fillRect(strip);
        g.setColour(ORANGE.darker(0.3f).withAlpha(0.6f));
        g.drawLine(strip.getX(), strip.getY(), strip.getRight(), strip.getY(), 0.8f);
        const char *COLN[8] = {"Drive", "Body", "Clap", "Decay", "Cym Tone", "CH Decay", "Harmonics", "Pitch Env"};
        const float PADX[8] = {282, 401, 521, 641, 761, 882, 1002, 1122};
        for (int i = 0; i < 8; i++)
            text(g, COLN[i], PADX[i], 836, 10.0f, juce::Colour(0xff2b1a10), true);
    }
    text(g, "swtdr34mz", 1218, 924, 8.5f, INK_LIGHT, true, 80);
    /* the print worn a little where hands go, then dust and scratches on the paint */
    drawScratches(g, {30, 30, 1220, 860}, 26, 909u, true);
    {
        /* fewer specks on the display's glass (they show more on black) */
        juce::Graphics::ScopedSaveState s(g);
        g.excludeClipRegion(juce::Rectangle<int>(72, 25, 551, 134));
        drawDust(g, {20, 20, 1240, 900}, 440, 313u, sc);
    }
    drawDust(g, {74, 27, 547, 130}, 14, 919u, sc);
    bgScale = sc;
}

void Panel::paint(juce::Graphics &g)
{
    float sc = physScale(g);
    if (bg.isNull() || std::fabs(sc - bgScale) > 0.02f)
        renderBackground(sc);
    g.drawImage(bg, getLocalBounds().toFloat());
}
} // namespace dfui
