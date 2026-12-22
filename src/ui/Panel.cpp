/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "Panel.h"
#include "../SwtdGesture.h"
#include "Render.h"
#include "Parts.h"
#include "DotFont.h"
#include "BinaryData.h"
#include <cmath>
#include <cstring>

using namespace tr;

namespace trui
{
/* The fonts: held while a window is open (Shared, through a juce::SharedResourcePointer), let go with the last one -
 * never in statics (FL Studio hung on closing, waiting on the system's font service). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize))
{
}

juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}

namespace
{
/* the colours: the print on the enamel (icy), on the steel (night blue), blood red, toxic green, bone */
const juce::Colour ICE(0xffd4e2ee), ICE_SOFT(0xff9fb0c4), NIGHT(0xff1a1630), NIGHT_SOFT(0xff3a3a58);
const juce::Colour BLOOD(0xff86161a), BLOOD_LIT(0xffff2a22), TOXIC(0xff84ff40), BONE(0xffd6c4a0), CYAN(0xff35e6ff);
constexpr float KNOB_ARC = 2.618f;     /* +-150 degrees */
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }
std::vector<juce::Rectangle<float>> *printed = nullptr;
constexpr float KD = 40.0f, KD_S = 32.0f, KD_TOP = 34.0f, KD_C = 38.0f;

/* T000R!'s own layout (panel units, 1600 x 988): the scoreboard in the head, the effects in a column on the left,
 * the line-up in the middle (the four layer channels in blocks, the six single ones in a row, the mixer under them),
 * the selected channel on the right, the bench of mode keys over the step keys */
namespace L
{
const juce::Rectangle<float> DISPLAY(696.0f, 16.0f, 208.0f, 119.0f);
constexpr float LOGO_X = 150.0f, LOGO_Y = 66.0f, NAME_X = 440.0f;
constexpr float HEAD_Y = 74.0f;
const float HEAD_KNOB_X[3] = {1070.0f, 1150.0f, 1230.0f};
const float HEAD_KEY_X[3] = {1365.0f, 1437.0f, 1509.0f};   /* (even, centred on the right column) */
/* the effects' column */
const juce::Rectangle<float> FX_RECT(24.0f, 160.0f, 276.0f, 540.0f);
const float FX_Y0[5] = {170.0f, 276.0f, 382.0f, 488.0f, 594.0f};
constexpr float FX_KNOB_DY = 54.0f;
/* a group's knobs and keys centred in the column: ACCENT 2, REVERB 2, DELAY 3, MASTER FX 4, ANALOG FX 3 */
inline float fxX(int group, int col)
{
    static const int N[5] = {2, 2, 3, 4, 3};
    return FX_RECT.getCentreX() + ((float)col - (float)(N[group] - 1) * 0.5f) * 66.0f;
}
inline juce::Rectangle<float> fxTab(int i) { return {FX_RECT.getX() + 8.0f, FX_Y0[i], FX_RECT.getWidth() - 16.0f, 17.0f}; }
struct FxKnob {
    int group, col, g;
    int param() const { return gidx(g); }
};
const FxKnob FX_KNOBS[] = {{0, 1, G_ACCENT},    {1, 0, G_REV_LEVEL}, {1, 1, G_REV_TIME},   {2, 0, G_DLY_LEVEL},
                           {2, 1, G_DLY_TIME},  {2, 2, G_DLY_FDBK},  {3, 1, G_MFX_C1},     {3, 2, G_MFX_C2},
                           {3, 3, G_MFX_C3},    {4, 1, G_AFX_FILTER}, {4, 2, G_AFX_DRIVE}};
/* the line-up */
const juce::Rectangle<float> LINEUP(316.0f, 160.0f, 964.0f, 540.0f);
inline float layerX0(int t) { return 326.0f + 239.0f * (float)t; }
inline juce::Rectangle<float> layerTab(int t) { return {layerX0(t), 170.0f, 229.0f, 18.0f}; }
const float LAYER_ROW[2] = {238.0f, 320.0f};
inline float layerKnobX(int t, int c) { return layerX0(t) + 38.0f + 76.5f * (float)c; }
/* the single channels' places, left to right: CH, OH, HC, RC, CC, RS (the hats first, the clap, the cymbals, the rim shot
 * at the end) - the channels themselves (MIDI notes, pads, presets) keep their numbers */
inline int singlePos(int t)
{
    static const int P[NTR - NLAYER] = {5, 2, 0, 1, 4, 3};   /* RS, HC, CH, OH, CC, RC */
    return P[t - NLAYER];
}
inline float singleX0(int t) { return 326.0f + 159.4f * (float)singlePos(t); }
inline juce::Rectangle<float> singleTab(int t) { return {singleX0(t), 378.0f, 148.0f, 16.0f}; }
constexpr float SINGLE_ROW = 440.0f;
inline float singleKnobX(int t, int c) { return singleX0(t) + 26.0f + 48.0f * (float)c; }
const juce::Rectangle<float> MIXER_TAB(326.0f, 494.0f, 944.0f, 16.0f);
constexpr float FADER_Y0 = 540.0f, FADER_Y1 = 638.0f, TRACKKEY_Y = 676.0f;
inline float faderX(int t) { return 366.0f + 98.0f * (float)(isLayer(t) ? t : NLAYER + singlePos(t)); }
/* the selected channel */
const juce::Rectangle<float> SEL_TAB(1306.0f, 170.0f, 262.0f, 18.0f);
const float SEL_KNOB_X[2] = {1380.0f, 1494.0f};
const float SEL_KNOB_Y[3] = {242.0f, 332.0f, 422.0f};
constexpr float SEL_KEY_Y = 528.0f;
const float SEL_KEY_X[4] = {1343.0f, 1395.0f, 1479.0f, 1531.0f};   /* (two pairs, centred on the column) */
const juce::Rectangle<float> BADGE(1338.0f, 562.0f, 198.0f, 46.0f);
/* the selected channel's sound engine: ANALOG / FM / SAMPLE, the FM type, a sample to load */
constexpr float ENG_Y = 664.0f;
const float ENG_X[3] = {1364.0f, 1437.0f, 1510.0f};
constexpr float ENG_W = 66.0f;
/* the bench and the step keys */
constexpr float BENCH_Y = 740.0f, BENCH_X0 = 52.0f, BENCH_DX = 72.0f, BENCH_GAP = 60.0f;   /* (the groups spread evenly up to VARIATION) */
constexpr float VAR_X0 = 1240.0f, VAR_DX = 44.0f;   /* (H ends where the bench's first key starts from the left) */
constexpr float RULE_Y = 774.0f;
constexpr float STEP_Y = 852.0f, STEP_NUM_Y = 806.0f, STEP_NAME_Y = 898.0f;
const float KICK_X[2] = {52.0f, 100.0f};
inline float stepX(int s) { return 172.0f + 74.0f * (float)s + 14.0f * (float)(s / 4); }
constexpr float MORPH_X0 = 1392.0f, MORPH_X1 = 1538.0f,   /* (long, centred between step 16 and the edge) */
                 MORPH_Y = 852.0f, STORE_Y = 912.0f;   /* (on the step keys' line) */
constexpr float SEQ_LABEL_X = 1210.0f;
const juce::Point<float> MAKER(1515.0f, 958.0f);
} // namespace L

bool onSteel(float x, float y) { return L::FX_RECT.contains(x, y) || L::LINEUP.contains(x, y); }
juce::Colour inkAt(float x, float y) { return onSteel(x, y) ? NIGHT : ICE; }

/* the print's size: one factor for every legend on the panel, so it reads on a 1080p screen too */
constexpr float PRINT = 1.3f;

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f)
{
    size *= PRINT;
    g.setColour(c);
    auto f = font(size, bold);
    /* a long name is squeezed a little rather than spilling into its neighbour, then made smaller if it has to */
    float tw0 = juce::GlyphArrangement::getStringWidth(f, s);
    if (tw0 > w - 2.0f) {
        float sq = juce::jmax(0.72f, (w - 2.0f) / tw0);
        f = f.withHorizontalScale(sq);
        if (tw0 * sq > w - 2.0f) {
            size *= (w - 2.0f) / (tw0 * sq);
            f = font(size, bold).withHorizontalScale(sq);
        }
    }
    g.setFont(f);
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f, cy - size, w, size * 2.0f), juce::Justification::centred, false);
    if (printed != nullptr) {
        float tw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), s);
        printed->push_back(juce::Rectangle<float>(tw, size * 0.8f).withCentre({cx, cy}));
    }
}
void label(juce::Graphics &g, const juce::String &s, float cx, float cy, float size = 11.0f, float w = 160.0f)
{
    text(g, s, cx, cy, size, inkAt(cx, cy), true, w);
}

