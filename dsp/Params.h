/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* T000R!'s parameters: the ten channels (BD, SD, LT, HT - the four LAYER channels, an 808-style and a 909-style
 * circuit under one MIX knob - and RS, HC, CH, OH, CC, RC, each with its MODEL switch 808 / 909), every channel with
 * its tone knobs, its level, its filter, compressor, pan, sends, OFFSIDE (its timing pushed early or late) and mute;
 * then the accent, the reverb and the delay, the master effect, the analog effect, the master and the clock.
 * Values are 0..1 as the host sees them; paramText() shows them as the panel would. */
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tr
{
enum Track { T_BD, T_SD, T_LT, T_HT, T_RS, T_HC, T_CH, T_OH, T_CC, T_RC, NTR };
constexpr int NLAYER = 4;                  /* BD, SD, LT, HT: two circuits each */
inline bool isLayer(int t) { return t < NLAYER; }
extern const char *const TR_NAME[NTR];     /* "BASS DRUM" ... */
extern const char *const TR_SHORT[NTR];    /* "BD" ... */
extern const char *const TR_ID[NTR];       /* "bd" ... (the parameters' ids) */
extern const int TR_NOTE[NTR];             /* the MIDI notes (General MIDI's drum map) */

/* a channel's parameters */
enum TrackParam {
    TP_TUNE, TP_DECAY, TP_CTRL1, TP_CTRL2, TP_CTRL3, TP_MIX,   /* (CTRL2, CTRL3, MIX: the layer channels only) */
    TP_MODEL,                                                  /* (the single channels only: 808 / 909) */
    TP_LEVEL, TP_CUTOFF, TP_RESO, TP_COMP, TP_PAN, TP_REV, TP_DLY, TP_OFFSIDE, TP_MUTE,
    TP_ENGINE, TP_FMTYPE,                                      /* (every channel: ANALOG / FM / SAMPLE, the FM type) */
    NTP
};
bool trackHas(int t, int tp);
/* the CTRL knobs' names per channel: CTRL 1..3 */
const char *ctrlName(int t, int k);

/* the rest */
enum Global {
    G_ACCENT,
    G_REV_LEVEL, G_REV_TIME,
    G_DLY_LEVEL, G_DLY_TIME, G_DLY_FDBK,
    G_MFX_ON, G_MFX_TYPE, G_MFX_C1, G_MFX_C2, G_MFX_C3,
    G_AFX_ON, G_AFX_FILTER, G_AFX_DRIVE,
    G_VOLUME, G_SWING, G_TEMPO, G_MORPH, G_FILL,
    NGLOBAL
};

enum Kind : uint8_t { K_PCT, K_BIPOLAR, K_CHOICE, K_ONOFF, K_BPM, K_TUNE, K_DECAY, K_CUTOFF, K_PAN, K_NUDGE, K_SWING, K_FILTER };

struct ParamDef {
    char id[24];          /* the host's id (stable: saved projects) */
    char name[48];        /* the host's name */
    char label[16];       /* the panel's legend */
    float def;            /* 0..1 */
    Kind kind;
    int steps;            /* choices / switches: the number of values; 0 continuous */
    const char *const *choices;
    int track;            /* its channel, -1 for the rest */
    int tp;               /* its TrackParam, or its Global */
};
/* every parameter, in the host's order */
const std::vector<ParamDef> &params();
inline int numParams() { return (int)params().size(); }
/* the index of a channel's parameter (-1: that channel has none), of a global one */
int pidx(int track, int tp);
int gidx(int g);
/* the parameters that make the sound (morph, presets): all but the tempo, morph and the mutes */
bool isSound(int p);

/* the sound engines of a channel: its analog circuits, FM (seven types), or a sample of the user's */
enum EngineKind { ENG_ANALOG, ENG_FM, ENG_SAMPLE, NENG };
extern const char *const ENG_NAME[NENG];
enum FmType { FM_KICK, FM_SNARE, FM_TOM, FM_METAL, FM_BELL, FM_WOOD, FM_GROWL, NFM };
extern const char *const FM_NAME[NFM];
/* the master effect's types */
enum MfxType { MFX_ISOLATOR, MFX_CRUSHER, MFX_SATURATOR, MFX_FLANGER, MFX_PHASER, MFX_VINYL, NMFX };
extern const char *const MFX_NAME[NMFX];
extern const char *const MFX_CTRL[NMFX][3];
/* the delay's times, in beats */
constexpr int NDIV = 7;
extern const float DIV_BEATS[NDIV];
extern const char *const DIV_NAME[NDIV];
/* the fill: every n bars */
constexpr int NFILL = 5;
extern const int FILL_BARS[NFILL];

void paramText(int p, float v, char *out, int n);
inline int stepOf(int p, float v)
{
    int s = params()[(size_t)p].steps;
    int i = (int)(v * (float)(s - 1) + 0.5f);
    return i < 0 ? 0 : (i > s - 1 ? s - 1 : i);
}
inline float valueOf(int p, int step)
{
    int s = params()[(size_t)p].steps;
    return s > 1 ? (float)step / (float)(s - 1) : 0.0f;
}
inline float bpmOf(float v) { return 40.0f + 200.0f * v; }
inline float bpmToValue(float b) { return (b - 40.0f) / 200.0f; }
float tuneSemis(float v);                 /* -12 .. +12 */
float decayScale(float v);                /* 0.25 .. 4 (the circuit's own decay times this) */
float cutoffHz(float v);                  /* 40 Hz .. 20 kHz (1: open) */
float nudgeMs(float v);                   /* -30 .. +30 ms */
} // namespace tr
