/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* T000R!'s engine, without JUCE: the ten drum circuits (modelled after the classic 808 and 909 rhythm machines: the
 * bridged-T resonators, the pitch-swept triangle cores, the six square-wave metal, the filtered noise - none of their
 * samples, but measured against recordings of the real machines: tools/voicecal.py), each with the analog part of a
 * real unit (its own tolerances, every hit a little different, the drift, a transistor VCA), each channel through its filter, compressor and pan into the mix (or its own output), the reverb and delay
 * sends; then the master effect, the analog effect (a state-variable filter and drive) and the master.
 *
 * The sequencer: the classic TR way - 16 steps, eight variations A..H (chained or one at a time), every channel its
 * own LAST step (so they can drift against each other), an accent lane; per step a probability, a HAT TRICK (2, 3 or 4
 * hits in the step) and an OFFSIDE push (early or late); swing; and STOPPAGE TIME, the fill that rolls in at the end of
 * every n bars (or once, when FILL IN is pressed) - the crash that follows it is a goal: the display cheers. */
#pragma once
#include "Params.h"
#include "../common/SwtdLead.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tr
{
constexpr int NSTEP = 16, NVAR = 8;

struct Step {
    uint8_t on = 0;
    uint8_t prob = 4;      /* 1..4: 25 / 50 / 75 / 100 % */
    uint8_t sub = 1;       /* 1..4: hits in the step (HAT TRICK) */
    int8_t nudge = 0;      /* -3..+3: OFFSIDE, in 1/12 of a step */
};
struct Variation {
    Step s[NTR][NSTEP];
    uint8_t accent[NSTEP] = {};
    uint8_t last[NTR];     /* 1..16 */
    Variation()
    {
        for (auto &l : last)
            l = NSTEP;
    }
    bool empty() const;
};
struct Pattern {
    Variation v[NVAR];
    uint8_t chain = 1;     /* a bit per variation: the ones that play, in turn A..H */
};

int leadLength(const Variation &v);   /* how long a host shows it: all tracks round, whole bars; 0: more than 64 steps */

struct Transport {
    bool playing = false;
    double ppq = 0.0;      /* in beats, at the block's first sample */
    double bpm = 120.0;
    double end = std::nan("");   /* where the block ends (NaN: from the tempo): the next one starts exactly there */
};

/* a sample of the user's, loaded for a channel (mono, at its own rate) */
struct SampleData {
    std::vector<float> d;
    float rate = 48000.0f;
    std::string name;
};
/* a drum voice: one channel's circuit (both circuits for a layer channel) */
struct Voice {
    int track = 0;
    float sr = 48000.0f;
    float t = 1e9f;              /* seconds since the hit */
    float vel = 0.0f, acc = 0.0f;
    bool active = false;
    /* the oscillators, filters, envelopes (what each circuit uses of them) */
    double ph[8] = {};
    float y[24] = {};
    float fade = 1.0f;           /* (a choke or a retrigger: a quick fade before the new hit) */
    float last = 0.0f, tail = 0.0f;  /* (what still sounded of the hit before: it fades under the new one) */
    float tailK = 0.985f, fadeK = 0.9965f;   /* (a sample's step of both fades: 1.4 and 5.9 ms at every rate) */
    uint32_t rng = 0x12345678u;
    /* the analog part: this unit's own parts (each circuit, 808 and 909, its own tolerances), each hit a little
     * different, the slow drift of a warm circuit; the six metal oscillators each a little off and never quite square */
    float tolTune[2] = {1.0f, 1.0f}, tolDecay[2] = {1.0f, 1.0f}, tolLevel[2] = {1.0f, 1.0f};
    float hitTune = 1.0f, hitDecay = 1.0f, hitLevel = 1.0f;
    float drift = 0.0f, driftTo = 0.0f;
    int driftCnt = 0;
    float metalDet[6] = {1, 1, 1, 1, 1, 1}, metalPw[6] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    float clapGap[4] = {1, 1, 1, 1};
    float vcaDc = 0.0f, vcaX = 0.0f, vcaPole = 0.998f;
    const SampleData *sample = nullptr;   /* (the SAMPLE engine's: set by the engine each block) */
    double spos = 0.0;                    /* (where the sample plays) */
    float fmHit(const float *p, float kk, float dk, float &ampMax);
    float sampleHit(float kk, float dk, float &ampMax);
    void prepare(float sampleRate, uint32_t seed);
    void trigger(float velocity, float accent);
    void choke() { if (active) fade = fade < 0.999f ? fade : 0.999f; }   /* (choked twice: it goes on fading) */
    float process(const float *p);   /* p: the channel's TrackParams, 0..1 */
    float noise();
    float uni() { return noise() * 0.5f + 0.5f; }
};

class Engine
{
public:
    Engine();
    void prepare(float sampleRate);
    void setParam(int p, float v) { param[(size_t)p] = v; }
    float getParam(int p) const { return param[(size_t)p]; }
    /* L, R: the mix. out: per channel its own stereo pair (out[2t], out[2t+1]) - a channel with one gets no mix */
    void process(float *L, float *R, int n, const Transport &t, float *const *out = nullptr);

    /* the DAW went back a loop of so many beats (0: it jumped elsewhere): a fill and its goal go on over the seam */
    void rebase(double beats);

    /* a hit from the step keys or MIDI, now */
    void hit(int track, float vel);
    Pattern pat;
    /* A HOST LEADS (D4WN's BEAT, SWTD Link): it says with a note when a step of a variation plays; the chance, the HAT TRICK,
       OFFSIDE, swing and accent come from here, and so do the fills and the goal after one. beats: the note's place in the
       song. false: no hit there */
    bool led = false;
    bool hostHit(int track, int variation, double beats);
    int curVar = 0;              /* the variation that plays (when only one is chained) and is edited */
    bool fillOnce = false;       /* FILL IN pressed: the next bar is a fill */
    /* morph: the target sound; the MORPH slider blends the knobs' sound into it */
    std::vector<float> morphTarget;
    bool morphSet = false;
    /* each channel's sample (the SAMPLE engine): set from the message thread, the old one kept alive by its owner */
    std::atomic<const SampleData *> samples[NTR];
    float ccFilter = 0.0f;       /* MIDI CC 74: pushes the analog filter around its knob (-1..1) */
    /* a channel with its own output stays in the mix too (most hosts can't say whether an output is really used) */
    bool outsAlsoMix = false;
    uint32_t unitSeed = 0;       /* this unit's parts (set before prepare): the circuits' own tolerances */

    /* what the panel shows */
    std::atomic<int> stepNow{-1};          /* the 16th within the bar (-1: stopped) */
    std::atomic<int> varNow{0};
    std::atomic<int> barNow{0};
    std::atomic<int> score{0};             /* goals: fills that landed */
    std::atomic<uint32_t> goalAt{0};       /* (a counter: it changes on each goal) */
    std::atomic<bool> inFill{false};
    std::atomic<uint32_t> flash{0};        /* a bit per channel: a hit since the panel last looked */
    std::atomic<uint32_t> fired[NTR] = {};  /* the sequencer's hits on each channel so far (for the clock's test) */
    std::atomic<float> level[NTR];
    std::atomic<float> masterLevel{0.0f};

private:
    float sr = 48000.0f;
    std::vector<float> param;
    float tp[NTR][NTP] = {};     /* the channels' parameters this block (after morph) */
    float gp[NGLOBAL] = {};
    float tpT[NTR][NTP] = {};    /* what the knobs ask for: tp/gp glide there (no click when a knob jumps) */
    float gpT[NGLOBAL] = {};
    bool glided = false;
    void glide(int n);
    Voice voice[NTR];
    /* the channels' processing */
    struct Strip {
        float s1 = 0, s2 = 0;            /* the filter */
        float compEnv = 0.0f;
        float lvl = 0.0f;
        float fmix = -1.0f;              /* the filter's share (it fades in and out: no click) */
    } strip[NTR];
    /* the sequencer */
    uint32_t rnd = 0x9e3779b9u;
    float rand01();
    struct Ev {
        int pos;
        int track;
        float vel, acc;
    };
    std::vector<Ev> evs;
    long lastBarStarted = -999999;
    long fillBar = -1000;        /* the bar that is a fill */
    long crashBar = -1000;         /* the bar after it: the crash on its first step */
    bool wasPlaying = false;
    int ledVar = 0;
    double bpmNow = 120.0;
    struct Due { float vel, acc; uint8_t prob; long kk; };
    swtd::LeadGrid grid;
    swtd::LeadQueue<Due> due;
    bool dice(long kk, int t, int prob) const;
    void collect(double ppq0, double ppq1, double spb, double bpm, int n);
    int varOfBar(long bar) const;
    /* the effects */
    std::vector<float> dlyL, dlyR;
    int dlyW = 0;
    float dlyLp[2] = {}, dlyTimeS = 0.3f;
    struct Comb {
        std::vector<float> b;
        int i = 0;
        float lp = 0.0f;
    } combL[8], combR[8];
    struct AP {
        std::vector<float> b;
        int i = 0;
    } apL[4], apR[4];
    std::vector<float> preDly;
    int preW = 0;
    /* the master effect */
    float mfxS[8] = {};
    std::vector<float> modL, modR;
    int modW = 0;
    float lfo = 0.0f;
    float crushHold[2] = {}, crushCnt = 0.0f;
    float apState[2][6] = {};
    float vinylLp[2] = {}, vinylWow = 0.0f, vinylWowTo = 0.0f, vinylPop = 0.0f;
    /* the analog effect */
    float afx[2][2] = {};
    float dcL = 0, dcR = 0, dcLx = 0, dcRx = 0;
    float busLp[2] = {0, 0}, busA = 0.9f;     /* the summing bus: its top end */
    float sideEnv = 0.0f;
    float mfxW = 0.0f, afxW = 0.0f;   /* the effects' share (they fade in and out: no click) */
    bool playingNow = false;
    void mfx(float &l, float &r);
    void render(float *L, float *R, int n, float *const *out, int base);
};

/* the factory presets: sound and pattern */
struct Preset {
    const char *name;
    float tempo;
    std::vector<std::pair<int, float>> values;   /* the parameters not at their default */
    Pattern pat;
};
const std::vector<Preset> &factoryPresets();
/* the preset's parameters, all of them (0..1) */
void presetValues(const Preset &p, float *v);
/* the pattern into text and back (the project, the preset files) */
std::string patternToString(const Pattern &p);
Pattern patternFromString(const std::string &s);
} // namespace tr