const char *const FX_GROUP[5] = {"ACCENT", "REVERB", "DELAY", "MASTER FX", "ANALOG FX"};
juce::Colour stepColour() { return CYAN; }   /* (the step keys light cyan, like the scoreboard) */
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component
{
    Panel &panel;
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    uint32_t seed;
    int steps = 0, pidx = -1;
    float value = 0.0f, dragStart = 0.0f;
    int dragY = 0;

    Knob(Panel &pn, int p, float cx, float cy, float dia, uint32_t sd) : panel(pn), d(dia), seed(sd), pidx(p)
    {
        param = pn.proc.param(p);
        steps = tr::params()[(size_t)p].steps;
        const float m = d * 0.5f;
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    /* (STUDIO and C1..C6 show other channels' parameters through the same knob) */
    void rebind(int p)
    {
        if (p == pidx)
            return;
        pidx = p;
        param = panel.proc.param(p);
        steps = tr::params()[(size_t)p].steps;
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    float angle() const
    {
        if (steps > 1) {
            int i = juce::jlimit(0, steps - 1, (int)std::lround(value * (float)(steps - 1)));
            return ((float)i / (float)(steps - 1) * 2.0f - 1.0f) * KNOB_ARC;
        }
        return (value * 2.0f - 1.0f) * KNOB_ARC;
    }
    void paint(juce::Graphics &g) override
    {
        drawKnob(g, getLocalBounds().toFloat().getCentre(), d, seed, angle());
    }
    bool hitTest(int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.55f;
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
        panel.touched(pidx);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float range = e.mods.isShiftDown() ? 900.0f : (steps > 1 ? 40.0f * (float)steps : 220.0f);
        float v = juce::jlimit(0.0f, 1.0f, dragStart + (float)(dragY - e.getScreenY()) / range);
        if (steps > 1)
            v = std::round(v * (float)(steps - 1)) / (float)(steps - 1);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        panel.touched(pidx);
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
        float stepSize = steps > 1 ? 1.0f / (float)(steps - 1) : 0.05f;
        float v = juce::jlimit(0.0f, 1.0f, value + ((swtd::wheelSteps(this, w) * stepSize)) * (steps > 1 ? 1.0f : std::fabs(w.deltaY) * 4.0f));
        att->setValueAsCompleteGesture(param->convertFrom0to1(v));
        panel.touched(pidx);
    }
};

/* ======================================================================================== Fader === */
/* a tall fader cap riding in its slot (the slot is in the picture); vertical, or horizontal (MORPH) */
struct Panel::Fader : juce::Component
{
    Panel &panel;
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    int pidx;
    bool horizontal, missing, red;
    float len, capW = 40.0f, capH = 28.0f;
    uint32_t seed;
    float value = 0.0f, dragStart = 0.0f;
    juce::Point<int> dragAt;
    juce::Point<float> a, b;      /* the slot's ends (panel units) */

    Fader(Panel &pn, int p, juce::Point<float> from, juce::Point<float> to, bool horiz, uint32_t sd, bool missingCap = false, bool redCap = false)
        : panel(pn), pidx(p), horizontal(horiz), missing(missingCap), red(redCap), seed(sd), a(from), b(to)
    {
        param = pn.proc.param(p);
        len = from.getDistanceFrom(to);
        if (horiz)
            capW = 28.0f, capH = 40.0f;   /* (a crossfader's cap: its grip line along it, across the slot) */
        const float m = KEY_M;
        auto r = juce::Rectangle<float>(from, to).expanded(capW * 0.5f + m, capH * 0.5f + m);
        setBounds(r.getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    juce::Point<float> capCentre() const
    {
        /* (vertical: up is more; horizontal: right is more) */
        juce::Point<float> p = horizontal ? a + (b - a) * value : b + (a - b) * value;
        return p - getPosition().toFloat();
    }
    void paint(juce::Graphics &g) override
    {
        auto c = capCentre();
        if (missing) {
            /* its cap lost on some stage: the bare metal stem */
            g.setColour(juce::Colour(0x80000000));
            g.fillRoundedRectangle(juce::Rectangle<float>(5.0f, 12.0f).withCentre(c.translated(1.5f, 2.5f)), 1.0f);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xffc9ccd2), c.x - 2.0f, c.y, juce::Colour(0xff6e7076), c.x + 2.0f, c.y, false));
            g.fillRoundedRectangle(juce::Rectangle<float>(4.0f, 11.0f).withCentre(c), 0.8f);
            g.setColour(juce::Colours::white.withAlpha(0.6f));
            g.drawLine(c.x - 1.0f, c.y - 5.0f, c.x - 1.0f, c.y + 5.0f, 0.6f);
            return;
        }
        drawPart(g, red ? juce::String("morph") : "fader" + juce::String((int)((seed >> 7) % 2u)), juce::Rectangle<float>(capW + 2.0f * KEY_M, capH + 2.0f * KEY_M).withCentre(c));
    }
    bool hitTest(int x, int y) override
    {
        auto c = capCentre();
        if (std::fabs((float)x - c.x) < capW * 0.55f && std::fabs((float)y - c.y) < capH * 0.55f)
            return true;
        /* (a click on the slot jumps there) */
        auto s0 = a - getPosition().toFloat(), s1 = b - getPosition().toFloat();
        return juce::Rectangle<float>(s0, s1).expanded(horizontal ? 2.0f : 9.0f, horizontal ? 9.0f : 2.0f).contains((float)x, (float)y);
    }
    float valueAt(juce::Point<float> p) const
    {
        auto s0 = a - getPosition().toFloat(), s1 = b - getPosition().toFloat();
        return horizontal ? juce::jlimit(0.0f, 1.0f, (p.x - s0.x) / (s1.x - s0.x)) : juce::jlimit(0.0f, 1.0f, (s1.y - p.y) / (s1.y - s0.y));
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(param))
                        menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        att->beginGesture();
        auto c = capCentre();
        bool onCap = std::fabs(e.position.x - c.x) < capW * 0.55f && std::fabs(e.position.y - c.y) < capH * 0.55f;
        if (!onCap)
            att->setValueAsPartOfGesture(param->convertFrom0to1(valueAt(e.position)));
        dragStart = value;
        dragAt = e.getScreenPosition();
        panel.touched(pidx);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        float d = horizontal ? (float)(e.getScreenX() - dragAt.x) : (float)(dragAt.y - e.getScreenY());
        float scale = (float)getTopLevelComponent()->getWidth() / (float)Panel::W;
        float v = juce::jlimit(0.0f, 1.0f, dragStart + d / juce::jmax(10.0f, len * scale) * fine);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        panel.touched(pidx);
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
        float v = juce::jlimit(0.0f, 1.0f, value + w.deltaY * 0.2f);
        att->setValueAsCompleteGesture(param->convertFrom0to1(v));
        panel.touched(pidx);
    }
};

/* ====================================================================================== Buttons === */
/* a black rubber key, its legend printed on it; lit: its colour through the rubber */
struct Panel::Btn : juce::Component
{
    float w, h;
    uint32_t seed;
    juce::String legend, tip;
    juce::Colour colour = BLOOD_LIT;
    std::function<float()> lit;
    std::function<juce::Colour()> litColour;
    std::function<void(const juce::ModifierKeys &)> onDown;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    juce::Colour cacheColour;
    bool down = false;
    Btn(float cx, float cy, float bw, float bh, const juce::String &text, uint32_t sd) : w(bw), h(bh), seed(sd), legend(text)
    {
        const float m = KEY_M;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
        tip = text.replace("\n", " ");
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float l = std::round(litNow * 10.0f) / 10.0f;
        juce::Colour c = litColour ? litColour() : colour;
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit || c != cacheColour) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = makeKey(w, h, sc, c, l);
            cacheLit = l;
            cacheScale = sc;
            cacheColour = c;
        }
        auto ctr = getLocalBounds().toFloat().getCentre().translated(0.0f, down ? 0.6f : 0.0f);
        g.setOpacity(1.0f);
        g.drawImage(cache, juce::Rectangle<float>(w + 2.0f * KEY_M, h + 2.0f * KEY_M).withCentre(ctr));
        if (legend.isNotEmpty()) {
            /* the legend printed on the rubber: icy white, a little worn */
            juce::StringArray lines;
            lines.addLines(legend);
            float fs = h < 18.0f ? 11.5f : (lines.size() > 1 ? 11.5f : 14.0f);
            g.setFont(font(fs, true));
            g.setColour(l > 0.5f ? juce::Colour(0xff07060a).withAlpha(0.92f) : ICE.withAlpha(0.90f));
            float y0 = ctr.y - (float)lines.size() * fs * 0.5f;
            for (int i = 0; i < lines.size(); ++i) {
                /* a long word: squeezed a little, then smaller - never cut off */
                auto f = font(fs, true);
                float tw = juce::GlyphArrangement::getStringWidth(f, lines[i]), room = w - 7.0f;
                if (tw > room) {
                    float sq = juce::jmax(0.75f, room / tw);
                    f = tw * sq > room ? font(fs * room / (tw * sq), true).withHorizontalScale(sq) : f.withHorizontalScale(sq);
                }
                g.setFont(f);
                g.drawText(lines[i], juce::Rectangle<float>(ctr.x - w * 0.5f + 3.5f, y0 + (float)i * fs, room, fs), juce::Justification::centred, false);
            }
        }
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) <= w * 0.5f && std::fabs((float)y - c.y) <= h * 0.5f;   /* (the key itself, not its shadow) */
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        down = true;
        repaint();
        if (onDown)
            onDown(e.mods);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
    void update()
    {
        float l = lit ? juce::jlimit(0.0f, 1.0f, lit()) : 0.0f;
        juce::Colour c = litColour ? litColour() : colour;
        if (std::fabs(l - litNow) > 0.05f || (l > 0.0f && c != cacheColour)) {
            litNow = l;
            repaint();
        }
    }
};

/* ======================================================================================= Display === */
/* the scoreboard: a field of green dots behind glass - three lines of text; a goal takes the whole board */
struct Panel::Display : juce::Component
{
    juce::String line[3];
    bool goal = false;
    float goalPhase = 0.0f;
    juce::Image glass;
    float glassScale = 0.0f;
    static constexpr float PITCH = 3.1f;
    explicit Display(juce::Rectangle<int> r) { setBounds(r); setInterceptsMouseClicks(false, false); }
    void show(const juce::String &a, const juce::String &b, const juce::String &c, bool isGoal, float phase)
    {
        if (a != line[0] || b != line[1] || c != line[2] || isGoal != goal || (isGoal && std::fabs(phase - goalPhase) > 0.05f)) {
            line[0] = a, line[1] = b, line[2] = c;
            goal = isGoal;
            goalPhase = phase;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        /* the bezel: a black frame, its bevel lit from the upper left, the window sunk into it */
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff34363f), b.getX(), b.getY(), juce::Colour(0xff0b0b10), b.getX() + b.getWidth() * 0.35f, b.getBottom(), false));
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(juce::Colour(0xff111218));
        g.fillRoundedRectangle(b.reduced(1.2f), 3.2f);
        auto win = b.reduced(5.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff000000), b.getX(), b.getY(), juce::Colour(0xff3a3c46), b.getX() + b.getWidth() * 0.4f, b.getBottom(), false));
        g.fillRoundedRectangle(win.expanded(1.0f), 2.6f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff010203), 0.0f, win.getY(), juce::Colour(0xff050d12), 0.0f, win.getBottom(), false));
        g.fillRoundedRectangle(win, 2.0f);
        const int cols = (int)((win.getWidth() - 4.0f) / PITCH), rows = (int)((win.getHeight() - 4.0f) / PITCH);
        std::vector<uint8_t> on((size_t)(cols * rows), 0);
        auto put = [&](int x, int y) {
            if (x >= 0 && y >= 0 && x < cols && y < rows)
                on[(size_t)(y * cols + x)] = 1;
        };
        auto write = [&](const juce::String &s, int x0, int y0, int scale) {
            int x = x0;
            for (int i = 0; i < s.length(); ++i) {
                int ch = juce::CharacterFunctions::toUpperCase(s[i]);
                if (ch < 32 || ch > 95)
                    ch = '?';
                const uint8_t *gl = DOTFONT[ch - 32];
                for (int ry = 0; ry < 7; ++ry)
                    for (int rx = 0; rx < 5; ++rx)
                        if (gl[ry] >> (4 - rx) & 1)
                            for (int sy = 0; sy < scale; ++sy)
                                for (int sx = 0; sx < scale; ++sx)
                                    put(x + rx * scale + sx, y0 + ry * scale + sy);
                x += 6 * scale;
            }
        };
        if (goal) {
            /* TOOOR! - big, blinking, and the score under it */
            bool blink = std::fmod(goalPhase * 4.0f, 1.0f) < 0.7f;
            if (blink)
                write("TOOOR!", juce::jmax(0, (cols - 36 * 2) / 2 + 1), 1, 2);
            write(line[2], juce::jmax(0, (cols - line[2].length() * 6) / 2), rows - 8, 1);
        } else {
            /* four rows of ten: the head, then the two messages, a long one going on in the next row */
            const int room = cols / 6;
            auto wrap = [room](const juce::String &s) {
                juce::StringArray out;
                juce::String cur;
                for (auto w : juce::StringArray::fromTokens(s, " ", "")) {
                    if (cur.isNotEmpty() && cur.length() + 1 + w.length() > room)
                        out.add(cur), cur.clear();
                    for (; w.length() > room; w = w.substring(room))
                        out.add(w.substring(0, room));
                    cur = cur.isEmpty() ? w : cur + " " + w;
                }
                out.add(cur);
                return out;
            };
            auto a = wrap(line[1]), b = wrap(line[2]);
            while (a.size() + b.size() > 3)
                (a.size() > 1 && a.size() >= b.size() ? a : b).remove((a.size() > 1 && a.size() >= b.size() ? a : b).size() - 1);
            juce::StringArray rowsOut(line[0]);
            rowsOut.addArray(a);
            rowsOut.addArray(b);
            for (int l = 0; l < rowsOut.size() && l < 4; ++l)
                write(rowsOut[l], 1, 1 + l * 8 + (l > 0 ? 1 : 0), 1);
        }
        const float ox = win.getX() + 2.0f + PITCH * 0.5f, oy = win.getY() + 2.0f + PITCH * 0.5f;
        /* the light of the lit dots in the glass: a small picture of them, blurred twice, stretched over the window */
        {
            const int gw = cols + 8, gh = rows + 8;
            std::vector<float> m((size_t)(gw * gh), 0.0f), q(m);
            for (int y = 0; y < rows; ++y)
                for (int x = 0; x < cols; ++x)
                    m[(size_t)((y + 4) * gw + x + 4)] = on[(size_t)(y * cols + x)] ? 1.0f : 0.0f;
            juce::Image near_(juce::Image::ARGB, gw, gh, true, juce::SoftwareImageType());
            for (int pass = 0; pass < 3; ++pass) {
                for (int y = 1; y < gh - 1; ++y)
                    for (int x = 1; x < gw - 1; ++x) {
                        auto v = [&](int dx, int dy) { return m[(size_t)((y + dy) * gw + x + dx)]; };
                        q[(size_t)(y * gw + x)] = v(0, 0) * 0.25f + (v(1, 0) + v(-1, 0) + v(0, 1) + v(0, -1)) * 0.125f + (v(1, 1) + v(-1, 1) + v(1, -1) + v(-1, -1)) * 0.0625f;
                    }
                std::swap(m, q);
            }
            {
                juce::Image::BitmapData bd(near_, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < gh; ++y)
                    for (int x = 0; x < gw; ++x)
                        bd.setPixelColour(x, y, CYAN.withAlpha(juce::jmin(1.0f, m[(size_t)(y * gw + x)] * 0.62f)));
            }
            juce::Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(win.getSmallestIntegerContainer());
            g.setOpacity(1.0f);
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(near_, juce::Rectangle<float>((float)gw * PITCH, (float)gh * PITCH).withPosition(ox - 4.5f * PITCH, oy - 4.5f * PITCH));
        }
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < cols; ++x) {
                bool l = on[(size_t)(y * cols + x)];
                g.setColour(l ? CYAN : juce::Colour(0xff081a20));
                float r = l ? 1.25f : 1.05f;
                g.fillEllipse(ox + (float)x * PITCH - r, oy + (float)y * PITCH - r, 2 * r, 2 * r);
                if (l) {
                    g.setColour(juce::Colour(0xffe0fbff).withAlpha(0.7f));
                    g.fillEllipse(ox + (float)x * PITCH - 0.5f, oy + (float)y * PITCH - 0.6f, 0.9f, 0.9f);
                }
            }
        /* the glass: the lamp's reflection, a smudge */
        const float density = physScale(g);
        if (dfui::stale(glass, glassScale, density)) {
            glassScale = dfui::bucket(density);
            glass = dfui::renderGlass(win.getWidth(), win.getHeight(), glassScale, 1010u);
        }
        g.drawImage(glass, win);
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        g.drawLine(win.getX() + 2.0f, win.getY() + 0.8f, win.getRight() - 2.0f, win.getY() + 0.8f, 0.8f);
    }
};

