/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The factory presets: each a kit and its patterns (variations A..H). Written as the TR's step rows:
 *   .  nothing   x  a hit   2 3 4  a HAT TRICK (that many hits in the step)
 *   q  a hit at 75 %   p  at 50 %   r  at 25 %   <  pushed early (OFFSIDE)   >  laid back
 * The first ten are the strongest; none sounds by itself. */
#include "Engine.h"
#include <cstring>

namespace tr
{
namespace
{
struct B {
    Preset p;
    B(const char *name, float tempo) { p.name = name, p.tempo = tempo; }
    B &t(int track, int tp, float v)
    {
        int i = pidx(track, tp);
        if (i >= 0)
            p.values.push_back({i, v});
        return *this;
    }
    B &g(int gg, float v)
    {
        p.values.push_back({gidx(gg), v});
        return *this;
    }
    B &row(int var, int track, const char *s)
    {
        Variation &v = p.pat.v[var];
        for (int i = 0; i < NSTEP && s[i]; ++i) {
            Step &st = v.s[track][i];
            st = Step{};
            char c = s[i];
            if (c == '.' || c == ' ')
                continue;
            st.on = 1;
            if (c >= '2' && c <= '4')
                st.sub = (uint8_t)(c - '0');
            else if (c == 'q')
                st.prob = 3;
            else if (c == 'p')
                st.prob = 2;
            else if (c == 'r')
                st.prob = 1;
            else if (c == '<')
                st.nudge = -2;
            else if (c == '>')
                st.nudge = 2;
        }
        return *this;
    }
    B &acc(int var, const char *s)
    {
        for (int i = 0; i < NSTEP && s[i]; ++i)
            p.pat.v[var].accent[i] = s[i] != '.';
        return *this;
    }
    B &last(int var, int track, int n)
    {
        p.pat.v[var].last[track] = (uint8_t)n;
        return *this;
    }
    B &chain(uint8_t c)
    {
        p.pat.chain = c;
        return *this;
    }
    /* a variation as a copy of another (then changed row by row) */
    B &copy(int to, int from)
    {
        p.pat.v[to] = p.pat.v[from];
        return *this;
    }
};

std::vector<Preset> make()
{
    std::vector<Preset> v;
    {   /* 4/4 techno, all 909 */
        B b("KICK OFF", 128.0f);
        b.t(T_BD, TP_MIX, 0.92f).t(T_BD, TP_CTRL1, 0.55f).t(T_BD, TP_CTRL2, 0.4f).t(T_BD, TP_CTRL3, 0.25f).t(T_BD, TP_DECAY, 0.5f).t(T_BD, TP_COMP, 0.35f)
            .t(T_SD, TP_MIX, 1.0f).t(T_HC, TP_MODEL, 1.0f).t(T_HC, TP_REV, 0.35f).t(T_OH, TP_DECAY, 0.42f).t(T_RC, TP_LEVEL, 0.38f)
            .t(T_CH, TP_LEVEL, 0.5f).g(G_REV_TIME, 0.5f).g(G_SWING, 0.08f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_HC, "....x.......x...").row(0, T_OH, "..x...x...x...x.")
            .row(0, T_CH, "x.q.x.q.x.q.x.q.").row(0, T_RC, "..p...p...p.q.p.").acc(0, "x...x...x...x...");
        b.copy(1, 0).row(1, T_SD, "....x.......x..x").row(1, T_RS, "...x..x.....x...").row(1, T_CH, "xxqxxxqxxxqxxxqx");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* house, an 808 bottom and a 909 top, swung */
        B b("GOLDEN GOAL", 123.0f);
        b.t(T_BD, TP_MIX, 0.35f).t(T_BD, TP_DECAY, 0.6f).t(T_BD, TP_CTRL2, 0.3f).t(T_HC, TP_MODEL, 0.0f).t(T_HC, TP_CTRL1, 0.6f).t(T_HC, TP_REV, 0.3f)
            .t(T_OH, TP_MODEL, 1.0f).t(T_OH, TP_DECAY, 0.35f).t(T_RS, TP_MODEL, 0.0f).t(T_RS, TP_DLY, 0.45f).t(T_LT, TP_MIX, 0.0f).t(T_LT, TP_TUNE, 0.6f)
            .t(T_CH, TP_CTRL1, 0.65f).g(G_SWING, 0.36f).g(G_DLY_TIME, 1.0f / 6.0f * 2.0f).g(G_DLY_FDBK, 0.35f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_HC, "....x.......x...").row(0, T_OH, "..x...x...x...x.")
            .row(0, T_CH, ".xx..xx..xx..x.x").row(0, T_RS, "...x.....x..x...").row(0, T_LT, "..........x....p").acc(0, "....x.......x...");
        b.copy(1, 0).row(1, T_HC, "....x..x....x.p.").row(1, T_RS, ".x.x.....x.x..x.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* industrial techno: the kick driven and squashed into the room */
        B b("DERBY NIGHT", 138.0f);
        b.t(T_BD, TP_MIX, 0.85f).t(T_BD, TP_CTRL3, 0.72f).t(T_BD, TP_CTRL1, 0.7f).t(T_BD, TP_TUNE, 0.42f).t(T_BD, TP_COMP, 0.6f).t(T_BD, TP_REV, 0.42f)
            .t(T_SD, TP_MIX, 0.9f).t(T_SD, TP_CTRL1, 0.85f).t(T_SD, TP_CTRL3, 0.3f).t(T_SD, TP_REV, 0.4f).t(T_CH, TP_CUTOFF, 0.9f)
            .t(T_RC, TP_LEVEL, 0.45f).t(T_HT, TP_MIX, 1.0f).t(T_HT, TP_CTRL3, 0.6f).t(T_HT, TP_DLY, 0.4f)
            .g(G_REV_TIME, 0.82f).g(G_REV_LEVEL, 0.7f).g(G_AFX_ON, 1.0f).g(G_AFX_DRIVE, 0.45f).g(G_AFX_FILTER, 0.5f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_SD, "........x.......").row(0, T_CH, "xxxxxxxxxxxxxxxx").row(0, T_RC, "..x...x...x...x.")
            .row(0, T_HT, "...p......x..p..").acc(0, "x.......x.......");
        b.copy(1, 0).row(1, T_BD, "x...x...x...x.xx").row(1, T_SD, "........x.....3.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* electro: the 808's own business */
        B b("NUTMEG", 126.0f);
        b.t(T_BD, TP_MIX, 0.0f).t(T_BD, TP_DECAY, 0.72f).t(T_BD, TP_TUNE, 0.46f).t(T_SD, TP_MIX, 0.0f).t(T_SD, TP_CTRL1, 0.7f)
            .t(T_HC, TP_MODEL, 0.0f).t(T_CH, TP_MODEL, 0.0f).t(T_OH, TP_MODEL, 0.0f).t(T_RS, TP_MODEL, 0.0f).t(T_CC, TP_MODEL, 0.0f)
            .t(T_LT, TP_MIX, 0.0f).t(T_HT, TP_MIX, 0.0f).t(T_RS, TP_DLY, 0.4f).g(G_DLY_TIME, 2.0f / 6.0f).g(G_SWING, 0.12f);
        b.row(0, T_BD, "x.....x...x.....").row(0, T_SD, "....x.......x...").row(0, T_CH, "x.xxx.xxx.xxx.xx").row(0, T_OH, "......x.......x.")
            .row(0, T_RS, "..x..x....x..x..").acc(0, "x...x.......x...");
        b.copy(1, 0).row(1, T_BD, "x.....x...x..x..").row(1, T_LT, ".............x..").row(1, T_HT, "..............xx");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* a breakbeat: ghost snares, an open hat breathing */
        B b("BICYCLE KICK", 134.0f);
        b.t(T_BD, TP_MIX, 0.65f).t(T_BD, TP_COMP, 0.3f).t(T_SD, TP_MIX, 0.8f).t(T_SD, TP_CTRL1, 0.65f).t(T_SD, TP_COMP, 0.45f).t(T_SD, TP_REV, 0.2f)
            .t(T_CH, TP_CTRL1, 0.6f).t(T_OH, TP_DECAY, 0.4f).g(G_SWING, 0.2f);
        b.row(0, T_BD, "x.x.......xx....").row(0, T_SD, "....x..p.p..x..p").row(0, T_CH, "x.x.x.x.x.x.x.x.").row(0, T_OH, ".......x........")
            .acc(0, "....x.......x...");
        b.copy(1, 0).row(1, T_BD, "x.x.......x..x..").row(1, T_SD, "....x..p.p..x.x.").row(1, T_CH, "x.x.x.x.x.x.3.x.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* 2-step garage: deep swing, a few hits OFFSIDE */
        B b("OFFSIDE TRAP", 132.0f);
        b.t(T_BD, TP_MIX, 0.5f).t(T_BD, TP_DECAY, 0.45f).t(T_SD, TP_MIX, 0.6f).t(T_SD, TP_TUNE, 0.6f).t(T_RS, TP_MODEL, 1.0f).t(T_RS, TP_REV, 0.25f)
            .t(T_HC, TP_REV, 0.25f).t(T_CH, TP_CTRL1, 0.7f).g(G_SWING, 0.62f).g(G_REV_TIME, 0.4f);
        b.row(0, T_BD, "x.........x>....").row(0, T_SD, "....x.......x...").row(0, T_HC, "....x.......x...").row(0, T_CH, "..x...x<..x...x.")
            .row(0, T_RS, "...p..x..p...x..").acc(0, "x.........x.....");
        b.copy(1, 0).row(1, T_BD, "x......x..x.....").row(1, T_RS, ".x.p..x..p.x.x..");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* trap: half time, the 808's long, tuned kick, hats in HAT TRICKs */
        B b("HAT TRICK", 140.0f);
        b.t(T_BD, TP_MIX, 0.0f).t(T_BD, TP_DECAY, 0.95f).t(T_BD, TP_TUNE, 0.4f).t(T_BD, TP_CTRL3, 0.35f).t(T_SD, TP_MIX, 0.85f).t(T_HC, TP_MODEL, 0.0f)
            .t(T_HC, TP_CTRL1, 0.35f).t(T_HC, TP_REV, 0.25f).t(T_CH, TP_MODEL, 0.0f).t(T_CH, TP_DECAY, 0.35f).t(T_CH, TP_LEVEL, 0.5f);
        b.row(0, T_BD, "x.........x.....").row(0, T_SD, "........x.......").row(0, T_HC, "........x.......")
            .row(0, T_CH, "x.x.x.3.x.x.4.x.").acc(0, "x.......x.......");
        b.copy(1, 0).row(1, T_BD, "x.....x...x..x..").row(1, T_CH, "x.x.x3x.x.x.4.2.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* minimal: lengths that never meet (rim 7, hats 12, ride 10) */
        B b("EXTRA TIME", 124.0f);
        b.t(T_BD, TP_MIX, 0.55f).t(T_BD, TP_DECAY, 0.4f).t(T_RS, TP_MODEL, 0.0f).t(T_RS, TP_DLY, 0.5f).t(T_RS, TP_TUNE, 0.62f)
            .t(T_CH, TP_LEVEL, 0.5f).t(T_RC, TP_MODEL, 0.0f).t(T_RC, TP_LEVEL, 0.45f).t(T_RC, TP_DLY, 0.3f).g(G_DLY_TIME, 3.0f / 6.0f).g(G_DLY_FDBK, 0.5f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_RS, "..x..x.").row(0, T_CH, "..x...x.x.x.").row(0, T_RC, "x....x..p.")
            .row(0, T_HC, "............x...").last(0, T_RS, 7).last(0, T_CH, 12).last(0, T_RC, 10);
        v.push_back(b.p);
    }
    {   /* EBM: a 16th kick, a snapping snare */
        B b("PENALTY", 118.0f);
        b.t(T_BD, TP_MIX, 0.75f).t(T_BD, TP_DECAY, 0.3f).t(T_BD, TP_CTRL3, 0.4f).t(T_SD, TP_MIX, 0.95f).t(T_SD, TP_CTRL1, 0.9f).t(T_SD, TP_CTRL3, 0.25f)
            .t(T_SD, TP_REV, 0.35f).t(T_CH, TP_LEVEL, 0.45f).g(G_MFX_ON, 1.0f).g(G_MFX_TYPE, valueOf(gidx(G_MFX_TYPE), MFX_SATURATOR))
            .g(G_MFX_C1, 0.35f).g(G_MFX_C2, 0.6f).g(G_MFX_C3, 0.5f);
        b.row(0, T_BD, "x.xxx.xxx.xxx.xx").row(0, T_SD, "....x.......x...").row(0, T_CH, "..x...x...x...x.").acc(0, "x...x...x...x...");
        b.copy(1, 0).row(1, T_SD, "....x.......x.3.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* italo / disco: toms that sing, the open hat on the offbeat */
        B b("CURVA SUD", 116.0f);
        b.t(T_BD, TP_MIX, 0.6f).t(T_LT, TP_MIX, 0.0f).t(T_LT, TP_CTRL1, 0.7f).t(T_HT, TP_MIX, 0.0f).t(T_HT, TP_CTRL1, 0.7f).t(T_LT, TP_REV, 0.3f)
            .t(T_HT, TP_REV, 0.3f).t(T_HC, TP_MODEL, 1.0f).t(T_OH, TP_DECAY, 0.45f).t(T_CC, TP_LEVEL, 0.45f).g(G_REV_TIME, 0.55f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_HC, "....x.......x...").row(0, T_OH, "..x...x...x...x.").row(0, T_CH, "x.x.x.x.x.x.x.x.")
            .row(0, T_HT, "..........x.....").row(0, T_LT, "..............x.");
        b.copy(1, 0).row(1, T_HT, "......x...x.x...").row(1, T_LT, "...........x..xx");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* drum & bass: the two-step at 172 */
        B b("TOTAL FOOTBALL", 172.0f);
        b.t(T_BD, TP_MIX, 0.6f).t(T_BD, TP_DECAY, 0.4f).t(T_SD, TP_MIX, 0.85f).t(T_SD, TP_TUNE, 0.62f).t(T_SD, TP_CTRL1, 0.75f).t(T_SD, TP_COMP, 0.5f)
            .t(T_SD, TP_REV, 0.25f).t(T_RC, TP_LEVEL, 0.4f);
        b.row(0, T_BD, "x.........x.....").row(0, T_SD, "....x.......x...").row(0, T_CH, "x.x.x.x.x.x.x.x.").row(0, T_RC, "..p...p...p...p.")
            .acc(0, "....x.......x...");
        b.copy(1, 0).row(1, T_BD, "x.........xx....").row(1, T_SD, "....x..p....x.p.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* hardcore: the kick as distortion */
        B b("ROUTE ONE", 170.0f);
        b.t(T_BD, TP_MIX, 0.95f).t(T_BD, TP_CTRL3, 1.0f).t(T_BD, TP_CTRL2, 0.75f).t(T_BD, TP_DECAY, 0.62f).t(T_BD, TP_TUNE, 0.35f)
            .t(T_BD, TP_CUTOFF, 0.8f).t(T_OH, TP_LEVEL, 0.45f).t(T_HC, TP_MODEL, 1.0f).g(G_AFX_ON, 1.0f).g(G_AFX_DRIVE, 0.3f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_OH, "..x...x...x...x.").row(0, T_HC, "....x.......x...").acc(0, "x...x...x...x...");
        b.copy(1, 0).row(1, T_BD, "x...x...x...x.x.");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* lo-fi hip hop: a dusty record, lazy swing */
        B b("CATENACCIO", 86.0f);
        b.t(T_BD, TP_MIX, 0.3f).t(T_BD, TP_CTRL2, 0.2f).t(T_SD, TP_MIX, 0.4f).t(T_SD, TP_CTRL1, 0.5f).t(T_SD, TP_TUNE, 0.42f).t(T_CH, TP_MODEL, 0.0f)
            .t(T_CH, TP_CTRL1, 0.3f).t(T_RS, TP_MODEL, 0.0f).g(G_SWING, 0.5f).g(G_MFX_ON, 1.0f).g(G_MFX_TYPE, valueOf(gidx(G_MFX_TYPE), MFX_VINYL))
            .g(G_MFX_C1, 0.4f).g(G_MFX_C2, 0.45f).g(G_MFX_C3, 0.35f);
        b.row(0, T_BD, "x.....x.p.x.....").row(0, T_SD, "....x.......x..p").row(0, T_CH, "x.x.x.x.x.x.x.x.").row(0, T_RS, "...........p....")
            .acc(0, "....x.......x...");
        b.copy(1, 0).row(1, T_BD, "x..x..x...x..p..");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* footwork: triplet-ish kicks, rolling hats */
        B b("LIBERO", 160.0f);
        b.t(T_BD, TP_MIX, 0.1f).t(T_BD, TP_DECAY, 0.62f).t(T_HC, TP_MODEL, 0.0f).t(T_CH, TP_MODEL, 1.0f).t(T_RS, TP_MODEL, 1.0f).t(T_RS, TP_DLY, 0.3f);
        b.row(0, T_BD, "x..x..x...x..x..").row(0, T_HC, "....x.......x...").row(0, T_CH, "x.xxx.xxx.x3x.x4").row(0, T_RS, "......x....x..x.");
        b.copy(1, 0).row(1, T_BD, "x..x..x..x..x...");
        b.chain(0x03);
        v.push_back(b.p);
    }
    {   /* dub techno: the chords' place taken by echoes */
        B b("UNDERDOG", 118.0f);
        b.t(T_BD, TP_MIX, 0.6f).t(T_BD, TP_DECAY, 0.45f).t(T_RS, TP_MODEL, 0.0f).t(T_RS, TP_DLY, 0.7f).t(T_RS, TP_REV, 0.35f).t(T_HC, TP_DLY, 0.4f)
            .t(T_HC, TP_REV, 0.5f).t(T_CH, TP_CUTOFF, 0.85f).t(T_CH, TP_LEVEL, 0.45f).g(G_DLY_TIME, 3.0f / 6.0f).g(G_DLY_FDBK, 0.68f)
            .g(G_REV_TIME, 0.78f);
        b.row(0, T_BD, "x...x...x...x...").row(0, T_RS, "..x.....x.....p.").row(0, T_HC, "............x...").row(0, T_CH, "..x...x...x...x.");
        v.push_back(b.p);
    }
    {   /* nothing: a classic kit, an empty pattern */
        B b("INIT KIT", 120.0f);
        v.push_back(b.p);
    }
    return v;
}
} // namespace

const std::vector<Preset> &factoryPresets()
{
    static const std::vector<Preset> v = make();
    return v;
}

void presetValues(const Preset &p, float *v)
{
    for (int i = 0; i < numParams(); ++i)
        v[i] = params()[(size_t)i].def;
    for (auto &kv : p.values)
        if (kv.first >= 0 && kv.first < numParams())
            v[kv.first] = kv.second;
    v[gidx(G_TEMPO)] = bpmToValue(p.tempo);
}
} // namespace tr
