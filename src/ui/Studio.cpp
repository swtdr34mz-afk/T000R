/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "Studio.h"
#include "../SwtdGesture.h"
#include "Panel.h"

using namespace tr;

namespace trui
{
namespace
{
/* the layout (sheet units: 1600 wide, as HERZRASEN's STUDIO) */
constexpr float TOP = 70.0f, ROW = 52.0f, NAME_X = 18.0f, METER_X = 90.0f, MUTE_X = 102.0f;
constexpr float GRID_X = 166.0f, CELL = 50.0f, KNOB_X = 990.0f, KNOB_W = 86.0f;
constexpr int NSTRIP = 7;
constexpr float GRID_B = TOP + NTR * ROW;
constexpr float ACC_Y = GRID_B + 4.0f, ACC_H = 28.0f;
constexpr float BOT_Y = ACC_Y + ACC_H + 14.0f, RIGHT_Y = ACC_Y + ACC_H + 14.0f;
constexpr float PADS_Y = BOT_Y + 92.0f;
/* the colours: the STUDIO layout of HERZRASEN, in this machine's own colours */
const juce::Colour BG(0xff0d1120);
const juce::Colour LINE(0xff1f2538);
const juce::Colour TXT(0xffe9e1cc);
const juce::Colour DIMT(0xff858aa0);
const juce::Colour CY(0xffd02030);
const juce::Colour PU(0xff3fd6e8);
const juce::Colour YEL(0xff7cff3a);
const juce::Colour ROWSEL(0xff182036);
const juce::Colour ROWALT(0xff111628);
const juce::Colour CELLB(0xff1a2034);
const juce::Colour CELLA(0xff21283f);
const juce::Colour OFF(0xff0a0d18);
const juce::Colour TILECUR(0xff2a1a26);
const juce::Colour HELD(0xff2a3048);
const juce::Colour LANEBG(0xff161b2d);
const juce::Colour ACC(0xffe9e1cc);   /* (an accented trig) */
const juce::Colour PAD(0xff0d2433);
const char *const FIELD[3] = {"PROBABILITY", "HAT TRICK", "OFFSIDE"};
const int STRIP_TP[NSTRIP] = {TP_TUNE, TP_DECAY, TP_CTRL1, TP_CUTOFF, TP_RESO, TP_REV, TP_LEVEL};
const char *const STRIP_NAME[NSTRIP] = {"TUN", "DEC", "", "CUT", "RES", "REV", "LEV"};

juce::Rectangle<float> cellR(int t, int i) { return {GRID_X + (float)i * CELL + 2.0f, TOP + (float)t * ROW + 4.0f, CELL - 4.0f, ROW - 8.0f}; }
juce::Rectangle<float> accR(int i) { return {GRID_X + (float)i * CELL + 2.0f, ACC_Y + 4.0f, CELL - 4.0f, ACC_H - 8.0f}; }
juce::Rectangle<float> knobR(int t, int k) { return {KNOB_X + (float)k * KNOB_W, TOP + (float)t * ROW + 10.0f, KNOB_W - 8.0f, ROW - 20.0f}; }
juce::Rectangle<float> varR(int v) { return {712.0f + (float)v * 68.0f, 10.0f, 64.0f, 46.0f}; }
const juce::Rectangle<float> TEMPO_R(1270.0f, 16.0f, 96.0f, 34.0f), SWING_R(1372.0f, 16.0f, 216.0f, 34.0f);
const juce::Rectangle<float> COPY_R(GRID_X, BOT_Y, 92.0f, 30.0f), PASTE_R(GRID_X + 100.0f, BOT_Y, 92.0f, 30.0f), CLEAR_R(GRID_X + 200.0f, BOT_Y, 92.0f, 30.0f),
                            SAMPLE_R(GRID_X + 300.0f, BOT_Y, 140.0f, 30.0f);
juce::Rectangle<float> fieldR(int f) { return {KNOB_X + (float)f * 200.0f, RIGHT_Y + 26.0f, 192.0f, 38.0f}; }
juce::Rectangle<float> padR(int t, float bottom)   /* the pads: two rows of five over the width, the kick bottom left */
{
    const int col = t % 5, row = 1 - t / 5;
    const float w = (Studio::SW - 2.0f * NAME_X) / 5.0f, h = (bottom - PADS_Y - 16.0f) / 2.0f;
    return {NAME_X + (float)col * w + 4.0f, PADS_Y + (float)row * h + 4.0f, w - 8.0f, h - 8.0f};
}
float lenX(int len) { return GRID_X + (float)len * CELL; }
const char *const PROB[5] = {"", "25%", "50%", "75%", ""};
/* the SEQ view's type, a size up: readable at the default window size */
juce::Font sfont(float size, bool bold = false) { return font(size * 1.18f, bold); }
} // namespace

Studio::Studio(ToorProcessor &p) : proc(p)
{
    setSize(Panel::W, Panel::H);
    setWantsKeyboardFocus(true);
    snap = proc.pattern();
}

int Studio::knobParam(int t, int k) const { return trackHas(t, STRIP_TP[k]) ? pidx(t, STRIP_TP[k]) : -1; }

void Studio::edit(const std::function<void(Variation &)> &f)
{
    Pattern p = proc.pattern();
    f(p.v[proc.curVar.load()]);
    proc.setPattern(p);
    snap = p;
    repaint();
}

void Studio::timerCallback()
{
    snap = proc.pattern();
    repaint();
}

/* ------------------------------------------------------------------------------------------- the picture */
void Studio::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    g.addTransform(juce::AffineTransform::scale(scale()));
    const float SH = (float)getHeight() / scale();
    const int cv = proc.curVar.load();
    const Variation &p = snap.v[cv];
    const auto mouse = sheet(getMouseXYRelative().toFloat());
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
    g.setFont(sfont(12.5f, true));
    g.drawText("VARIATIONS  (shift-click: chain)", juce::Rectangle<float>(420.0f, 16.0f, 280.0f, 34.0f), juce::Justification::centredRight);
    for (int v = 0; v < NVAR; ++v) {   /* the variations: tiles with their trigs in small */
        auto r = varR(v);
        const bool inChain = (snap.chain >> v) & 1u, playingNow = proc.playing() && proc.varNow.load() == v;
        g.setColour(v == cv ? TILECUR : LINE);
        g.fillRoundedRectangle(r, 3.0f);
        if (v == cv) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 1.5f); }
        else if (inChain) { g.setColour(YEL.withAlpha(0.7f)); g.drawRoundedRectangle(r, 3.0f, 1.2f); }
        g.setColour((v == cv ? PU : DIMT).withAlpha(0.9f));
        for (int t = 0; t < NTR; ++t)
            for (int s = 0; s < NSTEP; ++s)
                if (snap.v[v].s[t][s].on) g.fillRect(r.getX() + 16.0f + (float)s * 2.9f, r.getY() + 10.0f + (float)t * 3.4f, 2.2f, 2.4f);
        g.setColour(playingNow ? CY : (inChain ? YEL : DIMT));
        g.setFont(sfont(11.0f, true));
        g.drawText(juce::String::charToString((juce::juce_wchar)('A' + v)), r.withWidth(15.0f), juce::Justification::centred);
    }
    {
        const int sp = gidx(G_SWING);
        char b[32];
        paramText(sp, proc.param(sp)->getValue(), b, (int)sizeof(b));
        button(SWING_R, "SWING  " + juce::String::fromUTF8(b), false, 12.0f);
        button(TEMPO_R, juce::String(proc.bpmNow.load(), 1) + " BPM", drag.what == H_TEMPO, 12.0f);   /* drag: the tempo, double click 126 */
    }

    const int selT = proc.selTrack.load();
    const int now = proc.playing() ? proc.stepNow.load() : -1;
    for (int t = 0; t < NTR; ++t) {
        const float y = TOP + (float)t * ROW;
        g.setColour(t == selT ? ROWSEL : (t & 1 ? ROWALT : BG));
        g.fillRect(0.0f, y, SW, ROW);
        g.setColour(t == selT ? CY : TXT);
        g.setFont(sfont(17.0f, true));
        g.drawText(TR_SHORT[t], juce::Rectangle<float>(NAME_X, y + 5.0f, 70.0f, 24.0f), juce::Justification::centredLeft);
        g.setColour(DIMT);
        g.setFont(sfont(10.0f, false));
        g.drawFittedText(TR_NAME[t], juce::Rectangle<int>((int)NAME_X, (int)y + 28, 70, 16), juce::Justification::centredLeft, 1, 0.75f);
        {   /* the meter */
            const float lv = juce::jlimit(0.0f, 1.0f, proc.level[t].load() * 1.4f);
            auto mr = juce::Rectangle<float>(METER_X, y + 8.0f, 6.0f, ROW - 16.0f);
            g.setColour(LINE);
            g.fillRect(mr);
            g.setColour(lv > 0.9f ? juce::Colour(0xffff6060) : CY);
            g.fillRect(mr.withTrimmedTop(mr.getHeight() * (1.0f - lv)));
        }
        const bool muted = proc.param(pidx(t, TP_MUTE))->getValue() >= 0.5f;
        auto mr = juce::Rectangle<float>(MUTE_X, y + 13.0f, 26.0f, 26.0f);
        g.setColour(muted ? juce::Colour(0xff5a2020) : LINE); g.fillRoundedRectangle(mr, 4.0f);
        g.setFont(sfont(12.0f, true));
        g.setColour(muted ? juce::Colour(0xffff8080) : DIMT); g.drawText("M", mr, juce::Justification::centred);
        const int last = p.last[t];
        for (int s = 0; s < NSTEP; ++s) {
            auto r = cellR(t, s);
            const bool in = s < last;
            const Step &st = p.s[t][s];
            g.setColour(!in ? OFF : (s / 4) & 1 ? CELLB : CELLA);
            g.fillRoundedRectangle(r, 3.0f);
            auto tr = r.translated((float)st.nudge / 12.0f * CELL, 0.0f);   /* OFFSIDE */
            if (in && st.on) {
                const auto c = p.accent[s] ? ACC : PU;
                g.setColour(c.withAlpha(0.3f));
                g.fillRoundedRectangle(tr, 3.0f);
                g.setColour(c);
                g.fillRoundedRectangle(tr.withTrimmedTop(tr.getHeight() * 0.18f), 3.0f);
                if (st.prob < 4) {   /* the probability, written on it */
                    g.setColour(juce::Colours::black.withAlpha(0.55f));
                    g.fillRect(tr.withTop(tr.getBottom() - 12.0f));
                    g.setColour(YEL);
                    g.setFont(sfont(9.0f, true));
                    g.drawFittedText(PROB[juce::jlimit(1, 4, (int)st.prob)], tr.withTop(tr.getBottom() - 12.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                }
                if (st.sub > 1) {   /* HAT TRICK: a mark a hit */
                    g.setColour(p.accent[s] ? BG.withAlpha(0.8f) : TXT.withAlpha(0.8f));
                    for (int k = 0; k < st.sub; ++k) g.fillRect(tr.getX() + 4.0f + (float)k * 4.0f, tr.getY() + 3.0f, 2.0f, 5.0f);
                }
            }
            if (in && s == now % juce::jmax(1, last)) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 2.0f); }
            if (t == holdT && s == holdS) { g.setColour(TXT); g.drawRoundedRectangle(r.expanded(1.5f), 4.0f, 2.2f); }
        }
        g.setColour(CY.withAlpha(0.8f));   /* LAST: a handle */
        g.fillRoundedRectangle(lenX(last) - 2.0f, y + 6.0f, 4.0f, ROW - 12.0f, 2.0f);
        for (int k = 0; k < NSTRIP; ++k) {   /* the strip */
            const int pi = knobParam(t, k);
            if (pi < 0) continue;
            auto r = knobR(t, k);
            const float v = proc.param(pi)->getValue();
            g.setColour(LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(CY.withAlpha(0.5f));
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * v), 3.0f);
            g.setColour(TXT);
            g.setFont(sfont(11.5f, true));
            const juce::String nm = k == 2 ? juce::String(ctrlName(t, 0)).substring(0, 3).toUpperCase() : juce::String(STRIP_NAME[k]);
            g.drawFittedText(nm, r.toNearestInt().reduced(4, 0), juce::Justification::centredLeft, 1, 0.75f);
            g.drawText(juce::String((int)std::lround(v * 127.0f)), r.reduced(4.0f, 0.0f), juce::Justification::centredRight);
        }
    }
    {   /* the accent lane */
        g.setColour(DIMT);
        g.setFont(sfont(12.5f, true));
        g.drawText("ACCENT", juce::Rectangle<float>(NAME_X, ACC_Y, 140.0f, ACC_H), juce::Justification::centredLeft);
        for (int s = 0; s < NSTEP; ++s) {
            auto r = accR(s);
            g.setColour(LANEBG);
            g.fillRoundedRectangle(r, 3.0f);
            if (p.accent[s]) { g.setColour(ACC); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f); }
        }
    }
    {   /* below: the variation */
        g.setColour(DIMT);
        g.setFont(sfont(12.5f, true));
        g.drawText("VARIATION " + juce::String::charToString((juce::juce_wchar)('A' + cv)), juce::Rectangle<float>(NAME_X, BOT_Y, 146.0f, 30.0f), juce::Justification::centredLeft);
        button(COPY_R, "COPY", false, 12.0f);
        button(PASTE_R, "PASTE", false, 12.0f);
        button(CLEAR_R, "CLEAR", false, 12.0f);
        button(SAMPLE_R, juce::String("SAMPLE ") + TR_SHORT[juce::jlimit(0, NTR - 1, proc.selTrack.load())], false, 12.0f);
        g.setColour(DIMT);
        g.setFont(sfont(11.5f, true));
        g.drawFittedText("click a step: on / off   right click: hold it   alt-drag: offside   drag LAST at a row's end",
                         juce::Rectangle<float>(GRID_X + 450.0f, BOT_Y, 16 * CELL - 450.0f, 30.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.8f);
    }
    g.setColour(DIMT);
    g.setFont(sfont(12.5f, true));
    if (holdS >= 0 || insS >= 0) {   /* the STEP panel: the held step, else the one just set */
        const int it = holdS >= 0 ? holdT : insT, is = holdS >= 0 ? holdS : insS;
        const Step &st = p.s[it][is];
        g.drawText("STEP " + juce::String(is + 1) + "  " + TR_SHORT[it] + "   drag a field up/down - ESC",
                   juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f), juce::Justification::centredLeft);
        const juce::String val[3] = {juce::String(st.prob * 25) + "%", st.sub > 1 ? "x" + juce::String(st.sub) : juce::String("OFF"),
                                     (st.nudge > 0 ? "+" : "") + juce::String(st.nudge)};
        for (int f = 0; f < 3; ++f) {
            auto r = fieldR(f);
            g.setColour(LINE);
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(DIMT);
            g.setFont(sfont(10.0f, true));
            g.drawText(FIELD[f], r.reduced(6.0f, 3.0f), juce::Justification::topLeft);
            g.setColour(TXT);
            g.setFont(sfont(15.0f, true));
            g.drawFittedText(val[f], r.reduced(6, 3).toNearestInt(), juce::Justification::bottomRight, 1, 0.7f);
        }
    } else {
        g.drawText("STEP   (right click a step: hold it)", juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f), juce::Justification::centredLeft);
    }
    for (int t = 0; t < NTR; ++t) {   /* the pads */
        auto r = padR(t, SH);
        const bool hit = proc.level[t].load() > 0.25f;
        g.setColour(PAD.interpolatedWith(CY, hit ? 0.8f : 0.25f));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(CY.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 8.0f, 1.5f);
        g.setColour(TXT);
        g.setFont(sfont(22.0f, true));
        g.drawText(juce::String(t + 1) + "  " + TR_SHORT[t], r.reduced(12.0f), juce::Justification::topLeft);
        g.setColour(DIMT);
        g.setFont(sfont(11.0f, false));
        g.drawText("higher = louder", r.reduced(12.0f), juce::Justification::bottomLeft);
    }
}