/* ======================================================================================== Studio === */
/* STUDIO: every channel's every parameter at once - a row a channel, a column a parameter - in place of the
 * channels' knobs and faders (for a DAW, where turning to a menu costs more than a glance) */
struct Panel::Studio : juce::Component
{
    Panel &panel;
    static constexpr int NC = 15;
    const int COLP[NC] = {TP_MODEL, TP_TUNE, TP_DECAY, TP_CTRL1, TP_CTRL2, TP_CTRL3, TP_LEVEL, TP_CUTOFF, TP_RESO,
                          TP_COMP, TP_PAN, TP_REV, TP_DLY, TP_OFFSIDE, TP_MUTE};
    const char *const COLN[NC] = {"MODEL", "TUNE", "DECAY", "CTRL 1", "CTRL 2", "CTRL 3", "LEVEL", "CUTOFF", "RESO",
                                  "COMP", "PAN", "REV", "DLY", "OFFSIDE", "MUTE"};
    std::vector<std::unique_ptr<Knob>> ks;
    juce::Rectangle<float> area;
    float x0 = 0, dx = 0, y0 = 0, dy = 0;
    Studio(Panel &p, juce::Rectangle<float> a) : panel(p), area(a)
    {
        setBounds(a.getSmallestIntegerContainer());
        x0 = 86.0f;
        dx = (a.getWidth() - x0 - 6.0f) / (float)NC;
        y0 = 40.0f;
        dy = (a.getHeight() - y0 - 4.0f) / (float)NTR;
        for (int t = 0; t < NTR; ++t)
            for (int c = 0; c < NC; ++c) {
                int tp = COLP[c];
                int pi = pidx(t, tp);
                if (pi < 0 && tp == TP_MODEL)
                    pi = pidx(t, TP_MIX);      /* (the layer channels: the MIX of their two circuits in that column) */
                if (pi < 0)
                    continue;
                auto k = std::make_unique<Knob>(panel, pi, x0 + dx * ((float)c + 0.5f), y0 + dy * ((float)t + 0.5f) - 4.0f, 25.0f,
                                                 9000u + (uint32_t)(t * 31 + c * 7));
                addAndMakeVisible(*k);
                ks.push_back(std::move(k));
            }
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        /* a smoked panel over the steel: the grid, the channels' names, the columns' names */
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1e1c30), 0.0f, 0.0f, juce::Colour(0xff121020), 0.0f, b.getHeight(), false));
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(BLOOD);
        g.fillRect(0.0f, 0.0f, b.getWidth(), 22.0f);
        g.setColour(ICE);
        g.setFont(font(13.5f, true));
        g.drawText("SOUND  -  EVERY CHANNEL, EVERY PARAMETER", juce::Rectangle<float>(8.0f, 0.0f, b.getWidth() - 16.0f, 22.0f), juce::Justification::centredLeft);
        g.setFont(font(12.5f, true));
        for (int c = 0; c < NC; ++c) {
            g.setColour(ICE_SOFT);
            g.drawFittedText(COLN[c], juce::Rectangle<float>(x0 + dx * (float)c, 23.0f, dx, 16.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        }
        for (int t = 0; t < NTR; ++t) {
            float y = y0 + dy * (float)t;
            if (t % 2 == 0) {
                g.setColour(juce::Colours::white.withAlpha(0.03f));
                g.fillRect(4.0f, y, b.getWidth() - 8.0f, dy);
            }
            /* each knob's seat: a faint lighter ring and its scale, so the black knobs stand out */
            for (int c = 0; c < NC; ++c) {
                int pi = pidx(t, COLP[c]);
                if (pi < 0 && COLP[c] == TP_MODEL)
                    pi = pidx(t, TP_MIX);
                if (pi < 0)
                    continue;
                float cx = x0 + dx * ((float)c + 0.5f), cy = y + dy * 0.5f - 4.0f;
                g.setColour(juce::Colour(0xff3a3c58).withAlpha(0.55f));
                g.fillEllipse(cx - 17.0f, cy - 17.0f, 34.0f, 34.0f);
                g.setColour(ICE_SOFT.withAlpha(0.6f));
                for (int q = 0; q <= 10; q += 5) {
                    float a = ((float)q / 10.0f * 2.0f - 1.0f) * KNOB_ARC;
                    g.drawLine(cx + std::sin(a) * 17.0f, cy - std::cos(a) * 17.0f, cx + std::sin(a) * 20.0f, cy - std::cos(a) * 20.0f, 0.9f);
                }
            }
            g.setColour(t == panel.proc.selTrack.load() ? TOXIC : ICE);
            g.setFont(font(13.5f, true));
            g.drawText(TR_NAME[t], juce::Rectangle<float>(8.0f, y, x0 - 10.0f, dy), juce::Justification::centredLeft);
        }
    }
    void paintOverChildren(juce::Graphics &g) override
    {
        for (int t = 0; t < NTR; ++t) {
            const float y = y0 + dy * (float)t;
            /* the layer channels' CTRL names under their columns' names are the channel's own: a small hint */
            g.setColour(ICE_SOFT.withAlpha(0.7f));
            g.setFont(font(11.0f, true));
            g.drawText(juce::String(ctrlName(t, 0)).toLowerCase(), juce::Rectangle<float>(x0 + dx * 3.0f, y + dy - 12.0f, dx, 12.0f), juce::Justification::centred);
            if (isLayer(t)) {
                g.drawText(juce::String(ctrlName(t, 1)).toLowerCase(), juce::Rectangle<float>(x0 + dx * 4.0f, y + dy - 12.0f, dx, 12.0f), juce::Justification::centred);
                g.drawText(juce::String(ctrlName(t, 2)).toLowerCase(), juce::Rectangle<float>(x0 + dx * 5.0f, y + dy - 12.0f, dx, 12.0f), juce::Justification::centred);
                g.drawText("mix", juce::Rectangle<float>(x0, y + dy - 12.0f, dx, 12.0f), juce::Justification::centred);
            }
        }
    }
};

/* ======================================================================================== Panel === */
Panel::Panel(ToorProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); }

