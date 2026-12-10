/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace tr
{
const char *const TR_NAME[NTR] = {"BASS DRUM", "SNARE DRUM", "LOW TOM", "HIGH TOM", "RIM SHOT",
                                  "HAND CLAP", "CLOSED HH", "OPEN HH", "CRASH", "RIDE"};
const char *const TR_SHORT[NTR] = {"BD", "SD", "LT", "HT", "RS", "HC", "CH", "OH", "CC", "RC"};
const char *const TR_ID[NTR] = {"bd", "sd", "lt", "ht", "rs", "hc", "ch", "oh", "cc", "rc"};
const int TR_NOTE[NTR] = {36, 38, 41, 45, 37, 39, 42, 46, 49, 51};

const char *const MFX_NAME[NMFX] = {"ISOLATOR", "CRUSHER", "SATURATOR", "FLANGER", "PHASER", "VINYL"};
const char *const MFX_CTRL[NMFX][3] = {{"LOW", "MID", "HIGH"},     {"BITS", "RATE", "MIX"},     {"DRIVE", "TONE", "MIX"},
                                       {"RATE", "DEPTH", "FEEDBK"}, {"RATE", "DEPTH", "RESO"},   {"NOISE", "WOW", "TONE"}};
const float DIV_BEATS[NDIV] = {0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
const char *const DIV_NAME[NDIV] = {"1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2"};
const int FILL_BARS[NFILL] = {0, 2, 4, 8, 16};

namespace
{
const char *const C_OFFON[] = {"OFF", "ON"};
const char *const C_MODEL[] = {"ACHT", "NEUN"};
} // namespace
const char *const ENG_NAME[NENG] = {"ANALOG", "FM", "SAMPLE"};
const char *const FM_NAME[NFM] = {"KICK", "SNARE", "TOM", "METAL", "BELL", "WOOD", "GROWL"};
namespace
{
/* each channel's FM type to start from: BD KICK, SD SNARE, toms TOM, RS WOOD, HC WOOD, hats and cymbals METAL, RC BELL */
const int FM_DEF[NTR] = {FM_KICK, FM_SNARE, FM_TOM, FM_TOM, FM_WOOD, FM_WOOD, FM_METAL, FM_METAL, FM_METAL, FM_BELL};
const char *const C_FILL[] = {"OFF", "2 BARS", "4 BARS", "8 BARS", "16 BARS"};

const char *const CTRL[NTR][3] = {
    {"ATTACK", "TONE", "DRIVE"},   /* BD */
    {"SNAPPY", "TONE", "SNAP DEC"},/* SD */
    {"BEND", "NOISE", "DRIVE"},    /* LT */
    {"BEND", "NOISE", "DRIVE"},    /* HT */
    {"TONE", "", ""},              /* RS */
    {"SPREAD", "", ""},            /* HC */
    {"TONE", "", ""},              /* CH */
    {"TONE", "", ""},              /* OH */
    {"TONE", "", ""},              /* CC */
    {"TONE", "", ""},              /* RC */
};
/* the channels' sound at first: a classic kit */
const float DEF_TUNE[NTR] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
const float DEF_DECAY[NTR] = {0.55f, 0.45f, 0.5f, 0.5f, 0.5f, 0.5f, 0.45f, 0.5f, 0.55f, 0.55f};
const float DEF_C1[NTR] = {0.45f, 0.55f, 0.4f, 0.4f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
const float DEF_LEVEL[NTR] = {0.82f, 0.72f, 0.66f, 0.64f, 0.6f, 0.68f, 0.58f, 0.56f, 0.5f, 0.5f};
const float DEF_MODEL[NTR] = {0, 0, 0, 0, 1.0f, 0, 1.0f, 1.0f, 1.0f, 1.0f};
const float DEF_PAN[NTR] = {0.5f, 0.5f, 0.42f, 0.58f, 0.44f, 0.52f, 0.56f, 0.6f, 0.38f, 0.64f};

void put(std::vector<ParamDef> &v, const char *id, const char *name, const char *label, float def, Kind k, int steps,
         const char *const *choices, int track, int tp)
{
    ParamDef d{};
    std::snprintf(d.id, sizeof d.id, "%s", id);
    std::snprintf(d.name, sizeof d.name, "%s", name);
    std::snprintf(d.label, sizeof d.label, "%s", label);
    d.def = def;
    d.kind = k;
    d.steps = steps;
    d.choices = choices;
    d.track = track;
    d.tp = tp;
    v.push_back(d);
}

struct Table {
    std::vector<ParamDef> v;
    int ti[NTR][NTP];
    int gi[NGLOBAL];
    Table()
    {
        for (auto &r : ti)
            for (auto &x : r)
                x = -1;
        char id[24], nm[48];
        for (int t = 0; t < NTR; ++t) {
            auto add = [&](int tp, const char *suffix, const char *what, const char *label, float def, Kind k, int steps = 0,
                           const char *const *ch = nullptr) {
                std::snprintf(id, sizeof id, "%s_%s", TR_ID[t], suffix);
                std::snprintf(nm, sizeof nm, "%s %s", TR_SHORT[t], what);
                ti[t][tp] = (int)v.size();
                put(v, id, nm, label, def, k, steps, ch, t, tp);
            };
            add(TP_TUNE, "tune", "Tune", "TUNE", DEF_TUNE[t], K_TUNE);
            add(TP_DECAY, "decay", "Decay", "DECAY", DEF_DECAY[t], K_DECAY);
            {
                char w[32];
                std::snprintf(w, sizeof w, "%s", isLayer(t) ? CTRL[t][0] : CTRL[t][0]);
                add(TP_CTRL1, "ctrl1", w, CTRL[t][0], DEF_C1[t], K_PCT);
            }
            if (isLayer(t)) {
                add(TP_CTRL2, "ctrl2", CTRL[t][1], CTRL[t][1], t == T_BD ? 0.45f : 0.5f, K_PCT);
                add(TP_CTRL3, "ctrl3", CTRL[t][2], CTRL[t][2], t == T_SD ? 0.45f : 0.15f, K_PCT);
                add(TP_MIX, "mix", "Mix ACHT/NEUN", "MIX", t == T_SD ? 0.75f : (t == T_BD ? 0.5f : 0.3f), K_BIPOLAR);
            } else {
                add(TP_MODEL, "model", "Model", "MODEL", DEF_MODEL[t], K_CHOICE, 2, C_MODEL);
            }
            add(TP_LEVEL, "level", "Level", "LEVEL", DEF_LEVEL[t], K_PCT);
            add(TP_CUTOFF, "cutoff", "Filter Cutoff", "CUTOFF", 1.0f, K_CUTOFF);
            add(TP_RESO, "reso", "Filter Resonance", "RESO", 0.15f, K_PCT);
            add(TP_COMP, "comp", "Compressor", "COMP", 0.0f, K_PCT);
            add(TP_PAN, "pan", "Pan", "PAN", DEF_PAN[t], K_PAN);
            add(TP_REV, "rev", "Reverb Send", "REV", 0.0f, K_PCT);
            add(TP_DLY, "dly", "Delay Send", "DLY", 0.0f, K_PCT);
            add(TP_OFFSIDE, "offside", "Offside (Timing)", "OFFSIDE", 0.5f, K_NUDGE);
            add(TP_MUTE, "mute", "Mute", "MUTE", 0.0f, K_ONOFF, 2, C_OFFON);
            add(TP_ENGINE, "engine", "Engine", "ENGINE", 0.0f, K_CHOICE, NENG, ENG_NAME);
            add(TP_FMTYPE, "fmtype", "FM Type", "FM TYPE", (float)FM_DEF[t] / (float)(NFM - 1), K_CHOICE, NFM, FM_NAME);
        }
        auto g = [&](int gg, const char *id_, const char *name, const char *label, float def, Kind k, int steps = 0,
                     const char *const *ch = nullptr) {
            gi[gg] = (int)v.size();
            put(v, id_, name, label, def, k, steps, ch, -1, gg);
        };
        g(G_ACCENT, "accent", "Accent Level", "LEVEL", 0.55f, K_PCT);
        g(G_REV_LEVEL, "rev_level", "Reverb Level", "LEVEL", 0.6f, K_PCT);
        g(G_REV_TIME, "rev_time", "Reverb Time", "TIME", 0.45f, K_PCT);
        g(G_DLY_LEVEL, "dly_level", "Delay Level", "LEVEL", 0.55f, K_PCT);
        g(G_DLY_TIME, "dly_time", "Delay Time", "TIME", 3.0f / 6.0f, K_CHOICE, NDIV, DIV_NAME);
        g(G_DLY_FDBK, "dly_fdbk", "Delay Feedback", "FEEDBACK", 0.4f, K_PCT);
        g(G_MFX_ON, "mfx_on", "Master FX On", "ON", 0.0f, K_ONOFF, 2, C_OFFON);
        g(G_MFX_TYPE, "mfx_type", "Master FX Type", "TYPE", 0.0f, K_CHOICE, NMFX, MFX_NAME);
        g(G_MFX_C1, "mfx_c1", "Master FX Ctrl 1", "CTRL 1", 0.5f, K_PCT);
        g(G_MFX_C2, "mfx_c2", "Master FX Ctrl 2", "CTRL 2", 0.5f, K_PCT);
        g(G_MFX_C3, "mfx_c3", "Master FX Ctrl 3", "CTRL 3", 0.5f, K_PCT);
        g(G_AFX_ON, "afx_on", "Analog FX On", "ON", 0.0f, K_ONOFF, 2, C_OFFON);
        g(G_AFX_FILTER, "afx_filter", "Analog FX Filter", "FILTER", 0.5f, K_FILTER);
        g(G_AFX_DRIVE, "afx_drive", "Analog FX Drive", "DRIVE", 0.2f, K_PCT);
        g(G_VOLUME, "volume", "Master Volume", "VOLUME", 0.75f, K_PCT);
        g(G_SWING, "swing", "Swing", "SWING", 0.0f, K_SWING);
        g(G_TEMPO, "tempo", "Tempo", "TEMPO", bpmToValue(126.0f), K_BPM);
        g(G_MORPH, "morph", "Morph", "MORPH", 0.0f, K_PCT);
        g(G_FILL, "fill", "Fill In (Stoppage Time)", "FILL", 0.0f, K_CHOICE, NFILL, C_FILL);
    }
};
const Table &table()
{
    static const Table t;
    return t;
}
} // namespace

const std::vector<ParamDef> &params() { return table().v; }
int pidx(int track, int tp) { return track >= 0 && track < NTR && tp >= 0 && tp < NTP ? table().ti[track][tp] : -1; }
int gidx(int g) { return g >= 0 && g < NGLOBAL ? table().gi[g] : -1; }
bool trackHas(int t, int tp) { return pidx(t, tp) >= 0; }
const char *ctrlName(int t, int k) { return t >= 0 && t < NTR && k >= 0 && k < 3 ? CTRL[t][k] : ""; }

bool isSound(int p)
{
    const ParamDef &d = params()[(size_t)p];
    if (d.track >= 0)
        return d.tp != TP_MUTE;
    return d.tp != G_TEMPO && d.tp != G_MORPH && d.tp != G_FILL && d.tp != G_VOLUME;
}

float tuneSemis(float v) { return (v - 0.5f) * 24.0f; }
float decayScale(float v) { return std::pow(16.0f, v - 0.5f); }
float cutoffHz(float v) { return 40.0f * std::pow(500.0f, v); }
float nudgeMs(float v) { return (v - 0.5f) * 60.0f; }

void paramText(int p, float v, char *out, int n)
{
    const ParamDef &d = params()[(size_t)p];
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF:
        std::snprintf(out, (size_t)n, "%s", d.choices[stepOf(p, v)]);
        return;
    case K_BPM:
        std::snprintf(out, (size_t)n, "%.1f BPM", bpmOf(v));
        return;
    case K_TUNE:
        std::snprintf(out, (size_t)n, "%+.1f st", tuneSemis(v));
        return;
    case K_DECAY:
        std::snprintf(out, (size_t)n, "x%.2f", decayScale(v));
        return;
    case K_CUTOFF:
        if (v > 0.995f)
            std::snprintf(out, (size_t)n, "OPEN");
        else {
            float hz = cutoffHz(v);
            if (hz < 1000.0f)
                std::snprintf(out, (size_t)n, "%d Hz", (int)std::lround(hz));
            else
                std::snprintf(out, (size_t)n, "%.1f kHz", hz / 1000.0f);
        }
        return;
    case K_PAN: {
        int q = (int)std::lround((v - 0.5f) * 200.0f);
        if (q == 0)
            std::snprintf(out, (size_t)n, "C");
        else
            std::snprintf(out, (size_t)n, "%s%d", q < 0 ? "L" : "R", q < 0 ? -q : q);
        return;
    }
    case K_NUDGE:
        std::snprintf(out, (size_t)n, "%+.1f ms", nudgeMs(v));
        return;
    case K_SWING:
        std::snprintf(out, (size_t)n, "%d %%", 50 + (int)std::lround(v * 25.0f));
        return;
    case K_FILTER: {
        int q = (int)std::lround((v - 0.5f) * 200.0f);
        if (std::abs(q) < 2)
            std::snprintf(out, (size_t)n, "OFF");
        else
            std::snprintf(out, (size_t)n, "%s %d", q < 0 ? "LPF" : "HPF", q < 0 ? -q : q);
        return;
    }
    case K_BIPOLAR: {
        /* (the layer's MIX: 808 - both - 909) */
        int a = (int)std::lround((1.0f - v) * 100.0f), b = (int)std::lround(v * 100.0f);
        std::snprintf(out, (size_t)n, "ACHT %d / NEUN %d", a, b);
        return;
    }
    case K_PCT:
    default:
        std::snprintf(out, (size_t)n, "%d %%", (int)std::lround(v * 100.0f));
        return;
    }
}
} // namespace tr