/* ------------------------------------------------------------------------------------------- the mouse */
Studio::Where Studio::at(juce::Point<float> q) const
{
    for (int v = 0; v < NVAR; ++v) if (varR(v).contains(q)) return {H_VAR, -1, v};
    if (SWING_R.contains(q)) return {H_SWING, -1, -1};
    if (TEMPO_R.contains(q)) return {H_TEMPO, -1, -1};
    if (COPY_R.contains(q)) return {H_COPY, -1, -1};
    if (PASTE_R.contains(q)) return {H_PASTE, -1, -1};
    if (CLEAR_R.contains(q)) return {H_CLEAR, -1, -1};
    if (SAMPLE_R.contains(q)) return {H_SAMPLE, -1, -1};
    if (q.y >= ACC_Y && q.y < ACC_Y + ACC_H && q.x >= GRID_X && q.x < GRID_X + NSTEP * CELL) return {H_ACC, -1, (int)((q.x - GRID_X) / CELL)};
    if (holdS >= 0 || insS >= 0) for (int f = 0; f < 3; ++f) if (fieldR(f).contains(q)) return {H_FIELD, -1, f};
    for (int t = 0; t < NTR; ++t) if (padR(t, (float)getHeight() / scale()).contains(q)) return {H_PAD, t, -1};
    const Variation &p = snap.v[proc.curVar.load()];
    for (int t = 0; t < NTR; ++t) {
        const float y = TOP + (float)t * ROW;
        if (q.y < y || q.y >= y + ROW) continue;
        if (q.x < METER_X) return {H_NAME, t, -1};
        if (q.x >= MUTE_X && q.x < MUTE_X + 26.0f) return {H_MUTE, t, -1};
        for (int k = 0; k < NSTRIP; ++k) if (knobParam(t, k) >= 0 && knobR(t, k).contains(q)) return {H_KNOB, t, k};
        if (std::fabs(q.x - lenX(p.last[t])) < 6.0f) return {H_LEN, t, -1};
        if (q.x >= GRID_X && q.x < GRID_X + NSTEP * CELL) return {H_STEP, t, juce::jlimit(0, NSTEP - 1, (int)((q.x - GRID_X) / CELL))};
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
    const int t = drag.track, i = drag.idx;
    if (e.mods.isPopupMenu() && (drag.what == H_TEMPO || drag.what == H_SWING || drag.what == H_KNOB)) {   /* the host's menu (MIDI learn) */
        hostMenu(*this, drag.what == H_TEMPO ? proc.param(gidx(G_TEMPO)) : drag.what == H_SWING ? proc.param(gidx(G_SWING)) : proc.param(knobParam(t, i)));
        drag = {};
        return;
    }
    switch (drag.what) {
    case H_VAR: {
        Pattern p = proc.pattern();
        if (e.mods.isShiftDown()) {   /* in or out of the chain (never empty) */
            const uint8_t c = (uint8_t)(p.chain ^ (1u << i));
            if (c) p.chain = c;
        } else {
            proc.curVar = i;
            p.chain = (uint8_t)(1u << i);
            holdT = holdS = -1;
        }
        proc.setPattern(p);
        snap = p;
        break;
    }
    case H_SWING: dragVal = proc.param(gidx(G_SWING))->getValue(); swtd::gestureBegin(proc.param(gidx(G_SWING))); break;
    case H_TEMPO:
        dragVal = proc.param(gidx(G_TEMPO))->getValue();
        grip.take(proc.param(gidx(G_TEMPO)));
        if (e.getNumberOfClicks() > 1) { proc.setValue(gidx(G_TEMPO), bpmToValue(126.0f)); proc.ownTempo.store(true); }
        break;
    case H_NAME: proc.selTrack.store(t); proc.hit(t, 0.85f); break;
    case H_MUTE: {
        auto *m = proc.param(pidx(t, TP_MUTE));
        swtd::gestureBegin(m);
        m->setValueNotifyingHost(m->getValue() >= 0.5f ? 0.0f : 1.0f);
        swtd::gestureEnd(m);
        break;
    }
    case H_ACC: edit([&](Variation &v) { v.accent[i] = v.accent[i] ? 0 : 1; }); break;
    case H_PAD: {
        const auto r = padR(t, (float)getHeight() / scale());
        proc.hit(t, juce::jlimit(0.2f, 1.0f, 1.2f - (q.y - r.getY()) / r.getHeight()));
        proc.selTrack.store(t);
        break;
    }
    case H_FIELD: {
        const Step &st = holdS >= 0 ? snap.v[proc.curVar.load()].s[holdT][holdS] : snap.v[proc.curVar.load()].s[insT][insS];
        dragVal = (float)(i == 0 ? st.prob : i == 1 ? st.sub : st.nudge);
        break;
    }
    case H_COPY: proc.clip = snap.v[proc.curVar.load()]; proc.clipFull = true; break;
    case H_PASTE: if (proc.clipFull) { const Variation c = proc.clip; edit([&](Variation &v) { v = c; }); } break;
    case H_CLEAR: edit([&](Variation &v) { v = Variation(); }); holdT = holdS = -1; break;
    case H_SAMPLE: if (onSample) onSample(proc.selTrack.load()); break;
    case H_KNOB: {
        auto *par = proc.param(knobParam(t, i));
        dragStart = q.x;
        dragVal = par->getValue();
        swtd::gestureBegin(par);
        break;
    }
    case H_STEP:
        if (e.mods.isPopupMenu()) {   /* hold the step (again: let go) */
            const bool same = holdT == t && holdS == i;
            holdT = same ? -1 : t;
            holdS = same ? -1 : i;
            if (!same) proc.selTrack.store(t);
            drag = {};
            break;
        }
        if (e.mods.isAltDown()) { dragStart = q.x; dragVal = snap.v[proc.curVar.load()].s[t][i].nudge; break; }
        /* a plain click starts a paint: swiping sideways sets every step passed like this one became */
        paintLast = i;
        paintOn = !snap.v[proc.curVar.load()].s[t][i].on;
        edit([&](Variation &v) {
            Step &st = v.s[t][i];
            if (st.on) st.on = 0;   /* off: its chance, hat trick and offside wait for it */
            else st.on = 1;
        });
        if (paintOn) { insT = t; insS = i; }
        else if (insT == t && insS == i) insT = insS = -1;
        break;
    default: break;
    }
    repaint();
}

void Studio::mouseDrag(const juce::MouseEvent &e)
{
    const auto q = sheet(e.position);
    const int t = drag.track, i = drag.idx;
    switch (drag.what) {
    case H_SWING: proc.param(gidx(G_SWING))->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, dragVal + (q.x - downPos.x) / SWING_R.getWidth())); break;
    case H_TEMPO:   /* up/down: 1 BPM every 3 pixels (Alt: a tenth) */
        proc.ownTempo.store(true);
        proc.setValue(gidx(G_TEMPO), juce::jlimit(0.0f, 1.0f, dragVal + (downPos.y - q.y) / 3.0f / 200.0f * (e.mods.isAltDown() ? 0.1f : 1.0f)));
        break;
    case H_FIELD: {
        const int ht = holdS >= 0 ? holdT : insT, hs = holdS >= 0 ? holdS : insS;
        if (hs < 0) break;
        const int v = (int)std::lround(dragVal + (dragStart - q.y) / 12.0f);
        edit([&](Variation &va) {
            Step &st = va.s[ht][hs];
            st.on = 1;
            if (i == 0) st.prob = (uint8_t)juce::jlimit(1, 4, v);
            else if (i == 1) st.sub = (uint8_t)juce::jlimit(1, 4, v);
            else st.nudge = (int8_t)juce::jlimit(-3, 3, v);
        });
        break;
    }
    case H_LEN: {
        const int len = juce::jlimit(1, NSTEP, (int)std::lround((q.x - GRID_X) / CELL));
        if (len != snap.v[proc.curVar.load()].last[t]) edit([&](Variation &v) { v.last[t] = (uint8_t)len; });
        break;
    }
    case H_KNOB:
        proc.param(knobParam(t, i))->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, dragVal + (q.x - dragStart) / KNOB_W * (e.mods.isAltDown() ? 0.2f : 1.0f)));
        break;
    case H_STEP: {
        if (!e.mods.isAltDown()) {
            if (paintLast < 0) break;
            const int to = juce::jlimit(0, NSTEP - 1, (int)std::floor((q.x - GRID_X) / CELL));
            if (to == paintLast) break;
            const int a = juce::jmin(to, paintLast), b = juce::jmax(to, paintLast);   /* a fast swipe skips no step */
            edit([&](Variation &v) {
                for (int k = a; k <= b; ++k) {
                    Step &st = v.s[t][k];
                    if (paintOn) st.on = 1;
                    else if (st.on) st.on = 0;
                }
            });
            paintLast = to;
            break;
        }
        const int m = juce::jlimit(-3, 3, (int)std::lround(dragVal + (q.x - dragStart) / CELL * 12.0f));
        edit([&](Variation &v) { v.s[t][i].nudge = (int8_t)m; });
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
    if (drag.what == H_SWING) swtd::gestureEnd(proc.param(gidx(G_SWING)));
    if (drag.what == H_KNOB) swtd::gestureEnd(proc.param(knobParam(drag.track, drag.idx)));
    drag = {};
    repaint();
}

void Studio::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(sheet(e.position));
    if (w.what != H_KNOB) return;
    const int pi = knobParam(w.track, w.idx);
    auto *p = proc.param(pi);
    swtd::gestureBegin(p);
    p->setValueNotifyingHost(params()[(size_t)pi].def);
    swtd::gestureEnd(p);
}

bool Studio::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::escapeKey && (holdS >= 0 || insS >= 0)) {
        if (holdS >= 0) holdT = holdS = -1; else insT = insS = -1;
        repaint();
        return true;
    }
    return false;
}
} // namespace trui