void Panel::build()
{
    uint32_t seed = 101u;
    auto nextSeed = [&] { return seed = seed * 1664525u + 1013904223u; };
    auto modeBtn = [this, &nextSeed](float x, float y, const juce::String &txt, std::function<bool()> isOn, std::function<void()> act,
                                     juce::Colour c = BLOOD_LIT) {
        auto *b = add<Btn>(x, y, 46.0f, 26.0f, txt, nextSeed());
        b->colour = c;
        b->lit = [isOn] { return isOn() ? 1.0f : 0.0f; };
        b->onDown = [act](const juce::ModifierKeys &) { act(); };
        buttons.push_back(b);
        return b;
    };

    /* ---- the effects: a column on the left, one group under the other */
    {
        const float y0 = L::FX_Y0[0] + L::FX_KNOB_DY;
        auto *b = add<Btn>(L::fxX(0, 0), y0, 40.0f, 22.0f, "STEP", nextSeed());
        b->tip = "ACCENT STEP";
        b->lit = [this] { return edit == E_ACCENT ? 1.0f : 0.0f; };
        b->onDown = [this](const juce::ModifierKeys &) { edit = edit == E_ACCENT ? E_NONE : E_ACCENT; mode = M_STEP; message("ACCENT STEPS", edit == E_ACCENT ? "KEYS: ACCENTS" : ""); };
        buttons.push_back(b);
    }
    for (auto &t : L::FX_KNOBS)
        knobs.push_back(add<Knob>(*this, t.param(), L::fxX(t.group, t.col), L::FX_Y0[t.group] + L::FX_KNOB_DY, KD_TOP, nextSeed()));
    auto onButton = [this, &nextSeed](float x, float y, int param, const juce::String &txt, juce::Colour c) {
        auto *b = add<Btn>(x, y, 40.0f, 22.0f, txt, nextSeed());
        b->colour = c;
        b->lit = [this, param] { return proc.value(param) >= 0.5f ? 1.0f : 0.0f; };
        b->onDown = [this, param](const juce::ModifierKeys &) { proc.setValue(param, proc.value(param) >= 0.5f ? 0.0f : 1.0f); touched(param); };
        b->tip = tr::params()[(size_t)param].name;
        buttons.push_back(b);
        return b;
    };
    onButton(L::fxX(3, 0), L::FX_Y0[3] + L::FX_KNOB_DY - 9.0f, gidx(G_MFX_ON), "ON", TOXIC);
    onButton(L::fxX(4, 0), L::FX_Y0[4] + L::FX_KNOB_DY, gidx(G_AFX_ON), "ON", TOXIC);
    {
        /* MASTER FX's type: a click on its name under ON */
        auto *b = add<Btn>(L::fxX(3, 0), L::FX_Y0[3] + L::FX_KNOB_DY + 14.0f, 40.0f, 15.0f, "TYPE", nextSeed());
        b->tip = "MASTER FX TYPE";
        b->onDown = [this](const juce::ModifierKeys &) {
            juce::PopupMenu m;
            int cur = stepOf(gidx(G_MFX_TYPE), proc.value(gidx(G_MFX_TYPE)));
            for (int i = 0; i < NMFX; ++i)
                m.addItem(1 + i, MFX_NAME[i], true, i == cur);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(display), [this](int r) {
                if (r >= 1) {
                    proc.setValue(gidx(G_MFX_TYPE), valueOf(gidx(G_MFX_TYPE), r - 1));
                    touched(gidx(G_MFX_TYPE));
                }
            });
        };
        buttons.push_back(b);
    }

    /* ---- the line-up: the four layer channels in blocks of six knobs, the six single channels in a row below */
    for (int t = 0; t < NTR; ++t) {
        if (isLayer(t)) {
            const int P[2][3] = {{TP_TUNE, TP_DECAY, TP_MIX}, {TP_CTRL1, TP_CTRL2, TP_CTRL3}};
            for (int r = 0; r < 2; ++r)
                for (int c = 0; c < 3; ++c) {
                    auto *k = add<Knob>(*this, pidx(t, P[r][c]), L::layerKnobX(t, c), L::LAYER_ROW[r], KD, nextSeed());
                    knobs.push_back(k);
                    channelParts.push_back(k);
                }
        } else {
            const int P[3] = {TP_TUNE, TP_DECAY, TP_CTRL1};
            for (int c = 0; c < 3; ++c) {
                auto *k = add<Knob>(*this, pidx(t, P[c]), L::singleKnobX(t, c), L::SINGLE_ROW, KD_S, nextSeed());
                knobs.push_back(k);
                channelParts.push_back(k);
            }
        }
        /* the mixer: every channel's fader side by side, its key under it */
        const float fx = L::faderX(t);
        auto *f = add<Fader>(*this, pidx(t, TP_LEVEL), juce::Point<float>(fx, L::FADER_Y0), juce::Point<float>(fx, L::FADER_Y1), false,
                             nextSeed());
        faders.push_back(f);
        channelParts.push_back(f);
        auto *k = add<Btn>(fx, L::TRACKKEY_Y, 46.0f, 26.0f, TR_SHORT[t], nextSeed());
        k->tip = "CHANNEL SELECT";
        k->lit = [this, t] {
            if (proc.value(pidx(t, TP_MUTE)) >= 0.5f)
                return (toorclock::now() / 300u) % 2u ? 0.9f : 0.25f;
            if (toorclock::now() < proc.flashUntil[t].load())
                return 1.0f;
            return proc.selTrack.load() == t ? 0.75f : 0.0f;
        };
        k->litColour = [this, t] {
            if (proc.value(pidx(t, TP_MUTE)) >= 0.5f)
                return BLOOD_LIT;
            return proc.selTrack.load() == t ? TOXIC : ICE;
        };
        k->onDown = [this, t](const juce::ModifierKeys &) { trackKey(t); };
        buttons.push_back(k);
        channelParts.push_back(k);
    }
    studio = add<Studio>(*this, L::LINEUP.reduced(6.0f));
    studio->setVisible(proc.studio.load());

    /* ---- the head: volume, swing, tempo, TAP, STOPPAGE TIME */
    knobs.push_back(add<Knob>(*this, gidx(G_VOLUME), L::HEAD_KNOB_X[0], L::HEAD_Y, 38.0f, nextSeed()));
    knobs.push_back(add<Knob>(*this, gidx(G_SWING), L::HEAD_KNOB_X[1], L::HEAD_Y, 38.0f, nextSeed()));
    knobs.push_back(add<Knob>(*this, gidx(G_TEMPO), L::HEAD_KNOB_X[2], L::HEAD_Y, 34.0f, nextSeed()));
    modeBtn(L::HEAD_KEY_X[0], L::HEAD_Y, "TAP", [] { return false; }, [this] {
        auto now = toorclock::now();
        double dt = (double)(now - tapLast) / 1000.0;
        tapLast = now;
        if (dt > 0.2 && dt < 2.0) {
            tapAvg = tapAvg <= 0.0 ? dt : tapAvg * 0.6 + dt * 0.4;
            proc.setValue(gidx(G_TEMPO), juce::jlimit(0.0f, 1.0f, bpmToValue((float)(60.0 / tapAvg))));
            touched(gidx(G_TEMPO));
        } else
            tapAvg = 0.0;
    });
    /* FILL IN: STOPPAGE TIME's roll once; its EVERY: a click steps through 2, 4, 8, 16 bars and off */
    modeBtn(L::HEAD_KEY_X[1], L::HEAD_Y, "FILL\nIN", [this] { return proc.fillOnce.load() || proc.inFill.load(); }, [this] {
        proc.fillOnce = true;
        message("STOPPAGE TIME", "FILL NEXT BAR");
    }, BLOOD_LIT);
    {
        auto *b = add<Btn>(L::HEAD_KEY_X[2], L::HEAD_Y, 46.0f, 26.0f, "EVERY", nextSeed());
        b->tip = "FILL EVERY";
        b->colour = BLOOD_LIT;
        b->lit = [this] { return stepOf(gidx(G_FILL), proc.value(gidx(G_FILL))) > 0 ? 0.6f : 0.0f; };
        b->onDown = [this](const juce::ModifierKeys &) {
            int p = gidx(G_FILL);
            int s = (stepOf(p, proc.value(p)) + 1) % NFILL;
            proc.setValue(p, valueOf(p, s));
            touched(p);
        };
        buttons.push_back(b);
    }

    /* ---- the bench: the step keys' modes and the pattern, in a row over the step keys */
    float bx = L::BENCH_X0;
    auto nextX = [&bx](float gap = 0.0f) { float x = bx + gap; bx = x + L::BENCH_DX; return x; };
    modeBtn(nextX(), L::BENCH_Y, "STEP\nREC", [this] { return mode == M_STEP; }, [this] { mode = M_STEP; edit = E_NONE; message("STEP REC", "KEYS: STEPS"); }, BLOOD_LIT);
    modeBtn(nextX(), L::BENCH_Y, "PAD\nPLAY", [this] { return mode == M_PLAY; }, [this] { mode = M_PLAY; edit = E_NONE; message("PAD PLAY", "KEYS: DRUMS"); }, TOXIC);
    modeBtn(nextX(), L::BENCH_Y, "PAD\nREC", [this] { return proc.instRec.load(); }, [this] { proc.instRec = !proc.instRec.load(); message("PAD REC", proc.instRec.load() ? "ON" : "OFF"); }, BLOOD_LIT);
    auto editBtn = [&](float x, const juce::String &txt, Edit e, const char *what) {
        modeBtn(x, L::BENCH_Y, txt, [this, e] { return edit == e; }, [this, e, what] {
            edit = edit == e ? E_NONE : e;
            mode = M_STEP;
            message(what, edit == e ? "TAP THE STEPS" : "");
        }, TOXIC);
    };
    editBtn(nextX(), "PROB", E_PROB, "CHANCE");
    editBtn(nextX(), "HAT\nTRICK", E_SUB, "HAT TRICK");
    editBtn(nextX(), "OFFSIDE", E_OFFSIDE, "OFFSIDE");
    editBtn(nextX(L::BENCH_GAP), "LAST", E_LAST, "LAST STEP");
    modeBtn(nextX(), L::BENCH_Y, "COPY", [] { return false; }, [this] {
        proc.clip = proc.pattern().v[proc.curVar.load()];
        proc.clipFull = true;
        message("COPIED", juce::String("VARIATION ") + (char)('A' + proc.curVar.load()));
    });
    modeBtn(nextX(), L::BENCH_Y, "PASTE", [] { return false; }, [this] {
        if (!proc.clipFull)
            return message("NOTHING", "COPIED YET");
        auto p = proc.pattern();
        p.v[proc.curVar.load()] = proc.clip;
        proc.setPattern(p);
        message("PASTED", juce::String("TO VAR ") + (char)('A' + proc.curVar.load()));
    });
    modeBtn(nextX(), L::BENCH_Y, "CHAIN", [this] { return chainMode; }, [this] { chainMode = !chainMode; message("VARI CHAIN", chainMode ? "A-H: IN / OUT" : "A-H: SELECT"); }, TOXIC);
    modeBtn(nextX(), L::BENCH_Y, "CLEAR", [] { return false; }, [this] {
        auto p = proc.pattern();
        auto &v = p.v[proc.curVar.load()];
        int t = proc.selTrack.load();
        if (edit == E_ACCENT) {
            for (auto &a : v.accent)
                a = 0;
        } else
            for (auto &s : v.s[t])
                s = Step{};
        proc.setPattern(p);
        message("CLEARED", edit == E_ACCENT ? juce::String("ACCENTS") : juce::String(TR_SHORT[t]) + " STEPS");
    });
    modeBtn(nextX(), L::BENCH_Y, "MUTE", [this] { return muteMode; }, [this] { muteMode = !muteMode; message("MUTE", muteMode ? "KEYS: MUTES" : ""); }, BLOOD_LIT);
    modeBtn(nextX(L::BENCH_GAP), L::BENCH_Y, "RANDOM", [] { return false; }, [this] {
        /* the selected channel's steps thrown anew: denser for hats, sparser for toms and cymbals */
        auto p = proc.pattern();
        int t = proc.selTrack.load();
        auto &v = p.v[proc.curVar.load()];
        juce::Random r;
        float dens = t == T_CH ? 0.6f : (t == T_BD ? 0.3f : (t >= T_CC || t == T_LT || t == T_HT ? 0.12f : 0.22f));
        for (int s = 0; s < NSTEP; ++s) {
            v.s[t][s] = Step{};
            float bias = (t == T_BD && s % 4 == 0) ? 0.5f : 0.0f;
            if (r.nextFloat() < dens + bias) {
                v.s[t][s].on = 1;
                if (r.nextFloat() < 0.15f)
                    v.s[t][s].prob = 2;
                if ((t == T_CH || t == T_SD) && r.nextFloat() < 0.08f)
                    v.s[t][s].sub = 2;
            }
        }
        proc.setPattern(p);
        message("RANDOM", juce::String(TR_SHORT[t]) + " THROWN");
    });
    modeBtn(nextX(), L::BENCH_Y, "INIT\nSOUND", [] { return false; }, [this] {
        int t = proc.selTrack.load();
        for (int tp = 0; tp < NTP; ++tp)
            if (tp != TP_MUTE && pidx(t, tp) >= 0)
                proc.setValue(pidx(t, tp), tr::params()[(size_t)pidx(t, tp)].def);
        message("INIT", juce::String(TR_SHORT[t]) + " SOUND");
    });
    for (int v = 0; v < NVAR; ++v) {
        auto *b = add<Btn>(L::VAR_X0 + L::VAR_DX * (float)v, L::BENCH_Y, 36.0f, 26.0f, juce::String::charToString((juce::juce_wchar)('A' + v)), nextSeed());
        b->tip = "VARIATION";
        b->lit = [this, v] {
            auto p = proc.pattern();
            bool playingThis = proc.playing() && proc.varNow.load() == v;
            if (v == proc.curVar.load())
                return playingThis && (toorclock::now() / 250u) % 2u ? 0.55f : 1.0f;
            if (p.chain & (1u << v))
                return playingThis && (toorclock::now() / 250u) % 2u ? 0.3f : 0.6f;
            return p.v[v].empty() ? 0.0f : 0.15f;
        };
        b->litColour = [this, v] { return v == proc.curVar.load() ? BLOOD_LIT : TOXIC; };
        b->onDown = [this, v](const juce::ModifierKeys &) { varKey(v); };
        buttons.push_back(b);
    }

    /* ---- the right: the scoreboard (in the head), the selected channel's mixer, the track, STUDIO */
    display = add<Display>(L::DISPLAY.toNearestInt());
    const int CP[6] = {TP_CUTOFF, TP_RESO, TP_COMP, TP_PAN, TP_REV, TP_DLY};
    for (int i = 0; i < 6; ++i) {
        auto *k = add<Knob>(*this, pidx(proc.selTrack.load(), CP[i]), L::SEL_KNOB_X[i % 2], L::SEL_KNOB_Y[i / 2], KD_C, nextSeed());
        knobs.push_back(k);
    }
    modeBtn(L::SEL_KEY_X[0], L::SEL_KEY_Y, juce::String::fromUTF8("\xe2\x97\x80"), [] { return false; }, [this] { stepTrack(-1); });
    modeBtn(L::SEL_KEY_X[1], L::SEL_KEY_Y, juce::String::fromUTF8("\xe2\x96\xb6"), [] { return false; }, [this] { stepTrack(1); });
    modeBtn(L::SEL_KEY_X[2], L::SEL_KEY_Y, "ACHT\nNEUN", [this] {
        int t = proc.selTrack.load();
        return isLayer(t) ? proc.value(pidx(t, TP_MIX)) > 0.5f : proc.value(pidx(t, TP_MODEL)) >= 0.5f;
    }, [this] {
        int t = proc.selTrack.load();
        if (isLayer(t)) {
            float m = proc.value(pidx(t, TP_MIX));
            proc.setValue(pidx(t, TP_MIX), m < 0.25f ? 0.5f : (m < 0.75f ? 1.0f : 0.0f));
            touched(pidx(t, TP_MIX));
        } else {
            proc.setValue(pidx(t, TP_MODEL), proc.value(pidx(t, TP_MODEL)) >= 0.5f ? 0.0f : 1.0f);
            touched(pidx(t, TP_MODEL));
        }
    }, TOXIC);
    /* the sound engine of the selected channel: ENGINE steps ANALOG -> FM -> SAMPLE, FM TYPE the FM's seven types
     * (and switches to FM), SAMPLE loads a file (and switches to SAMPLE) */
    {
        auto engBtn = [this, &nextSeed](int i, const char *txt, std::function<bool()> isOn, std::function<void()> act) {
            auto *b = add<Btn>(L::ENG_X[i], L::ENG_Y, L::ENG_W, 26.0f, txt, nextSeed());
            b->colour = TOXIC;
            b->lit = [isOn] { return isOn() ? 1.0f : 0.0f; };
            b->onDown = [act](const juce::ModifierKeys &) { act(); };
            buttons.push_back(b);
        };
        engBtn(0, "ENGINE", [this] { return engineOf(proc.selTrack.load()) != ENG_ANALOG; }, [this] {
            int t = proc.selTrack.load();
            setEngine(t, (engineOf(t) + 1) % NENG);
        });
        engBtn(1, "FM TYPE", [this] { return engineOf(proc.selTrack.load()) == ENG_FM; }, [this] {
            int t = proc.selTrack.load(), p = pidx(t, TP_FMTYPE);
            if (engineOf(t) == ENG_FM)
                proc.setValue(p, valueOf(p, (stepOf(p, proc.value(p)) + 1) % NFM));
            setEngine(t, ENG_FM);
        });
        engBtn(2, "SAMPLE", [this] {
            int t = proc.selTrack.load();
            return engineOf(t) == ENG_SAMPLE && proc.sampleName(t).isNotEmpty();
        }, [this] { chooseSample(proc.selTrack.load()); });
    }
    modeBtn(L::SEL_KEY_X[3], L::SEL_KEY_Y, "SOUND", [this] { return proc.studio.load(); }, [this] {
        proc.studio = !proc.studio.load();
        studio->setVisible(proc.studio.load());
        for (auto *c : channelParts)
            c->setVisible(!proc.studio.load());
        repaint();
    }, TOXIC);

    /* ---- the bottom: transport, the step keys, MORPH */
    {
        auto *b = add<Btn>(L::KICK_X[0], L::STEP_Y, 44.0f, 44.0f, "KICK\nOFF", nextSeed());
        b->colour = TOXIC;
        b->tip = "KICK OFF";
        b->lit = [this] { return proc.playing() ? 1.0f : 0.0f; };
        b->onDown = [this](const juce::ModifierKeys &) {
            if (!proc.hostPlaying.load())
                proc.setInternalPlay(true);
        };
        buttons.push_back(b);
        auto *s = add<Btn>(L::KICK_X[1], L::STEP_Y, 44.0f, 44.0f, "TIME\nOUT", nextSeed());
        s->colour = BLOOD_LIT;
        s->tip = "TIME OUT";
        s->lit = [this] { return proc.playing() ? 0.0f : 0.35f; };
        s->onDown = [this](const juce::ModifierKeys &) { proc.setInternalPlay(false); };
        buttons.push_back(s);
    }
    for (int s = 0; s < NSTEP; ++s) {
        auto *k = add<Btn>(L::stepX(s), L::STEP_Y, 62.0f, 56.0f, "", nextSeed());   /* (big: the keys you play most) */
        k->tip = "SEQUENCER STEP";
        k->lit = [this, s] {
            const auto p = proc.pattern();
            const auto &v = p.v[proc.curVar.load()];
            const int t = proc.selTrack.load();
            const int now = proc.playing() && proc.varNow.load() == proc.curVar.load() ? proc.stepNow.load() : -1;
            if (mode == M_PLAY)
                return s < NTR && toorclock::now() < proc.flashUntil[s].load() ? 1.0f : (s < NTR ? 0.12f : 0.0f);
            float l = 0.0f;
            switch (edit) {
            case E_ACCENT: l = v.accent[s] ? 0.9f : 0.0f; break;
            case E_LAST: l = s < v.last[t] ? (s == v.last[t] - 1 ? 1.0f : 0.3f) : 0.0f; break;
            case E_PROB: l = v.s[t][s].on ? 0.2f + 0.2f * (float)v.s[t][s].prob : 0.0f; break;
            case E_SUB: l = v.s[t][s].on ? 0.25f + 0.25f * (float)(v.s[t][s].sub - 1) : 0.0f; break;
            case E_OFFSIDE: l = v.s[t][s].on ? 0.45f + 0.15f * (float)std::abs(v.s[t][s].nudge) : 0.0f; break;
            default: l = v.s[t][s].on ? 0.9f : 0.0f; break;
            }
            if (s == now)
                l = juce::jmax(l, 0.65f);
            return l;
        };
        k->litColour = [this, s] {
            const int now = proc.playing() && proc.varNow.load() == proc.curVar.load() ? proc.stepNow.load() : -1;
            if (mode == M_PLAY)
                return TOXIC;
            const auto p = proc.pattern();
            const auto &st = p.v[proc.curVar.load()].s[proc.selTrack.load()][s];
            if (s == now && !st.on)
                return ICE;
            switch (edit) {
            case E_ACCENT: return TOXIC;
            case E_PROB: return st.prob < 4 ? juce::Colour(0xffffb020) : stepColour();
            case E_SUB: return st.sub > 1 ? TOXIC : stepColour();
            case E_OFFSIDE: return st.nudge != 0 ? BLOOD_LIT : stepColour();
            default: return s == now ? juce::Colour(0xffd8fbff) : stepColour();
            }
        };
        k->onDown = [this, s](const juce::ModifierKeys &m) { stepKey(s, m); };
        buttons.push_back(k);
    }
    faders.push_back(add<Fader>(*this, gidx(G_MORPH), juce::Point<float>(L::MORPH_X0, L::MORPH_Y), juce::Point<float>(L::MORPH_X1, L::MORPH_Y), true,
                                nextSeed(), false, true));
    modeBtn((L::MORPH_X0 + L::MORPH_X1) * 0.5f, L::STORE_Y, "STORE\nMORPH", [this] { return proc.morphStored(); }, [this] {
        proc.storeMorph();
        message("MORPH TARGET", "STORED");
    }, BLOOD_LIT);
    for (auto *c : channelParts)
        c->setVisible(!proc.studio.load());
}

/* ------------------------------------------------------------------------------------ the keys */
void Panel::stepKey(int s, const juce::ModifierKeys &mods)
{
    if (mode == M_PLAY) {
        if (s < NTR) {
            proc.hit(s, mods.isShiftDown() ? 1.0f : 0.85f);
            proc.flashUntil[s] = toorclock::now() + 90;
        }
        return;
    }
    auto p = proc.pattern();
    auto &v = p.v[proc.curVar.load()];
    const int t = proc.selTrack.load();
    Step &st = v.s[t][s];
    juce::String what;
    switch (edit) {
    case E_ACCENT:
        v.accent[s] = v.accent[s] ? 0 : 1;
        what = juce::String("ACCENT ") + juce::String(s + 1) + (v.accent[s] ? " ON" : " OFF");
        break;
    case E_LAST:
        v.last[t] = (uint8_t)(s + 1);
        what = juce::String(TR_SHORT[t]) + " LAST " + juce::String(s + 1);
        break;
    case E_PROB:
        if (!st.on)
            st.on = 1, st.prob = 4;
        else
            st.prob = (uint8_t)(st.prob == 1 ? 4 : st.prob - 1);
        what = juce::String(TR_SHORT[t]) + " " + juce::String(s + 1) + ": " + juce::String(st.prob * 25) + "%";
        break;
    case E_SUB:
        if (!st.on)
            st.on = 1, st.sub = 1;
        st.sub = (uint8_t)(st.sub % 4 + 1);
        what = juce::String(TR_SHORT[t]) + " " + juce::String(s + 1) + ": X" + juce::String(st.sub);
        break;
    case E_OFFSIDE: {
        if (!st.on)
            st.on = 1;
        /* early, early-ish, on time, late-ish, late, and round again (shift: the other way) */
        static const int8_t ORDER[5] = {0, 2, 3, -3, -2};
        int i = 0;
        for (int k = 0; k < 5; ++k)
            if (ORDER[k] == st.nudge)
                i = k;
        i = (i + (mods.isShiftDown() ? 4 : 1)) % 5;
        st.nudge = ORDER[i];
        what = juce::String(TR_SHORT[t]) + " " + juce::String(s + 1) + ": " + (st.nudge == 0 ? juce::String("ON TIME") : (st.nudge < 0 ? "EARLY " : "LATE ") + juce::String(std::abs(st.nudge)));
        break;
    }
    default:
        st.on = st.on ? 0 : 1;   /* (off: its chance, hits and timing wait for it, as in SEQ; CLEAR wipes them) */
        what = juce::String(TR_SHORT[t]) + " STEP " + juce::String(s + 1) + (st.on ? " ON" : " OFF");
        break;
    }
    proc.setPattern(p);
    message(juce::String("VAR ") + (char)('A' + proc.curVar.load()), what);
}

void Panel::trackKey(int t)
{
    if (muteMode) {
        int p = pidx(t, TP_MUTE);
        proc.setValue(p, proc.value(p) >= 0.5f ? 0.0f : 1.0f);
        message(TR_NAME[t], proc.value(p) >= 0.5f ? "MUTED" : "ON");
        return;
    }
    /* a muted channel (its key blinks red, muted here or in the SEQ view): its key brings it back */
    if (int p = pidx(t, TP_MUTE); proc.value(p) >= 0.5f) {
        proc.setValue(p, 0.0f);
        message(TR_NAME[t], "ON");
    }
    selectTrack(t);
}

/* the arrows: the next channel as the mixer shows them, left to right */
void Panel::stepTrack(int d)
{
    auto place = [](int t) { return isLayer(t) ? t : NLAYER + L::singlePos(t); };
    const int want = (place(proc.selTrack.load()) + d + NTR) % NTR;
    for (int t = 0; t < NTR; ++t)
        if (place(t) == want)
            return selectTrack(t);
}

void Panel::bindChannel(int t)
{
    if (t == boundTo)
        return;
    boundTo = t;
    const int CP[6] = {TP_CUTOFF, TP_RESO, TP_COMP, TP_PAN, TP_REV, TP_DLY};
    for (auto *k : knobs)
        for (int c = 0; c < 6; ++c)
            if (tr::params()[(size_t)k->pidx].track >= 0 && tr::params()[(size_t)k->pidx].tp == CP[c] && k->getParentComponent() == this)
                k->rebind(pidx(t, CP[c]));
}

void Panel::selectTrack(int t)
{
    proc.selTrack = t;
    bindChannel(t);
    if (studio)
        studio->repaint();
    message(TR_NAME[t], engineText(t));
}

void Panel::varKey(int v)
{
    auto p = proc.pattern();
    if (chainMode) {
        uint8_t c = (uint8_t)(p.chain ^ (1u << v));
        if (c == 0)
            c = (uint8_t)(1u << v);
        p.chain = c;
        proc.setPattern(p);
        juce::String s;
        for (int k = 0; k < NVAR; ++k)
            if (c & (1u << k))
                s << (char)('A' + k);
        message("CHAIN", s);
        return;
    }
    proc.curVar = v;
    if (!(p.chain & (1u << v)) || p.chain != (1u << v)) {
        /* a plain click: this variation alone plays (CHAIN builds a row of them) */
        p.chain = (uint8_t)(1u << v);
        proc.setPattern(p);
    }
    message(juce::String("VARIATION ") + (char)('A' + v), p.v[v].empty() ? "EMPTY" : "");
}

void Panel::touched(int param)
{
    if (param == gidx(G_TEMPO))
        proc.ownTempo.store(true);
    lastTouch = param;
    lastTouchAt = toorclock::now();
}

int Panel::engineOf(int t) const { return stepOf(pidx(t, TP_ENGINE), proc.value(pidx(t, TP_ENGINE))); }

juce::String Panel::engineText(int t) const
{
    switch (engineOf(t)) {
    case ENG_FM: {
        int p = pidx(t, TP_FMTYPE);
        return juce::String("FM ") + FM_NAME[stepOf(p, proc.value(p))];
    }
    case ENG_SAMPLE: {
        auto n = proc.sampleName(t);
        return n.isEmpty() ? juce::String("NO SAMPLE LOADED") : n.toUpperCase().substring(0, 18);
    }
    default:
        return isLayer(t) ? "ACHT + NEUN LAYER" : (proc.value(pidx(t, TP_MODEL)) >= 0.5f ? "NEUN MODEL" : "ACHT MODEL");
    }
}

void Panel::setEngine(int t, int e)
{
    int p = pidx(t, TP_ENGINE);
    proc.setValue(p, valueOf(p, e));
    message(TR_NAME[t], engineText(t));
}

void Panel::chooseSample(int t)
{
    chooser = std::make_unique<juce::FileChooser>(juce::String("A sample for ") + TR_NAME[t], juce::File(proc.samplePath[t]).getParentDirectory(),
                                                  "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    juce::Component::SafePointer<Panel> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self, t](const juce::FileChooser &fc) {
        if (self == nullptr)
            return;
        auto f = fc.getResult();
        if (f == juce::File())
            return;
        if (self->proc.loadSample(t, f))
            self->setEngine(t, ENG_SAMPLE);
        else
            self->message(TR_NAME[t], "NOT A SOUND FILE");
    });
}

void Panel::message(const juce::String &a, const juce::String &b)
{
    msgA = a;
    msgB = b;
    msgUntil = toorclock::now() + 1800;
}

void Panel::poll()
{
    const bool moving = sharp.moving || dfui::inMotion();
    if (wasMoving && !moving)
        repaint();
    wasMoving = moving;
    for (auto *b : buttons)
        b->update();
    if (studio != nullptr && studio->isVisible() != proc.studio.load()) {
        studio->setVisible(proc.studio.load());
        for (auto *c : channelParts)
            c->setVisible(!proc.studio.load());
    }
    bindChannel(proc.selTrack.load());   /* (also when SEQ, a MIDI map or a loaded project chose the channel) */
    /* the scoreboard: the variation and the tempo; what was touched last (or the last message); the score */
    const auto now = toorclock::now();
    const int var = proc.playing() ? proc.varNow.load() : proc.curVar.load();
    juce::String l1 = juce::String::charToString((juce::juce_wchar)('A' + var)) + juce::String(proc.selTrack.load() + 1).paddedLeft('0', 2).substring(1) + " " +
                      juce::String(proc.bpmNow.load(), 1) + "BPM";
    l1 = juce::String::charToString((juce::juce_wchar)('A' + var)) + " " + TR_SHORT[proc.selTrack.load()] + " " + juce::String(proc.bpmNow.load(), 1);
    juce::String l2, l3;
    if (now < msgUntil) {
        l2 = msgA;
        l3 = msgB;
    } else if (lastTouch >= 0 && now - lastTouchAt < 2500) {
        const ParamDef &d = tr::params()[(size_t)lastTouch];
        char b[48];
        paramText(lastTouch, proc.value(lastTouch), b, (int)sizeof b);
        juce::String nm = d.track >= 0 ? juce::String(TR_SHORT[d.track]) + " " + d.label : juce::String(d.name).toUpperCase();
        if (d.track < 0 && d.tp >= G_MFX_C1 && d.tp <= G_MFX_C3) {
            int ty = stepOf(gidx(G_MFX_TYPE), proc.value(gidx(G_MFX_TYPE)));
            nm = juce::String(MFX_NAME[ty]).substring(0, 5) + " " + MFX_CTRL[ty][d.tp - G_MFX_C1];
        }
        l2 = nm;
        l3 = juce::String(b).toUpperCase();
    } else {
        l2 = proc.playing() ? juce::String("BAR ") + juce::String(proc.barNow.load() + 1) : juce::String("READY");
        l3 = juce::String("SCORE ") + juce::String(proc.score.load()) + ":0";
    }
    if (proc.goalAt.load() != goalSeen) {
        goalSeen = proc.goalAt.load();
        goalUntil = now + 2200;
    }
    bool goal = now < goalUntil && proc.playing();
    float phase = goal ? (float)(goalUntil - now) / 1000.0f : 0.0f;
    if (goal)
        l3 = juce::String(proc.score.load()) + ":0";
    display->show(l1.substring(0, 22), l2.substring(0, 22), l3.substring(0, 22), goal, phase);
}

/* ------------------------------------------------------------------------------------ the picture */
namespace
{
/* the logo: TOOOR! in a wide slanted 80s face - a blood red outline, a black one inside it, the letters in chrome
 * with the horizon line, and the cuts across their lower half */
void drawLogo(juce::Graphics &g, float cx, float cy, float height)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(font(height, true), "TOOOR!", 0.0f, 0.0f);
    juce::Path p;
    ga.createPath(p);
    auto bb = p.getBounds();
    /* wide and slanted */
    p.applyTransform(juce::AffineTransform::translation(-bb.getCentreX(), -bb.getCentreY())
                         .followedBy(juce::AffineTransform(1.35f, -0.28f, 0.0f, 0.0f, 1.0f, 0.0f))
                         .rotated(-0.022f)
                         .translated(cx, cy));
    auto r = p.getBounds();
    /* a sticker, die-cut round the letters: its thin shadow, the vinyl's off-white edge catching the lamp */
    auto cutEdge = [&](float width, juce::Colour c, float dx, float dy) {
        g.setColour(c);
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(dx, dy));
    };
    cutEdge(13.6f, juce::Colour(0x38000000), 1.6f, 2.2f);
    cutEdge(12.8f, juce::Colour(0x70000000), 0.8f, 1.1f);
    cutEdge(12.4f, juce::Colour(0xfff2efe6), -0.3f, -0.35f);
    cutEdge(12.2f, juce::Colour(0xffc9c4b8), 0.1f, 0.15f);
    g.setColour(BLOOD);
    g.strokePath(p, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xff0a0810));
    g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient cg(juce::Colour(0xfff2f8ff), r.getX(), r.getY(), juce::Colour(0xff6f86b0), r.getX(), r.getBottom(), false);
    cg.addColour(0.48, juce::Colour(0xffd8e4f4));
    cg.addColour(0.50, juce::Colour(0xff3c4a6e));
    cg.addColour(0.75, juce::Colour(0xff8ea6cc));
    g.setGradientFill(cg);
    g.fillPath(p);
    g.saveState();
    g.reduceClipRegion(p);
    g.setColour(juce::Colour(0xff0a0810));
    for (int k = 0; k < 3; ++k) {
        float y = r.getY() + r.getHeight() * (0.62f + 0.12f * (float)k);
        g.fillRect(r.getX() - 5.0f, y, r.getWidth() + 10.0f, 0.9f + 0.5f * (float)k);
    }
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.fillRect(r.getX(), r.getY() + 2.0f, r.getWidth(), 1.0f);
    g.restoreState();
}

/* swtdr34mz's plaque: a small black badge screwed on, its cyan oscilloscope */
void drawBadge(juce::Graphics &g, juce::Rectangle<float> b)
{
    g.setColour(juce::Colour(0x90000000));
    g.fillRoundedRectangle(b.translated(1.5f, 2.5f), 4.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff26262c), b.getX(), b.getY(), juce::Colour(0xff0c0c10), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(b.reduced(0.6f), 4.0f, 0.8f);
    for (float sx : {b.getX() + 7.0f, b.getRight() - 7.0f}) {
        drawPart(g, "screw1", juce::Rectangle<float>(13.0f, 13.0f).withCentre({sx, b.getCentreY()}));
    }
    auto scope = b.reduced(14.0f, 6.0f).removeFromLeft(b.getHeight() * 1.5f);
    g.setColour(juce::Colour(0xff020608));
    g.fillRoundedRectangle(scope, 2.0f);
    g.setColour(CYAN.withAlpha(0.12f));
    for (int i = 1; i < 4; ++i) {
        g.drawLine(scope.getX() + scope.getWidth() * (float)i / 4.0f, scope.getY(), scope.getX() + scope.getWidth() * (float)i / 4.0f, scope.getBottom(), 0.5f);
        g.drawLine(scope.getX(), scope.getY() + scope.getHeight() * (float)i / 4.0f, scope.getRight(), scope.getY() + scope.getHeight() * (float)i / 4.0f, 0.5f);
    }
    juce::Path tr_;
    for (int i = 0; i <= 60; ++i) {
        float u = (float)i / 60.0f;
        float v = std::sin(u * 6.2832f * 2.0f) * 0.6f * std::exp(-u * 0.9f) + std::sin(u * 6.2832f * 7.0f) * 0.15f;
        float x = scope.getX() + 2.0f + u * (scope.getWidth() - 4.0f), y = scope.getCentreY() - v * scope.getHeight() * 0.42f;
        if (i == 0)
            tr_.startNewSubPath(x, y);
        else
            tr_.lineTo(x, y);
    }
    g.setColour(CYAN.withAlpha(0.25f));
    g.strokePath(tr_, juce::PathStrokeType(3.0f));
    g.setColour(CYAN);
    g.strokePath(tr_, juce::PathStrokeType(1.1f));
    auto tx = b.reduced(10.0f, 4.0f).withTrimmedLeft(scope.getWidth() + 10.0f);
    g.setColour(CYAN);
    g.setFont(font(12.5f, true));
    g.drawText("swtdr34mz", tx.removeFromTop(tx.getHeight() * 0.55f), juce::Justification::centredLeft, false);
    g.setColour(ICE_SOFT);
    g.setFont(font(9.0f, true));
    g.drawText("SWTD AUDIO", tx, juce::Justification::centredLeft, false);
}
} // namespace

juce::Image Panel::makeBackground(juce::Rectangle<float> area, float sc)
{
    std::vector<juce::Point<float>> hot;
    for (auto *k : knobs)
        hot.push_back(k->getBounds().toFloat().getCentre());
    for (auto *b : buttons)
        hot.push_back(b->getBounds().toFloat().getCentre());
    auto &zs = dfui::faceZones();
    zs.base[0] = 0.15f, zs.base[1] = 0.14f, zs.base[2] = 0.215f;
    zs.zoneColour[0] = 0.60f, zs.zoneColour[1] = 0.655f, zs.zoneColour[2] = 0.735f;
    zs.zones.clear();
    zs.zones.push_back({L::FX_RECT, {0, 0, 0}});
    zs.zones.push_back({L::LINEUP, {0, 0, 0}});
    juce::Image img = dfui::renderFace((float)W, (float)H, sc, hot, area);
    dfui::addFingerprints(img, sc, {{1480, 840}, {120, 870}, {520, 875}, {900, 885}, {1430, 420}, {600, 300}, {980, 600},
                                    {120, 600}, {1250, 620}, {420, 70}}, 1010u, area.getTopLeft());

    juce::Image ink(juce::Image::ARGB, img.getWidth(), img.getHeight(), true);
    {
        juce::Graphics g(ink);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        /* the head: the logo, the name; the scoreboard sits in the middle (a component) */
        drawLogo(g, L::LOGO_X, L::LOGO_Y, 40.0f);
        text(g, "RHYTHM  STRIKER", L::NAME_X, L::LOGO_Y - 12.0f, 14.0f, ICE, true, 260.0f);
        text(g, "TEN-CHANNEL ANALOG RHYTHM UNIT", L::NAME_X, L::LOGO_Y + 16.0f, 10.0f, ICE_SOFT, true, 300.0f);
        const char *HEADL[3] = {"VOLUME", "SWING", "TEMPO"};
        for (int i = 0; i < 3; ++i)
            label(g, HEADL[i], L::HEAD_KNOB_X[i], L::HEAD_Y + 33.0f, 10.0f, 70.0f);
        label(g, "STOPPAGE TIME", (L::HEAD_KEY_X[1] + L::HEAD_KEY_X[2]) * 0.5f, L::HEAD_Y - 24.0f, 9.5f, 140.0f);
        auto bar = [&](juce::Rectangle<float> r, const juce::String &s, juce::Colour c, float size) {
            g.setColour(c);
            g.fillRect(r);
            text(g, s, r.getCentreX(), r.getCentreY(), size, juce::Colour(0xfff4ece2), true, r.getWidth());
        };
        /* the effects' column: the groups' bars, the knobs' names */
        for (int i = 0; i < 5; ++i)
            bar(L::fxTab(i), FX_GROUP[i], BLOOD, 10.5f);
        const char *FXL[] = {"LEVEL", "LEVEL", "TIME", "LEVEL", "TIME", "FEEDBACK", "CTRL 1", "CTRL 2", "CTRL 3", "FILTER", "DRIVE"};
        for (int i = 0; i < (int)(sizeof(L::FX_KNOBS) / sizeof(L::FX_KNOBS[0])); ++i)
            label(g, FXL[i], L::fxX(L::FX_KNOBS[i].group, L::FX_KNOBS[i].col), L::FX_Y0[L::FX_KNOBS[i].group] + L::FX_KNOB_DY + KD_TOP * 0.5f + 11.0f, 9.5f, 62.0f);
        /* the line-up: the channels' bars and knob names */
        for (int t = 0; t < NTR; ++t) {
            if (isLayer(t)) {
                bar(L::layerTab(t), TR_NAME[t], BLOOD, 11.0f);
                const char *A[3] = {"TUNE", "DECAY", "MIX"};
                for (int c = 0; c < 3; ++c) {
                    label(g, A[c], L::layerKnobX(t, c), L::LAYER_ROW[0] + KD * 0.5f + 12.0f, 10.0f, 66.0f);
                    const char *n = ctrlName(t, c);
                    label(g, n, L::layerKnobX(t, c), L::LAYER_ROW[1] + KD * 0.5f + 12.0f, n[0] != 0 && std::strlen(n) > 6 ? 9.0f : 10.0f, 70.0f);
                }
                text(g, "ACHT", L::layerKnobX(t, 2) - 17.0f, L::LAYER_ROW[0] - KD * 0.5f - 6.0f, 7.5f, NIGHT_SOFT, true, 32.0f);
                text(g, "NEUN", L::layerKnobX(t, 2) + 17.0f, L::LAYER_ROW[0] - KD * 0.5f - 6.0f, 7.5f, NIGHT_SOFT, true, 32.0f);
            } else {
                bar(L::singleTab(t), TR_NAME[t], BLOOD.darker(0.25f), 9.5f);
                const char *A[3] = {"TUNE", "DECAY", ctrlName(t, 0)};
                for (int c = 0; c < 3; ++c)
                    label(g, A[c], L::singleKnobX(t, c), L::SINGLE_ROW + KD_S * 0.5f + 11.0f, 8.5f, 48.0f);
            }
        }
        /* the mixer: one bar over the ten faders, their slots and scales */
        bar(L::MIXER_TAB, "MIXER", NIGHT_SOFT, 10.5f);
        for (int t = 0; t < NTR; ++t) {
            const float cx = L::faderX(t);
            g.setColour(juce::Colours::white.withAlpha(0.24f));
            g.fillRoundedRectangle(cx - 3.4f, L::FADER_Y0 - 4.0f, 7.4f, L::FADER_Y1 - L::FADER_Y0 + 9.2f, 2.6f);
            g.setColour(juce::Colour(0xff0a0a10));
            g.fillRoundedRectangle(cx - 3.0f, L::FADER_Y0 - 4.6f, 6.0f, L::FADER_Y1 - L::FADER_Y0 + 9.0f, 2.4f);
            g.setColour(juce::Colour(0xff2a2c36));
            g.fillRect(cx - 0.6f, L::FADER_Y0 - 2.0f, 1.2f, L::FADER_Y1 - L::FADER_Y0 + 4.0f);
            g.setColour(NIGHT);
            for (int k = 0; k <= 10; ++k) {
                float y = L::FADER_Y0 + (L::FADER_Y1 - L::FADER_Y0) * (float)k / 10.0f;
                float wd = (k % 5 == 0) ? 7.0f : 4.5f;
                g.drawLine(cx - 9.0f - wd, y, cx - 9.0f, y, 0.9f);
                g.drawLine(cx + 9.0f, y, cx + 9.0f + wd * 0.6f, y, 0.7f);
            }
        }
        /* the knobs' scales on the steel and the enamel */
        for (auto *k : knobs) {
            auto c = k->getBounds().toFloat().getCentre();
            float r0 = k->d * 0.5f + 3.0f;
            if (k->getParentComponent() != this)
                continue;
            g.setColour(inkAt(c.x, c.y).withAlpha(0.85f));
            for (int q = 0; q <= 10; ++q) {
                float a = ((float)q / 10.0f * 2.0f - 1.0f) * KNOB_ARC;
                float r1 = r0 + ((q == 0 || q == 5 || q == 10) ? 3.6f : 2.2f);
                g.drawLine(c.x + std::sin(a) * r0, c.y + 1.0f - std::cos(a) * r0, c.x + std::sin(a) * r1, c.y + 1.0f - std::cos(a) * r1, 0.9f);
            }
        }
        /* the right: the selected channel */
        bar(L::SEL_TAB, "SELECTED CHANNEL", BLOOD, 10.0f);
        const char *CL[6] = {"C1 CUTOFF", "C2 RESO", "C3 COMP", "C4 PAN", "C5 REV", "C6 DLY"};
        for (int i = 0; i < 6; ++i)
            label(g, CL[i], L::SEL_KNOB_X[i % 2], L::SEL_KNOB_Y[i / 2] + KD_C * 0.5f + 12.0f, 9.5f, 90.0f);
        label(g, "TRACK", (L::SEL_KEY_X[0] + L::SEL_KEY_X[1]) * 0.5f, L::SEL_KEY_Y - 22.0f, 9.5f, 80.0f);
        label(g, "SOUND ENGINE", L::ENG_X[1], L::ENG_Y - 24.0f, 9.5f, 160.0f);
        drawBadge(g, L::BADGE);
        /* the bench: what the keys do, the pattern, the channel, the variations */
        label(g, "STEP KEYS", L::BENCH_X0 + L::BENCH_DX * 2.5f, L::BENCH_Y - 24.0f, 9.5f, 140.0f);
        label(g, "PATTERN", L::BENCH_X0 + L::BENCH_GAP + L::BENCH_DX * 8.5f, L::BENCH_Y - 24.0f, 9.5f, 140.0f);
        label(g, "CHANNEL", L::BENCH_X0 + L::BENCH_GAP * 2.0f + L::BENCH_DX * 12.5f, L::BENCH_Y - 24.0f, 9.5f, 140.0f);
        label(g, "VARIATION", L::VAR_X0 + L::VAR_DX * 3.5f, L::BENCH_Y - 24.0f, 9.5f, 140.0f);
        for (int k = 0; k < 4; ++k) {
            g.setColour(k % 2 == 0 ? BLOOD : NIGHT_SOFT);
            g.drawLine(30.0f, L::RULE_Y + (float)k * 4.0f, (float)W - 30.0f, L::RULE_Y + (float)k * 4.0f, 1.0f);
        }
        /* MORPH */
        label(g, "MORPH", (L::MORPH_X0 + L::MORPH_X1) * 0.5f, L::MORPH_Y - 40.0f, 10.5f, 80.0f);
        {
            /* the slot as the mixer's: cut into the panel, its lower lip catching the light, a groove inside; the
               scale above (every quarter longer, the middle longest) and below */
            const float x0 = L::MORPH_X0, x1 = L::MORPH_X1, y = L::MORPH_Y, ln = x1 - x0;
            g.setColour(juce::Colours::white.withAlpha(0.22f));
            g.fillRoundedRectangle(x0 - 4.0f, y - 3.0f, ln + 9.2f, 7.4f, 2.6f);
            g.setColour(juce::Colour(0xff0a0a10));
            g.fillRoundedRectangle(x0 - 4.6f, y - 3.4f, ln + 9.0f, 6.0f, 2.4f);
            g.setColour(juce::Colour(0xff2a2c36));
            g.fillRect(x0 - 2.0f, y - 0.6f, ln + 4.0f, 1.2f);
            for (int k = 0; k <= 16; ++k) {
                float x = x0 + ln * (float)k / 16.0f;
                float wd = k == 8 ? 9.0f : (k % 4 == 0 ? 6.5f : 4.0f);
                g.setColour(k % 4 == 0 ? ICE : ICE_SOFT);
                g.drawLine(x, y - 12.0f - wd, x, y - 12.0f, k % 4 == 0 ? 1.0f : 0.7f);
                g.drawLine(x, y + 12.0f, x, y + 12.0f + wd * 0.6f, 0.7f);
            }
        }
        text(g, "A", L::MORPH_X0 - 24.0f, L::MORPH_Y, 11.0f, ICE, true, 16.0f);
        text(g, "B", L::MORPH_X1 + 24.0f, L::MORPH_Y, 11.0f, ICE, true, 16.0f);
        /* the step keys: the numbers (each fourth in a red box), the drums for PAD PLAY */
        for (int s = 0; s < NSTEP; ++s) {
            float x = L::stepX(s);
            if (s % 4 == 0) {
                g.setColour(BLOOD);
                g.fillRect(x - 10.0f, L::STEP_NUM_Y - 8.0f, 20.0f, 16.0f);
                text(g, juce::String(s + 1), x, L::STEP_NUM_Y, 11.0f, juce::Colour(0xfff4ece2), true, 30.0f);
            } else
                text(g, juce::String(s + 1), x, L::STEP_NUM_Y, 11.0f, ICE, true, 30.0f);
            if (s < NTR)
                text(g, TR_SHORT[s], x, L::STEP_NAME_Y, 9.5f, ICE_SOFT, true, 40.0f);
        }
        text(g, "PAD PLAY:", L::stepX(0) - 60.0f, L::STEP_NAME_Y, 9.0f, ICE_SOFT, true, 80.0f);
        text(g, "KICK OFF / TIME OUT", (L::KICK_X[0] + L::KICK_X[1]) * 0.5f, L::STEP_NUM_Y, 9.0f, ICE, true, 140.0f);
        text(g, "STEP SEQUENCER", L::SEQ_LABEL_X, L::STEP_NAME_Y, 9.5f, ICE_SOFT, true, 160.0f);
        /* the maker */
        text(g, "SWTDR34MZ", L::MAKER.x, L::MAKER.y, 11.5f, ICE, true, 120.0f);
    }
    {
        /* the print's wear: thinner where fingers rub, never gone */
        juce::Image::BitmapData bd(ink, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < ink.getHeight(); ++y)
            for (int x = 0; x < ink.getWidth(); ++x) {
                auto c = bd.getPixelColour(x, y);
                if (c.getAlpha() == 0)
                    continue;
                float ux = area.getX() + (float)x / sc, uy = area.getY() + (float)y / sc;
                float n = 0.5f + 0.5f * std::sin(ux * 0.11f + std::sin(uy * 0.07f) * 3.0f) * std::sin(uy * 0.13f + ux * 0.02f);
                int px = (int)(ux * 2.0f), py = (int)(uy * 2.0f);
                float speck = (float)((juce::uint32)((juce::uint32)px * 73856093u ^ (juce::uint32)py * 19349663u) % 1000u) / 1000.0f;
                float keep = 0.9f + 0.1f * n - (speck > 0.996f ? 0.35f : 0.0f);
                bd.setPixelColour(x, y, c.withMultipliedAlpha(juce::jlimit(0.3f, 1.0f, keep)));
            }
    }
    juce::Graphics g(img);
    g.drawImageAt(ink, 0, 0);
    g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
    {
        /* the screws */
        juce::Random r(77);
        for (auto p : {juce::Point<float>(20, 20), {580, 20}, {1020, 20}, {1580, 20}, {20, 968}, {580, 968}, {1020, 968}, {1580, 968}}) {
            drawPart(g, "screw" + juce::String(r.nextInt(3)), juce::Rectangle<float>(30.0f, 30.0f).withCentre(p));
        }
        /* the dirt round each knob's foot, uneven */
        uint32_t ds = 555u;
        for (auto *k : knobs) {
            if (k->getParentComponent() != this)
                continue;
            auto c = k->getBounds().toFloat().getCentre();
            float rad = k->d * 0.5f;
            float j = dfui::jitter(ds, 1), q = dfui::jitter(ds, 2);
            ds = ds * 1664525u + 1013904223u;
            bool steel = onSteel(c.x, c.y);
            juce::Colour dirt = steel ? juce::Colour::fromFloatRGBA(0.18f, 0.17f, 0.16f, 0.0f) : juce::Colour::fromFloatRGBA(0.55f, 0.56f, 0.6f, 0.0f);
            juce::ColourGradient cg(dirt, c.x + j * 2.0f, c.y + q * 2.0f, dirt, c.x + j * 2.0f + rad + 8.0f, c.y, true);
            cg.addColour(rad / (rad + 8.0f), dirt.withAlpha(0.0f));
            cg.addColour((rad + 1.5f) / (rad + 8.0f), dirt.withAlpha((steel ? 0.28f : 0.14f) * (0.7f + 0.3f * j)));
            g.setGradientFill(cg);
            g.fillEllipse(juce::Rectangle<float>((rad + 8.0f) * 2.0f, (rad + 8.0f) * 2.0f).withCentre(c.translated(j * 2.0f, q * 2.0f)));
        }
    }
    dfui::drawScratches(g, L::LINEUP, 14, 4321u, true);
    dfui::drawScratches(g, L::FX_RECT, 6, 4322u, true);
    dfui::drawScratches(g, {0.0f, 0.0f, (float)W, (float)H}, 24, 1234u, false);
    /* dust: specks between the parts only (none lies on a knob or a key: those are drawn over it) */
    dfui::drawDust(g, {0.0f, 0.0f, (float)W, (float)H}, 130, 1234u, sc);
    return img;
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f))
        dfui::markMotion();
    lastDensity = density;
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground({0.0f, 0.0f, (float)W, (float)H}, full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    sharp.draw(g, density, bgScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({0.0f, 0.0f, (float)W, (float)H});
        auto img = makeBackground(part, juce::jmin(zd, 6.0f));
        zg.drawImage(img, part);
    }, dfui::inMotion());
}

std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    auto tabOf = [](juce::Rectangle<float> r, const char *name, float size) {
        return szoom::tabFor(name, font(size, true), r.getX(), r.getY(), r.getHeight(), juce::Justification::horizontallyCentred, r.getWidth());
    };
    for (int i = 0; i < 5; ++i) {
        auto r = L::fxTab(i);
        v.push_back({juce::Rectangle<float>(r.getX() - 4.0f, r.getY() - 2.0f, r.getWidth() + 8.0f, 104.0f), tabOf(r, FX_GROUP[i], 10.5f * PRINT)});
    }
    for (int t = 0; t < NTR; ++t) {
        auto r = isLayer(t) ? L::layerTab(t) : L::singleTab(t);
        auto area = isLayer(t) ? juce::Rectangle<float>(r.getX() - 4.0f, r.getY() - 4.0f, r.getWidth() + 8.0f, 196.0f)
                               : juce::Rectangle<float>(r.getX() - 4.0f, r.getY() - 4.0f, r.getWidth() + 8.0f, 106.0f);
        v.push_back({area, tabOf(r, TR_NAME[t], (isLayer(t) ? 11.0f : 9.5f) * PRINT)});
    }
    v.push_back({juce::Rectangle<float>(320.0f, 490.0f, 956.0f, 204.0f), tabOf(L::MIXER_TAB, "MIXER", 10.5f * PRINT)});
    v.push_back({juce::Rectangle<float>(1300.0f, 164.0f, 274.0f, 486.0f), tabOf(L::SEL_TAB, "SELECTED CHANNEL", 10.0f * PRINT)});
    v.push_back({juce::Rectangle<float>(28.0f, 708.0f, 1544.0f, 200.0f),
                 szoom::tabFor("STEP SEQUENCER", font(9.5f * PRINT, true), L::SEQ_LABEL_X - 80.0f, L::STEP_NAME_Y - 9.0f, 18.0f,
                               juce::Justification::horizontallyCentred, 160.0f)});
    return v;
}

/* ------------------------------------------------------------------------------------ the checks */
std::vector<juce::Rectangle<float>> Panel::controlBounds() const
{
    std::vector<juce::Rectangle<float>> v;
    for (auto *k : knobs)
        if (k->getParentComponent() == this)
            v.push_back(juce::Rectangle<float>(k->d, k->d).withCentre(k->getBounds().toFloat().getCentre()));
    for (auto *f : faders)
        v.push_back(juce::Rectangle<float>(f->a, f->b).expanded(f->horizontal ? 4.0f : 5.0f, f->horizontal ? 5.0f : 4.0f));
    for (auto *b : buttons)
        v.push_back(juce::Rectangle<float>(b->w, b->h).withCentre(b->getBounds().toFloat().getCentre()));
    v.push_back(display->getBounds().toFloat());
    return v;
}

std::vector<juce::String> Panel::overlaps() const
{
    std::vector<juce::Rectangle<float>> labels;
    {
        printed = &labels;
        const_cast<Panel *>(this)->makeBackground({0.0f, 0.0f, 8.0f, 8.0f}, 1.0f);
        printed = nullptr;
    }
    auto ctl = controlBounds();
    std::vector<juce::String> out;
    auto name = [](const juce::Rectangle<float> &r) { return r.toNearestInt().toString(); };
    for (size_t i = 0; i < ctl.size(); ++i)
        for (size_t k = i + 1; k < ctl.size(); ++k)
            if (ctl[i].reduced(1.0f).intersects(ctl[k].reduced(1.0f)))
                out.push_back("control " + name(ctl[i]) + " / control " + name(ctl[k]));
    for (auto &l : labels)
        for (auto &c : ctl)
            if (l.reduced(1.0f).intersects(c.reduced(1.0f)))
                out.push_back("label " + name(l) + " / control " + name(c));
    for (size_t i = 0; i < labels.size(); ++i)
        for (size_t k = i + 1; k < labels.size(); ++k)
            if (labels[i].reduced(1.0f).intersects(labels[k].reduced(1.0f)))
                out.push_back("label " + name(labels[i]) + " / label " + name(labels[k]));
    return out;
}

juce::AudioProcessorParameter *Panel::tipParam(juce::Component &c, juce::String &lbl)
{
    if (auto *k = dynamic_cast<Knob *>(&c))
        return k->param;
    if (auto *f = dynamic_cast<Fader *>(&c))
        return f->param;
    if (auto *b = dynamic_cast<Btn *>(&c))
        lbl = b->tip;
    return nullptr;
}
} // namespace trui
