/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace tr
{
namespace
{
constexpr float PI = 3.14159265358979f;
constexpr float TWO_PI = 6.28318530717959f;
inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float sat(float x) { return std::tanh(x); }
/* a soft clip that keeps small signals as they are */
inline float soft(float x) { return x / (1.0f + std::fabs(x) * 0.35f); }
inline float tri(double ph)
{
    float f = (float)(ph - std::floor(ph));
    return 4.0f * std::fabs(f - 0.5f) - 1.0f;
}
inline float shapeSine(float t) { return t * (1.5f - 0.5f * t * t); }   /* a triangle bent towards a sine (the 909's core) */
inline float sq(double ph) { return (ph - std::floor(ph)) < 0.5 ? 1.0f : -1.0f; }
inline float onepole(float &s, float x, float a) { return s += a * (x - s); }
inline float coef(float hz, float sr) { return 1.0f - std::exp(-TWO_PI * std::min(hz, sr * 0.45f) / sr); }

/* a state-variable filter (topology-preserving): the band-pass, low-pass and high-pass at once */
struct SvfOut {
    float lp, bp, hp;
};
inline SvfOut svf(float &s1, float &s2, float x, float hz, float res, float sr)
{
    float g = std::tan(PI * std::min(hz, sr * 0.45f) / sr);
    float k = 2.0f - 2.0f * std::min(res, 0.98f);
    float a1 = 1.0f / (1.0f + g * (g + k));
    float v3 = x - s2;
    float v1 = a1 * s1 + g * a1 * v3;
    float v2 = s2 + g * v1;
    s1 = 2.0f * v1 - s1;
    s2 = 2.0f * v2 - s2;
    return {v2, v1, x - k * v1 - v2};
}

/* the six square waves of the 808's metal (cymbal and hats), in Hz */
const float METAL[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
} // namespace

/* ============================================================================ the voices */
/* Measured against recordings of the real machines (tools/voicecheck.py): pitch and its sweep, the decay, the
 * spectrum in octaves, for every circuit at its knobs' middle - see the numbers in the comments. */
namespace
{
/* the BEND-style depth: the original's own amount with the knob at its default (0.4), none at 0, a lot at 1 */
inline float depthAt(float c, float orig, float most)
{
    return c <= 0.4f ? orig * (c / 0.4f) * (c / 0.4f) : orig + (most - orig) * (c - 0.4f) / 0.6f;
}
/* a two-pole high-pass / band-pass, by hand (state in s[0], s[1]) */
inline float hp2(float *s, float x, float hz, float sr) { return svf(s[0], s[1], x, hz, 0.12f, sr).hp; }
inline float lp2(float *s, float x, float hz, float sr) { return svf(s[0], s[1], x, hz, 0.12f, sr).lp; }
inline float bp(float *s, float x, float hz, float res, float sr) { return svf(s[0], s[1], x, hz, res, sr).bp; }
/* a pulse-width square: never exactly 50 % on the real thing */
inline float pw(double ph, float w) { return (ph - std::floor(ph)) < w ? 1.0f : -1.0f; }
} // namespace

float Voice::noise()
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float)(int32_t)rng * (1.0f / 2147483648.0f);
}

void Voice::prepare(float sampleRate, uint32_t seed)
{
    sr = sampleRate;
    rng = 0x9e3779b9u ^ (seed * 2654435761u) ^ ((uint32_t)track * 40503u + 17u);
    for (int i = 0; i < 8; ++i)
        noise();
    /* the parts of this unit: tune within a few cents, decay and level within a few percent (per circuit) */
    for (int c = 0; c < 2; ++c) {
        tolTune[c] = 1.0f + noise() * 0.006f;
        tolDecay[c] = 1.0f + noise() * 0.05f;
        tolLevel[c] = 1.0f + noise() * 0.04f;
    }
    for (int i = 0; i < 6; ++i) {
        metalDet[i] = 1.0f + noise() * 0.012f;
        metalPw[i] = 0.5f + noise() * 0.035f;
    }
    for (int i = 0; i < 8; ++i)
        ph[i] = (double)uni();
    drift = driftTo = 0.0f;
    vcaPole = std::exp(-TWO_PI * 18.0f / sr);   /* (the coupling capacitor: 18 Hz) */
    tailK = std::pow(0.985f, 48000.0f / sr);    /* (tuned at 48 kHz, the same time at every rate) */
    fadeK = std::pow(0.9965f, 48000.0f / sr);
    active = false;
}

void Voice::trigger(float velocity, float accent)
{
    /* (what still sounds of the last hit fades out under the new one: no click) */
    tail = active ? last : 0.0f;   /* (as it left the voice: its velocity and a choke's fade are in it) */
    if (active)
        vcaX = vcaDc = 0.0f;       /* (the VCA's capacitor held the old hit too: it would sound twice) */
    t = 0.0f;
    vel = velocity;
    acc = accent;
    active = true;
    fade = 1.0f;
    /* no two hits alike: a hair of pitch, length and loudness */
    hitTune = 1.0f + noise() * 0.0025f;
    hitDecay = 1.0f + noise() * 0.03f;
    hitLevel = 1.0f + noise() * 0.035f;
    const bool metal = track == T_CH || track == T_OH || track == T_CC || track == T_RC;
    if (!metal) {
        /* (a membrane starts from rest: its oscillators are started by the hit) */
        for (auto &p : ph)
            p = 0.0;
    } else {
        /* (the metal's six oscillators run all the time: the hit meets them wherever they are) */
        for (auto &p : ph)
            p += (double)uni();
    }
    for (int i = 0; i < 4; ++i)
        clapGap[i] = 1.0f + noise() * 0.12f;
    for (int i = 0; i < 22; ++i)
        y[i] = 0.0f;
    spos = 0.0;
}

float Voice::process(const float *p)
{
    if (!active)
        return 0.0f;
    const float dt = 1.0f / sr;
    /* the drift: a slow wander of a few cents, a new aim every so often */
    if (--driftCnt <= 0) {
        driftCnt = (int)(sr * 0.25f);
        driftTo = driftTo * 0.85f + noise() * 0.0012f;
    }
    drift += (driftTo - drift) * 2e-5f;
    const float kk = std::pow(2.0f, tuneSemis(p[TP_TUNE]) / 12.0f) * hitTune * (1.0f + drift);
    const float dk = decayScale(p[TP_DECAY]) * hitDecay * (1.0f + acc * 0.2f);
    const float k8 = kk * tolTune[0], k9 = kk * tolTune[1];
    const float ds8 = dk * tolDecay[0], ds9 = dk * tolDecay[1];
    const float c1 = p[TP_CTRL1], c2 = p[TP_CTRL2], c3 = p[TP_CTRL3];
    const float mix = p[TP_MIX];
    const bool layer = isLayer(track);
    const bool m909 = p[TP_MODEL] >= 0.5f;
    float a808 = layer ? std::cos(mix * PI * 0.5f) : (m909 ? 0.0f : 1.0f);
    float a909 = layer ? std::sin(mix * PI * 0.5f) : (m909 ? 1.0f : 0.0f);
    /* (each circuit's level, so the kit sits as before: dB) */
    static const float G808[NTR] = {1.000f, 1.084f, 1.122f, 1.216f, 1.202f, 0.871f, 0.861f, 1.288f, 1.396f, 1.189f};
    static const float G909[NTR] = {1.161f, 1.202f, 1.175f, 1.202f, 1.189f, 1.084f, 0.832f, 1.023f, 1.462f, 1.059f};
    a808 *= tolLevel[0] * G808[track];
    a909 *= tolLevel[1] * G909[track];
    float out = 0.0f, ampMax = 0.0f;

    const int eng = (int)(p[TP_ENGINE] * (float)(NENG - 1) + 0.5f);
    if (eng == ENG_FM)
        out = fmHit(p, kk, dk, ampMax);
    else if (eng == ENG_SAMPLE)
        out = sampleHit(kk, dk, ampMax);
    else
    switch (track) {
    case T_BD: {
        float o = 0.0f;
        if (a808 > 0.01f) {
            /* 808: the bridged-T rung by a 1 ms pulse. Measured: 58 Hz at 5 ms, 56 at 20, 52 at 50, 50.5 Hz at rest;
             * at DECAY's middle -40 dB after ~0.6 s; the second harmonic 13 dB under the fundamental; TONE opens the
             * pulse's low-pass (2 kHz band from -47 to -33 dB) */
            float f = 50.5f * k8 * (1.0f + 0.17f * std::exp(-t / 0.045f));
            ph[0] += f * dt;
            float amp = std::exp(-t / (0.19f * std::pow(ds8, 1.55f)));
            float s = std::cos(TWO_PI * (float)ph[0]) * (t < 0.0008f ? t / 0.0008f : 1.0f);   /* (rung: no DC) */
            float on = 1.0f - std::exp(-t / 0.002f);
            float body = (sat(2.0f * s) * (1.0f / 0.964f) + 0.3f * on * (s * s - 0.5f)) * amp;
            float pulse = t < 0.001f ? std::sin(PI * t / 0.001f) : 0.0f;
            float lpf = 160.0f + 14000.0f * c2 * c2 * c2;
            float cl = onepole(y[1], onepole(y[0], pulse, coef(lpf, sr)), coef(lpf * 1.6f, sr));
            o += a808 * (body + cl * (0.6f + 2.2f * c1));
            ampMax = std::max(ampMax, amp);
        }
        if (a909 > 0.01f) {
            /* 909: a triangle core shaped towards a sine, swept from ~200 Hz down to 50 (TONE: the sweep's length,
             * 8 ms .. 34 ms - the 909's own TUNE); the VCA falls 8 dB in the first 50 ms, then the decay (-40 dB
             * after 0.1 .. 0.32 s); ATTACK: the click - a short pulse and a breath of noise */
            float fe = 49.0f * k9, fs = (185.0f + 45.0f * c2) * k9;
            float f = fe + (fs - fe) * std::exp(-t / (0.006f + 0.018f * c2));
            ph[1] += f * dt;
            float amp = std::exp(-t / (0.062f * ds9)) * (1.0f + 0.45f * std::exp(-t / 0.018f)) * (1.0f / 1.45f);
            amp *= t < 0.0004f ? t / 0.0004f : 1.0f;
            float tr = tri(ph[1] + 0.25);
            float core = (shapeSine(tr) * 0.62f + tr * 0.38f) * amp;
            float nz = noise();
            float pulse = t < 0.0006f ? 1.0f : 0.0f;
            float click = lp2(y + 4, pulse * 0.8f + hp2(y + 2, nz, 700.0f, sr) * std::exp(-t / 0.005f) * 0.45f, 2200.0f, sr);
            float air = hp2(y + 6, nz, 3500.0f, sr) * std::exp(-t / 0.012f) * 0.012f;
            o += a909 * (core * 1.05f + click * (0.15f + 0.9f * c1) + air);
            ampMax = std::max(ampMax, amp);
        }
        float drv = 1.0f + c3 * c3 * 9.0f;
        out = sat(o * drv * (1.0f + acc * 0.3f)) / sat(drv * 0.85f);
        break;
    }
    case T_SD: {
        float nz = noise();
        float snd = 0.0f;
        if (a808 > 0.01f) {
            /* 808: two resonators, 172 and 339 Hz (TONE: from the low one alone to the high one almost as loud);
             * -40 dB after 0.13 s; the snares: high-passed noise, brightest around 4 kHz */
            ph[0] += 172.0f * k8 * (1.0f + 0.03f * std::exp(-t / 0.01f)) * dt;
            ph[1] += 339.0f * k8 * dt;
            float e1 = std::exp(-t / (0.024f * ds8)), e2 = std::exp(-t / (0.014f * ds8));
            const float rise = t < 0.0005f ? t / 0.0005f : 1.0f;
            float s1 = std::cos(TWO_PI * (float)ph[0]) * rise, s2 = std::cos(TWO_PI * (float)ph[1]) * rise;
            float on = 1.0f - std::exp(-t / 0.0015f);   /* (the even part eases in: no step at the hit) */
            float body = (1.0f - 0.7f * c2) * (s1 + 0.25f * on * (s1 * s1 - 0.5f)) * e1 + (0.04f + 1.3f * c2) * (s2 + 0.4f * on * (s2 * s2 - 0.5f)) * e2;
            float nDec = (0.01f + 0.06f * c3) * ds8;
            float hp = hp2(y + 0, nz, 1000.0f, sr);
            float sn = lp2(y + 2, hp, 7500.0f, sr) * std::exp(-t / nDec) * (2.3f * c1);
            snd += a808 * (body * 0.95f + sn);
            ampMax = std::max(ampMax, std::max(e1, std::exp(-t / nDec)));
        }
        if (a909 > 0.01f) {
            /* 909: two triangle cores (178 Hz and 1.47 times that) bent down in the first ms; the noise brighter
             * than the 808's (its peak near 8 kHz), TONE: its brightness, SNAP DEC: its length */
            float bend = 1.0f + 0.22f * std::exp(-t / 0.008f);
            ph[2] += 178.0f * k9 * bend * dt;
            ph[3] += 262.0f * k9 * bend * dt;
            float e1 = std::exp(-t / (0.032f * ds9)), e2 = std::exp(-t / (0.022f * ds9));
            float body = tri(ph[2] + 0.25) * e1 * 0.9f + tri(ph[3] + 0.25) * e2 * 0.6f;
            float lp = lp2(y + 6, nz, 6000.0f + 12000.0f * c2, sr);
            float hp = hp2(y + 8, lp, 1100.0f, sr);
            float nDec = (0.018f + 0.085f * c3) * ds9;
            float nEnv = std::exp(-t / nDec) * 0.8f + std::exp(-t / 0.006f) * 0.4f;
            float sn = hp * nEnv * (0.2f + 1.7f * c1);
            snd += a909 * (body + sn);
            ampMax = std::max(ampMax, std::max(e1, nEnv));
        }
        out = soft(snd * (1.0f + acc * 0.35f));
        break;
    }
    case T_LT:
    case T_HT: {
        const bool lo = track == T_LT;
        float nz = noise();
        float o = 0.0f;
        if (a808 > 0.01f) {
            /* 808: a sine at 89 / 187 Hz, a few percent sharp at the start (BEND makes more of it), -40 dB after
             * 0.4 / 0.2 s, a breath of pink noise on the hit */
            float f = (lo ? 89.0f : 187.0f) * k8 * (1.0f + depthAt(c1, 0.06f, 0.6f) * std::exp(-t / 0.03f));
            ph[0] += f * dt;
            float amp = std::exp(-t / ((lo ? 0.07f : 0.032f) * ds8));
            float pn = onepole(y[0], nz, coef(1500.0f, sr)) * std::exp(-t / 0.012f) * c2 * c2 * 0.06f;
            const float sh = lo ? 2.0f : 1.5f;
            float ring = std::cos(TWO_PI * (float)ph[0]) * (t < 0.0006f ? t / 0.0006f : 1.0f);   /* (a resonator rung by a pulse: no DC) */
            o += a808 * (sat(sh * ring) / sat(sh) * amp + pn);
            ampMax = std::max(ampMax, amp);
        }
        if (a909 > 0.01f) {
            /* 909: a triangle (its third harmonic 18 dB down), from 1.3 times the pitch down to it in ~40 ms, then
             * sinking a little further (100 / 145 Hz in the middle); a noise burst on the hit */
            float base = (lo ? 100.0f : 145.0f) * k9;
            float f = base * (0.93f + 0.07f * std::exp(-t / 0.35f) + depthAt(c1, 0.32f, 1.4f) * std::exp(-t / 0.04f));
            ph[1] += f * dt;
            ph[2] += f * 0.667f * dt;
            const float drop = lo ? 0.35f : 0.8f;
            float amp = std::exp(-t / ((lo ? 0.1f : 0.075f) * ds9)) * (1.0f + drop * std::exp(-t / 0.03f)) / (1.0f + drop);
            float n2 = lp2(y + 4, bp(y + 2, nz, base * 7.0f, 0.2f, sr), lo ? 4000.0f : 7500.0f, sr) * (std::exp(-t / 0.03f) + 0.3f * amp) * c2 * c2 * 2.2f;
            o += a909 * ((tri(ph[1]) + std::sin(TWO_PI * (float)ph[2]) * 0.45f) * amp + n2);
            ampMax = std::max(ampMax, amp);
        }
        float drv = 1.0f + c3 * c3 * 7.0f;
        out = sat(o * drv * (1.0f + acc * 0.3f)) / sat(drv * 0.85f);
        break;
    }
    case T_RS: {
        float o;
        if (!m909) {
            /* 808: two tiny resonators (500 Hz, 1.7 kHz) clipped, over in 15 ms */
            float e = std::exp(-t / (0.003f * ds8));
            ph[0] += 495.0f * k8 * dt;
            ph[1] += 1690.0f * k8 * dt;
            o = sat((std::sin(TWO_PI * (float)ph[0]) * (1.0f - c1 * 0.6f) + std::sin(TWO_PI * (float)ph[1]) * (0.8f + c1)) * e * 5.0f) * 0.8f;
            o = hp2(y + 0, o, 220.0f, sr);
            ampMax = e;
        } else {
            /* 909: three short tones and a click, its energy around 250 - 500 Hz, -20 dB after 25 ms */
            float e = std::exp(-t / (0.0085f * ds9));
            ph[0] += 250.0f * k9 * dt;
            ph[1] += 455.0f * k9 * dt;
            ph[2] += 1020.0f * k9 * dt;
            float nz = lp2(y + 2, noise(), 7000.0f, sr) * std::exp(-t / 0.003f);
            o = (std::sin(TWO_PI * (float)ph[0]) * 1.2f + std::sin(TWO_PI * (float)ph[1]) * 0.8f +
                 std::sin(TWO_PI * (float)ph[2]) * (0.05f + 0.3f * c1)) * e + nz * 0.7f;
            o = hp2(y + 0, o, 90.0f + 300.0f * c1, sr);
            ampMax = e;
        }
        out = o * 0.9f * (1.0f + acc * 0.3f);
        break;
    }
    case T_HC: {
        /* noise through a broad band-pass near 1.1 kHz, struck three times ~10 ms apart (never quite evenly), the
         * fourth the loud one (it falls 20 dB in 70 ms), then the room's tail ~22 dB down, fading over 0.4 s.
         * SPREAD: the claps' spacing and the tail */
        const float sd = m909 ? ds9 : ds8;
        float gap = (m909 ? 0.0095f : 0.0105f) + 0.01f * (c1 - 0.5f);
        float o = 0.0f, burst = 0.0f;
        float at = 0.0f;
        for (int i = 0; i < 4; ++i) {
            float tb = t - at;
            if (tb >= 0.0f)
                burst += (i < 3 ? std::exp(-tb / 0.0028f) * 0.75f : std::exp(-tb / (0.02f * sd)));
            at += gap * clapGap[i];
        }
        float tailT = t - at + gap;
        float tail = tailT > 0.0f ? std::exp(-tailT / ((m909 ? 0.13f : 0.17f) * sd * (0.6f + 0.8f * c1))) * 0.1f : 0.0f;
        float nz = hp2(y + 4, noise(), 650.0f, sr);
        float b1 = bp(y + 0, nz, (m909 ? 1150.0f : 1050.0f) * (m909 ? k9 : k8), 0.62f, sr);
        float h = bp(y + 2, nz, m909 ? 3400.0f : 3000.0f, 0.25f, sr);
        o = (b1 * 2.4f + h * (m909 ? 0.7f : 0.55f)) * (burst + tail);
        out = o * (1.0f + acc * 0.3f);
        ampMax = std::max(burst, tail * 8.0f);
        break;
    }
    case T_CH:
    case T_OH:
    case T_CC:
    case T_RC: {
        /* the metal: six square waves at odd ratios (each a little off, none quite 50 %). 808: through band-passes
         * and high-passes. 909: its sounds lived in 6-bit memories - the metal and noise quantised before the VCA,
         * so the grain rides with the sound */
        const float fk = (m909 ? k9 : k8) * (track == T_RC && m909 ? 1.62f : 1.0f);
        float m = 0.0f;
        for (int i = 0; i < 6; ++i) {
            ph[i] += METAL[i] * fk * metalDet[i] * dt;
            if (ph[i] > 1e6)
                ph[i] -= std::floor(ph[i]);
            m += pw(ph[i], metalPw[i]);
        }
        m *= (1.0f / 6.0f);
        float nz = noise();
        float o = 0.0f, amp = 0.0f;
        const float tone = c1;
        const float sd = m909 ? ds9 : ds8;
        if (track == T_CH || track == T_OH) {
            if (!m909) {
                /* 808: CH -40 dB after 75 ms (a short hold, then ~20 ms), OH held long and then cut off;
                 * the band from 8 to 16 kHz, 4 kHz 13 dB down, 2 kHz 30 */
                if (track == T_CH)
                    amp = std::exp(-std::max(0.0f, t - 0.006f) / (0.021f * sd));
                else {
                    amp = std::exp(-t / (0.3f * sd));
                    float cut = 0.33f * sd;
                    if (t > cut)
                        amp *= std::exp(-(t - cut) / 0.012f);
                }
                float b = bp(y + 0, m, 7600.0f, 0.5f, sr);
                float h = hp2(y + 2, hp2(y + 4, b, 5600.0f + 2500.0f * (tone - 0.5f), sr), 6000.0f, sr);
                o = h * amp * 3.6f;
            } else {
                /* 909: CH -33 dB after 0.1 s, OH -30 after 0.3 s; the spectrum broad (2 kHz 13 dB under the
                 * 8 kHz peak, even 250 Hz only 14 down - the memories' grain) */
                if (track == T_CH)
                    amp = std::exp(-std::max(0.0f, t - 0.008f) / (0.024f * sd));
                else
                    amp = std::exp(-std::max(0.0f, t - 0.012f) / (0.075f * sd)) * (t < 0.002f ? t / 0.002f : 1.0f);
                float src = m * 0.55f + nz * 0.55f;
                /* (the lower band in opposite phase: two-pole high- and low-pass cancel at their crossing otherwise) */
                float shaped = hp2(y + 0, src, 3900.0f + 3000.0f * (tone - 0.5f), sr) * 1.5f -
                               lp2(y + 6, hp2(y + 2, src, 200.0f, sr), 3800.0f, sr) * 0.42f;
                float q = std::round(shaped * 31.0f) / 31.0f;
                o = lp2(y + 4, q, 13000.0f, sr) * amp * 1.8f;
            }
        } else if (track == T_CC) {
            if (!m909) {
                /* 808 cymbal: two bands of the metal, the lower dying first (-10 dB after 0.1 s), the upper ringing
                 * on for well over a second; 8 kHz the peak, 4 kHz 8 dB down, 1 kHz 32 (TONE: the balance) */
                amp = std::exp(-t / (0.45f * sd));
                float eLo = std::exp(-t / (0.08f * sd));
                float lo = hp2(y + 4, bp(y + 0, m, 3440.0f, 0.45f, sr), 1800.0f, sr);
                float hi = hp2(y + 6, bp(y + 2, m, 7800.0f, 0.5f, sr), 5200.0f, sr);
                o = (lo * eLo * (1.0f - tone) * 0.45f + hi * (amp * 0.42f + eLo * 1.0f) * (0.7f + tone * 0.6f)) * 3.0f;
                ampMax = std::max(amp, eLo);
            } else {
                /* 909 crash: a 10 ms swell, -11 dB after 0.4 s, -25 after 0.8; bright and broad - 4 and 8 kHz
                 * level, 2 kHz 10 down, and the grain below */
                amp = std::exp(-std::max(0.0f, t - 0.04f) / (0.3f * sd)) * (t < 0.01f ? 0.35f + 65.0f * t : 1.0f);
                const float end = 0.72f * sd;   /* (the memory runs out: the sample ends) */
                if (t > end)
                    amp *= std::exp(-(t - end) / 0.05f);
                float src = m * 0.5f + nz * 0.65f;
                float shaped = hp2(y + 0, src, 3600.0f + 3000.0f * (tone - 0.5f), sr) * 1.5f -
                               lp2(y + 6, hp2(y + 2, src, 520.0f, sr), 4000.0f, sr) * 0.7f;
                float q = std::round(shaped * 31.0f) / 31.0f;
                o = lp2(y + 4, q, 11000.0f, sr) * amp * 1.7f;
            }
        } else {
            if (!m909) {
                /* (the 808 has no ride: its cymbal's ping - the metal's lower band and a bell, shorter) */
                ph[6] += 820.0f * k8 * dt;
                amp = std::exp(-t / (0.5f * sd));
                float lo = hp2(y + 2, bp(y + 0, m, 3440.0f * k8, 0.6f, sr), 1400.0f, sr);
                float hi = hp2(y + 6, bp(y + 4, m, 7800.0f, 0.5f, sr), 5200.0f, sr);
                o = (lo * 1.6f + hi * 0.9f + std::sin(TWO_PI * (float)ph[6]) * 0.25f * (0.4f + tone)) * amp * 1.8f;
            } else {
                /* 909 ride: -8 dB after 0.15 s, -23 after 0.6; 8 kHz the peak, 16 kHz 3 down, 2 kHz 15 */
                amp = std::exp(-t / (0.16f * sd)) * (t < 0.001f ? t / 0.001f : 1.0f);
                const float end = 0.62f * sd;
                if (t > end)
                    amp *= std::exp(-(t - end) / 0.06f);
                ph[6] += 3150.0f * k9 * dt;
                ph[7] += 4720.0f * k9 * dt;
                float src = m * 0.75f + nz * 0.3f;
                float shaped = hp2(y + 0, src, 4800.0f + 3000.0f * (tone - 0.5f), sr) * 1.5f + hp2(y + 2, src, 1500.0f, sr) * 0.15f;
                float bell = (std::sin(TWO_PI * (float)ph[6]) + std::sin(TWO_PI * (float)ph[7]) * 0.7f) * 0.12f * (0.3f + tone);
                float q = std::round(shaped * 31.0f) / 31.0f;
                o = (lp2(y + 4, q, 14000.0f, sr) * 1.6f + bell) * amp * 1.3f;
            }
        }
        out = o * (1.0f + acc * 0.3f);
        ampMax = std::max(ampMax, amp);
        break;
    }
    default:
        break;
    }
    if (!layer && eng == ENG_ANALOG)
        out *= m909 ? a909 : a808;
    /* the channel's VCA: a transistor stage - a touch of the second harmonic, the peaks rounded, the DC let out -
     * and the faint hiss that comes through while it plays */
    {
        float x = out * hitLevel;
        x = x + 0.015f * x * x;
        x = x / (1.0f + 0.12f * std::fabs(x));
        float yv = x - vcaX + vcaPole * vcaDc;
        vcaX = x;
        vcaDc = yv;
        out = yv + noise() * 0.00012f * std::min(1.0f, ampMax * 30.0f);
    }
    out *= vel;
    if (tail != 0.0f) {   /* (after the velocity: the old hit keeps its own) */
        out += tail;
        tail *= tailK;
        if (std::fabs(tail) < 1e-5f)
            tail = 0.0f;
    }
    if (fade < 1.0f) {
        fade *= fadeK;
        out *= fade;
        if (fade < 1e-4f)
            active = false;
    }
    last = out;
    t += dt;
    if (t > 0.05f && ampMax < 2e-4f && tail == 0.0f)
        active = false;
    return out;
}

/* FM: a carrier and a modulator (METAL: two, at clangorous ratios), each type its own pitch, ratio, sweep and
 * envelopes - the digital side next to the circuits. TUNE and DECAY as on the circuits, CTRL 1 the FM's depth. */
float Voice::fmHit(const float *p, float kk, float dk, float &ampMax)
{
    struct Ty { float base, ratio, idx, modDec, ampDec, sweep, sweepT, noise, fb; };
    static const Ty TY[NFM] = {
        {48.0f, 1.0f, 3.0f, 0.03f, 0.45f, 3.0f, 0.018f, 0.0f, 0.0f},     /* KICK: a deep sine, swept, a click of FM */
        {185.0f, 1.48f, 2.5f, 0.05f, 0.18f, 0.6f, 0.01f, 0.6f, 0.0f},    /* SNARE: a body and a noise burst */
        {110.0f, 1.5f, 1.8f, 0.08f, 0.35f, 0.8f, 0.03f, 0.0f, 0.0f},     /* TOM */
        {420.0f, 2.37f, 6.0f, 0.25f, 0.3f, 0.0f, 0.01f, 0.15f, 0.3f},    /* METAL: hats and cymbals */
        {520.0f, 3.5f, 2.2f, 0.35f, 0.38f, 0.0f, 0.01f, 0.0f, 0.0f},       /* BELL */
        {640.0f, 2.3f, 1.6f, 0.02f, 0.06f, 0.2f, 0.004f, 0.0f, 0.0f},    /* WOOD: blocks, claves */
        {65.0f, 0.5f, 4.0f, 0.25f, 0.4f, 0.3f, 0.05f, 0.0f, 0.6f},       /* GROWL: a bass with teeth */
    };
    int ty = (int)(p[TP_FMTYPE] * (float)(NFM - 1) + 0.5f);
    ty = ty < 0 ? 0 : (ty >= NFM ? NFM - 1 : ty);
    const Ty &T = TY[ty];
    const float dt = 1.0f / sr;
    const float depth = 0.25f + 1.5f * p[TP_CTRL1];
    float amp = std::exp(-t / (T.ampDec * dk)) * (t < 0.001f ? t / 0.001f : 1.0f);
    float menv = std::exp(-t / (T.modDec * dk));
    float f = T.base * kk * (1.0f + T.sweep * std::exp(-t / T.sweepT));
    ph[0] += (double)(f * dt);
    ph[1] += (double)(f * T.ratio * dt);
    ph[0] -= std::floor(ph[0]);
    ph[1] -= std::floor(ph[1]);
    float mod = std::sin(TWO_PI * (float)ph[1] + T.fb * y[0]);
    y[0] = mod;
    if (ty == FM_METAL) {
        ph[2] += (double)(f * 3.73f * dt);
        ph[2] -= std::floor(ph[2]);
        mod += 0.8f * std::sin(TWO_PI * (float)ph[2]);
    }
    float o = std::sin(TWO_PI * (float)ph[0] + T.idx * depth * menv * mod);
    if (ty == FM_METAL)
        o = hp2(y + 2, hp2(y + 4, o, 2400.0f, sr), 3000.0f, sr) * 1.6f;
    if (T.noise > 0.0f)
        o += hp2(y + 6, noise(), 1200.0f, sr) * T.noise * std::exp(-t / (0.06f * dk));
    ampMax = amp;
    return o * amp * 0.85f * (1.0f + acc * 0.3f);
}

/* SAMPLE: the user's sample, played at TUNE's pitch; DECAY under its middle shortens it (a quick fade), over it the
 * whole sample plays */
float Voice::sampleHit(float kk, float dk, float &ampMax)
{
    const SampleData *s = sample;
    if (s == nullptr || s->d.size() < 2) {
        ampMax = 0.0f;
        return 0.0f;
    }
    const double len = (double)(s->d.size() - 1);
    if (spos >= len) {
        ampMax = 0.0f;
        return 0.0f;
    }
    size_t i = (size_t)spos;
    float fr = (float)(spos - (double)i);
    float x = s->d[i] + (s->d[i + 1] - s->d[i]) * fr;
    spos += (double)(s->rate / sr * kk);
    float amp = 1.0f;
    if (dk < 1.0f) {
        float end = (float)(len / (double)s->rate) * dk;
        if (t > end)
            amp = std::exp(-(t - end) / 0.012f);
    }
    if (spos + 64.0 > len)   /* (the last few samples fade: no click where it ends) */
        amp *= (float)((len - spos) / 64.0);
    ampMax = amp;
    return x * amp * (1.0f + acc * 0.3f);
}

/* ============================================================================ the engine */
bool Variation::empty() const
{
    for (int t = 0; t < NTR; ++t)
        for (int s = 0; s < NSTEP; ++s)
            if (this->s[t][s].on)
                return false;
    return true;
}

Engine::Engine()
{
    param.resize((size_t)numParams());
    for (int p = 0; p < numParams(); ++p)
        param[(size_t)p] = params()[(size_t)p].def;
    morphTarget = param;
    for (auto &sm : samples)
        sm.store(nullptr);
    for (int t = 0; t < NTR; ++t) {
        voice[t].track = t;
        voice[t].rng = 0x1234567u + 7919u * (uint32_t)t;
        level[t].store(0.0f);
    }
    evs.reserve(4096);   /* (never grows while it plays) */
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    glided = false;
    for (auto &v : voice)
        v.prepare(sr, unitSeed);
    for (auto &s : strip)
        s = Strip{};
    dlyL.assign((size_t)(sr * 2.2f) + 8, 0.0f);
    dlyR.assign(dlyL.size(), 0.0f);
    dlyW = 0;
    dlyLp[0] = dlyLp[1] = 0.0f;
    const float k = sr / 44100.0f;
    const int CT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    const int AT[4] = {556, 441, 341, 225};
    for (int i = 0; i < 8; ++i) {
        combL[i].b.assign((size_t)((float)CT[i] * k) + 1, 0.0f);
        combR[i].b.assign((size_t)((float)(CT[i] + 23) * k) + 1, 0.0f);
        combL[i].i = combR[i].i = 0;
        combL[i].lp = combR[i].lp = 0.0f;
    }
    for (int i = 0; i < 4; ++i) {
        apL[i].b.assign((size_t)((float)AT[i] * k) + 1, 0.0f);
        apR[i].b.assign((size_t)((float)(AT[i] + 23) * k) + 1, 0.0f);
        apL[i].i = apR[i].i = 0;
    }
    preDly.assign((size_t)(sr * 0.03f) + 2, 0.0f);
    preW = 0;
    modL.assign((size_t)(sr * 0.02f) + 4, 0.0f);
    modR.assign(modL.size(), 0.0f);
    modW = 0;
    std::memset(mfxS, 0, sizeof mfxS);
    std::memset(apState, 0, sizeof apState);
    std::memset(afx, 0, sizeof afx);
    dcL = dcR = dcLx = dcRx = 0.0f;
    busLp[0] = busLp[1] = 0.0f;
    busA = coef(17500.0f, sr);
    lastBarStarted = -999999;
    fillBar = crashBar = -1000;
}

float Engine::rand01()
{
    rnd ^= rnd << 13;
    rnd ^= rnd >> 17;
    rnd ^= rnd << 5;
    return (float)(rnd & 0xffffff) / 16777216.0f;
}

void Engine::hit(int track, float vel)
{
    if (track < 0 || track >= NTR)
        return;
    if (track == T_CH)
        voice[T_OH].choke();
    voice[track].trigger(clamp01(vel), 0.0f);
    flash.fetch_or(1u << track);
}

int Engine::varOfBar(long bar) const
{
    if (led)
        return ledVar;
    int list[NVAR], n = 0;
    for (int v = 0; v < NVAR; ++v)
        if (pat.chain & (1u << v))
            list[n++] = v;
    if (n <= 1)
        return n == 1 ? list[0] : curVar;
    long i = bar % n;
    if (i < 0)
        i += n;
    return list[i];
}

/* every hit whose moment falls into [ppq0, ppq1): steps a little before and after are looked at too (an OFFSIDE push
 * early or late, swing, the HAT TRICK's later hits) - each step is counted where it lands, so none plays twice */
static constexpr double EDGE = 1.0e-9;     /* (beats: rounding at a block's edge) */
void Engine::rebase(double beats)
{
    const double bars = beats / 4.0;
    const long b = std::lround(bars);
    if (beats > 0.0 && std::fabs(bars - (double)b) < 1.0e-6)
        lastBarStarted -= b, fillBar -= b, crashBar -= b;      /* (the same bars, under their new numbers) */
    else
        lastBarStarted = -999999, fillBar = crashBar = -1000;
}
int leadLength(const Variation &v)
{
    int all = 16;
    for (int t = 0; t < NTR; ++t)
        if (all > 0)
            all = swtd::leadRound(all, std::max(1, (int)v.last[t]));
    return all;
}

/* (the dice: one throw per step and channel, the same for all its HAT TRICK hits) */
bool Engine::dice(long kk, int t, int prob) const
{
    if (prob >= 4)
        return true;
    uint32_t hsh = (uint32_t)kk * 2654435761u ^ (uint32_t)(t + 1) * 40503u ^ rnd;
    hsh ^= hsh >> 15;
    hsh *= 2246822519u;
    hsh ^= hsh >> 13;
    return (float)(hsh & 0xffff) / 65536.0f <= 0.25f * (float)prob;
}

bool Engine::hostHit(int t, int var, double beats)
{
    if (t < 0 || t >= NTR || var < 0 || var >= NVAR)
        return false;
    const Variation &v = pat.v[var];
    const int last = std::max(1, (int)v.last[t]);
    const int at = grid.place(var, std::max(16, leadLength(v)), beats, [&](int k) { return v.s[t][k % last].on != 0; });
    if (at < 0)
        return false;
    ledVar = var;
    const long kk = swtd::LeadGrid::sixteenth(beats), bar = kk / NSTEP;
    const int inBar = (int)(kk % NSTEP);
    /* (a fill's last four steps and the crash after it are this machine's own) */
    if ((fillBar == bar && inBar >= 12) || (t == T_CC && inBar == 0 && wasPlaying && (crashBar == bar || (fillBar == bar - 1 && lastBarStarted == bar - 1))))
        return true;
    if (tpT[t][TP_MUTE] >= 0.5f)
        return true;
    const Step &st = v.s[t][at % last];
    const double swing = (double)gpT[G_SWING] * 0.125;
    const double nudge = (double)st.nudge / 12.0 * 0.25 + (double)nudgeMs(tpT[t][TP_OFFSIDE]) * bpmNow / 60000.0;
    const int sub = std::max(1, (int)st.sub);
    const double start = (double)kk * 0.25;
    for (int j = 0; j < sub; ++j)
        due.push(std::max(start, start + ((kk & 1) ? swing : 0.0) + nudge + (double)j * 0.25 / (double)sub), t,
                 {j == 0 ? 0.82f : 0.62f + 0.1f * (float)j / (float)sub, v.accent[(at % NSTEP)] != 0 ? gpT[G_ACCENT] : 0.0f, st.prob, kk});
    return true;
}

void Engine::collect(double ppq0, double ppq1, double spb, double bpm, int n)
{
    if (ppq1 <= ppq0)
        return;
    const double swing = (double)gpT[G_SWING] * 0.125;     /* the offbeat 16ths, late by up to a third of a 16th */
    const double msToBeats = bpm / 60000.0;
    const int fillEvery = FILL_BARS[stepOf(gidx(G_FILL), gpT[G_FILL])];
    const float accLvl = gpT[G_ACCENT];
    if (led)
        due.take(ppq1, [&](double at, int t, const Due &h) {
            if (evs.size() < evs.capacity() && dice(h.kk, t, h.prob))
                evs.push_back({std::max(0, std::min(n - 1, (int)std::floor((at - ppq0) / spb + 0.5))), t, h.vel, h.acc});
        });
    long k0 = (long)std::floor(ppq0 * 4.0) - 3, k1 = (long)std::floor(ppq1 * 4.0) + 2;
    if (k0 < 0)
        k0 = 0;
    for (long kk = k0; kk <= k1; ++kk) {
        const long bar = kk / NSTEP;
        const int inBar = (int)(kk % NSTEP);
        /* a bar begins: is it a fill, or the goal after one? */
        /* (a moment belongs to the block it lies in; a block starts exactly where the last one ended: none counted twice,
         * none lost at a block's edge) */
        auto inBlock = [&](double beat, int &pos) {
            if (beat + EDGE < ppq0 || beat + EDGE >= ppq1)
                return false;
            pos = std::max(0, std::min(n - 1, (int)std::floor((beat - ppq0) / spb + 0.5)));
            return true;
        };
        int barPos = 0;
        if (inBar == 0 && bar != lastBarStarted && inBlock((double)kk * 0.25, barPos)) {
            lastBarStarted = bar;
            bool wasFill = fillBar == bar - 1;
            if (fillOnce || (fillEvery > 0 && bar % fillEvery == fillEvery - 1)) {
                fillBar = bar;
                fillOnce = false;
            }
            if (wasFill) {
                crashBar = bar;
                score.fetch_add(1);
                goalAt.fetch_add(1);
            }
            barNow.store((int)bar);
            inFill.store(fillBar == bar);
        }
        const Variation &v = pat.v[varOfBar(bar)];
        const double stepBeat = (double)kk * 0.25 + ((kk & 1) ? swing : 0.0);
        const bool fill = fillBar == bar;
        const bool accent = v.accent[inBar] != 0 || (fill && inBar >= 12);
        for (int t = 0; t < NTR; ++t) {
            Step st = v.s[t][kk % v.last[t]];
            /* STOPPAGE TIME: the last four steps roll - snare and toms, the hats hold their breath */
            if (fill && inBar >= 12) {
                static const uint8_t FILL[4][NTR] = {
                    /* BD SD LT HT RS HC CH OH CC RC */
                    {1, 0, 0, 1, 0, 0, 0, 0, 0, 0},
                    {0, 1, 0, 2, 0, 0, 0, 0, 0, 0},
                    {1, 0, 2, 0, 0, 0, 0, 0, 0, 0},
                    {0, 3, 1, 0, 0, 1, 0, 0, 0, 0},
                };
                uint8_t f = FILL[inBar - 12][t];
                st = Step{};
                if (f) {
                    st.on = 1;
                    st.sub = f;
                }
            }
            if (crashBar == bar && inBar == 0 && t == T_CC)
                st.on = 1, st.prob = 4, st.sub = 1;
            if (led && !(fill && inBar >= 12) && !(crashBar == bar && inBar == 0 && t == T_CC))
                continue;                  /* (the host's notes) */
            if (!st.on || tpT[t][TP_MUTE] >= 0.5f)
                continue;
            const double nudge = (double)st.nudge / 12.0 * 0.25 + (double)nudgeMs(tpT[t][TP_OFFSIDE]) * msToBeats;
            const int sub = std::max(1, (int)st.sub);
            for (int j = 0; j < sub; ++j) {
                double at = stepBeat + nudge + (double)j * 0.25 / (double)sub;
                int pos = 0;
                if (!inBlock(at, pos))
                    continue;
                if (!dice(kk, t, st.prob))
                    break;
                float vel = (j == 0 ? 0.82f : 0.62f + 0.1f * (float)j / (float)sub);
                evs.push_back({pos, t, vel, accent ? accLvl : 0.0f});
            }
        }
    }
}

void Engine::mfx(float &l, float &r)
{
    const int type = stepOf(gidx(G_MFX_TYPE), gp[G_MFX_TYPE]);
    const float c1 = gp[G_MFX_C1], c2 = gp[G_MFX_C2], c3 = gp[G_MFX_C3];
    float *io[2] = {&l, &r};
    switch (type) {
    case MFX_ISOLATOR: {
        auto gain = [](float c) { return c < 0.5f ? c * c * 4.0f : 1.0f + (c - 0.5f) * 2.0f; };
        float gl = gain(c1), gm = gain(c2), gh = gain(c3);
        for (int ch = 0; ch < 2; ++ch) {
            float x = *io[ch];
            float lo = onepole(mfxS[ch * 4 + 1], onepole(mfxS[ch * 4], x, coef(240.0f, sr)), coef(240.0f, sr));
            float hiL = onepole(mfxS[ch * 4 + 3], onepole(mfxS[ch * 4 + 2], x, coef(2600.0f, sr)), coef(2600.0f, sr));
            float hi = x - hiL;
            float mid = x - lo - hi;
            *io[ch] = lo * gl + mid * gm + hi * gh;
        }
        break;
    }
    case MFX_CRUSHER: {
        float bits = 16.0f - c1 * 13.0f;
        float q = std::pow(2.0f, bits - 1.0f);
        float hold = 1.0f + c2 * c2 * 40.0f;
        crushCnt += 1.0f;
        if (crushCnt >= hold) {
            crushCnt -= hold;
            crushHold[0] = std::round(l * q) / q;
            crushHold[1] = std::round(r * q) / q;
        }
        l = l * (1.0f - c3) + crushHold[0] * c3;
        r = r * (1.0f - c3) + crushHold[1] * c3;
        break;
    }
    case MFX_SATURATOR: {
        float drv = 1.0f + c1 * c1 * 20.0f;
        for (int ch = 0; ch < 2; ++ch) {
            float x = *io[ch];
            float y = sat(x * drv) / sat(drv * 0.5f) * 0.6f;
            y = onepole(mfxS[ch], y, coef(900.0f * std::pow(20.0f, c2), sr));
            *io[ch] = x * (1.0f - c3) + y * c3;
        }
        break;
    }
    case MFX_FLANGER:
    case MFX_PHASER: {
        float rate = 0.05f * std::pow(100.0f, c1);
        lfo += rate / sr;
        if (lfo >= 1.0f)
            lfo -= 1.0f;
        if (type == MFX_FLANGER) {
            const int sz = (int)modL.size();
            for (int ch = 0; ch < 2; ++ch) {
                float ph = lfo + (ch ? 0.25f : 0.0f);
                float m = 0.5f + 0.5f * std::sin(TWO_PI * ph);
                float d = (0.0006f + 0.0055f * c2 * m) * sr;
                std::vector<float> &b = ch ? modR : modL;
                float rp = (float)modW - d;
                while (rp < 0.0f)
                    rp += (float)sz;
                int i0 = (int)rp;
                float fr = rp - (float)i0;
                float dl = b[(size_t)(i0 % sz)] * (1.0f - fr) + b[(size_t)((i0 + 1) % sz)] * fr;
                float x = *io[ch];
                b[(size_t)modW] = x + dl * c3 * 0.85f;
                *io[ch] = (x + dl) * 0.7f;
            }
            modW = (modW + 1) % sz;
        } else {
            for (int ch = 0; ch < 2; ++ch) {
                float ph = lfo + (ch ? 0.25f : 0.0f);
                float m = 0.5f + 0.5f * std::sin(TWO_PI * ph);
                float fc = 300.0f * std::pow(12.0f, m * (0.2f + 0.8f * c2));
                float a = (std::tan(PI * fc / sr) - 1.0f) / (std::tan(PI * fc / sr) + 1.0f);
                float x = *io[ch] + apState[ch][5] * c3 * 0.8f;
                for (int s = 0; s < 5; ++s) {
                    float y = a * x + apState[ch][s];
                    apState[ch][s] = x - a * y;
                    x = y;
                }
                apState[ch][5] = x;
                *io[ch] = (*io[ch] + x) * 0.6f;
            }
        }
        break;
    }
    case MFX_VINYL: {
        /* (the record's noise only while it turns: nothing sounds by itself) */
        const float c1p = playingNow ? c1 : 0.0f;
        if (c1p > 0.0f && rand01() < 0.00006f + 0.0012f * c1p * c1p)
            vinylPop = (rand01() - 0.5f) * 0.6f * c1p;
        vinylPop *= 0.93f;
        if (rand01() < 0.0002f)
            vinylWowTo = (rand01() - 0.5f);
        vinylWow += (vinylWowTo - vinylWow) * 0.00005f;
        float hiss = (rand01() - 0.5f) * 0.006f * c1p;
        float wobble = 1.0f + vinylWow * c2 * 0.08f * std::sin(TWO_PI * lfo);
        lfo += 0.55f / sr;
        if (lfo >= 1.0f)
            lfo -= 1.0f;
        for (int ch = 0; ch < 2; ++ch) {
            float x = *io[ch] * wobble;
            float lp = onepole(vinylLp[ch], x, coef(2000.0f * std::pow(8.0f, c3), sr));
            float hp = lp - onepole(mfxS[ch], lp, coef(60.0f, sr));
            *io[ch] = hp + vinylPop + hiss;
        }
        break;
    }
    default:
        break;
    }
}

void Engine::render(float *L, float *R, int n, float *const *out, int base)
{
    const float revLevel = gp[G_REV_LEVEL];
    const float revFb = 0.72f + 0.26f * gp[G_REV_TIME];
    const float revDamp = 0.3f + 0.25f * (1.0f - gp[G_REV_TIME]);
    const float dlyLevel = gp[G_DLY_LEVEL], dlyFb = gp[G_DLY_FDBK] * 0.88f;
    const bool mfxOn = gp[G_MFX_ON] >= 0.5f, afxOn = gp[G_AFX_ON] >= 0.5f;
    const float vol = gp[G_VOLUME] * gp[G_VOLUME] * 1.6f;
    float filt = gp[G_AFX_FILTER] + ccFilter * 0.5f;
    filt = clamp01(filt);
    /* the drive: none at 0 (the effect on, the filter in the middle: the sound untouched), then a diode-ish clip
     * that keeps small signals at their level and grows a little louder as it is turned up */
    const float drv = 1.0f + gp[G_AFX_DRIVE] * gp[G_AFX_DRIVE] * 10.0f, drvWet = std::min(1.0f, gp[G_AFX_DRIVE] * 10.0f),
                drvMake = 1.0f + gp[G_AFX_DRIVE] * 0.8f;
    const int dsz = (int)dlyL.size();
    float dlySamples = std::min((float)dsz - 4.0f, dlyTimeS * sr);
    float lvlPeak[NTR] = {};
    float mPeak = masterLevel.load();
    /* the channels' fixed settings this block */
    float gain[NTR], panL[NTR], panR[NTR], cut[NTR], res[NTR], comp[NTR], rev[NTR], dly[NTR];
    bool filterOn[NTR];
    for (int t = 0; t < NTR; ++t) {
        float lv = tp[t][TP_LEVEL];
        gain[t] = lv * lv * 1.5f;
        float pn = tp[t][TP_PAN];
        panL[t] = std::cos(pn * PI * 0.5f) * 1.4142f;
        panR[t] = std::sin(pn * PI * 0.5f) * 1.4142f;
        cut[t] = cutoffHz(tp[t][TP_CUTOFF]);
        res[t] = tp[t][TP_RESO] * 0.92f;
        filterOn[t] = tp[t][TP_CUTOFF] < 0.995f || tp[t][TP_RESO] > 0.2f;
        comp[t] = tp[t][TP_COMP];
        rev[t] = tp[t][TP_REV] * tp[t][TP_REV];
        dly[t] = tp[t][TP_DLY] * tp[t][TP_DLY];
    }
    const float fa = 1.0f - std::exp(-1.0f / (0.01f * sr));
    size_t e = 0;
    while (e < evs.size() && evs[e].pos < base)
        ++e;
    for (int i = 0; i < n; ++i) {
        while (e < evs.size() && evs[e].pos <= i + base) {
            const Ev &ev = evs[e++];
            if (ev.track == T_CH)
                voice[T_OH].choke();
            voice[ev.track].trigger(ev.vel * (1.0f + ev.acc * 0.55f), ev.acc);
            fired[ev.track].fetch_add(1);
            flash.fetch_or(1u << ev.track);
        }
        float ml = 0.0f, mr = 0.0f, revIn = 0.0f, dlyInL = 0.0f, dlyInR = 0.0f;
        for (int t = 0; t < NTR; ++t) {
            Voice &v = voice[t];
            Strip &s = strip[t];
            v.sample = samples[t].load(std::memory_order_acquire);
            float x = v.active ? v.process(tp[t]) : 0.0f;
            if (x == 0.0f && s.compEnv < 1e-5f && std::fabs(s.s1) < 1e-6f && std::fabs(s.s2) < 1e-6f) {
                if (out != nullptr && out[2 * t] != nullptr) {
                    out[2 * t][i] = 0.0f;
                    out[2 * t + 1][i] = 0.0f;
                }
                continue;
            }
            {
                const float ft = filterOn[t] ? 1.0f : 0.0f;
                if (s.fmix < 0.0f)
                    s.fmix = ft;
                s.fmix += fa * (ft - s.fmix);
                if (s.fmix > 1e-4f) {
                    float y = svf(s.s1, s.s2, x, cut[t], res[t], sr).lp;
                    x += (y - x) * s.fmix;
                } else
                    s.s1 = s.s2 = 0.0f;
            }
            if (comp[t] > 0.001f) {
                /* a punchy compressor: fast attack, a release of 80 ms, more squash and more makeup the further up */
                float a = std::fabs(x);
                s.compEnv += (a > s.compEnv ? 0.25f : 0.00025f * 48000.0f / sr) * (a - s.compEnv);
                float thr = 0.5f - 0.42f * comp[t];
                float gr = s.compEnv > thr ? std::pow(thr / s.compEnv, 0.75f * comp[t]) : 1.0f;
                x *= gr * (1.0f + comp[t] * 1.6f);
            }
            x *= gain[t];
            float l = x * panL[t], r = x * panR[t];
            lvlPeak[t] = std::max(lvlPeak[t], std::fabs(x));
            revIn += x * rev[t];
            dlyInL += l * dly[t];
            dlyInR += r * dly[t];
            if (out != nullptr && out[2 * t] != nullptr) {
                out[2 * t][i] = l;
                out[2 * t + 1][i] = r;
                if (outsAlsoMix) {
                    ml += l;
                    mr += r;
                }
            } else {
                ml += l;
                mr += r;
            }
        }
        /* the delay: ping-pong, darker with every repeat */
        {
            int rp = dlyW - (int)dlySamples;
            if (rp < 0)
                rp += dsz;
            float dl = dlyL[(size_t)rp], dr = dlyR[(size_t)rp];
            dlyLp[0] += 0.35f * (dl - dlyLp[0]);
            dlyLp[1] += 0.35f * (dr - dlyLp[1]);
            dlyL[(size_t)dlyW] = dlyInL + dlyLp[1] * dlyFb;
            dlyR[(size_t)dlyW] = dlyInR + dlyLp[0] * dlyFb;
            dlyW = (dlyW + 1) % dsz;
            ml += dl * dlyLevel;
            mr += dr * dlyLevel;
        }
        /* the reverb: eight combs and four allpasses each side (after Schroeder / Freeverb), a short pre-delay */
        {
            const int psz = (int)preDly.size();
            float in = preDly[(size_t)preW] * 0.12f;
            preDly[(size_t)preW] = revIn;
            preW = (preW + 1) % psz;
            float wl = 0.0f, wr = 0.0f;
            for (int c = 0; c < 8; ++c) {
                for (int side = 0; side < 2; ++side) {
                    Comb &cb = side ? combR[c] : combL[c];
                    float o = cb.b[(size_t)cb.i];
                    cb.lp = o * (1.0f - revDamp) + cb.lp * revDamp;
                    cb.b[(size_t)cb.i] = in + cb.lp * revFb;
                    if (++cb.i >= (int)cb.b.size())
                        cb.i = 0;
                    (side ? wr : wl) += o;
                }
            }
            for (int a = 0; a < 4; ++a) {
                for (int side = 0; side < 2; ++side) {
                    AP &ap = side ? apR[a] : apL[a];
                    float &xx = side ? wr : wl;
                    float bo = ap.b[(size_t)ap.i];
                    ap.b[(size_t)ap.i] = xx + bo * 0.5f;
                    xx = bo - xx;
                    if (++ap.i >= (int)ap.b.size())
                        ap.i = 0;
                }
            }
            ml += wl * revLevel;
            mr += wr * revLevel;
        }
        mfxW += fa * ((mfxOn ? 1.0f : 0.0f) - mfxW);
        afxW += fa * ((afxOn ? 1.0f : 0.0f) - afxW);
        if (mfxW > 1e-4f) {
            float wl = ml, wr = mr;
            mfx(wl, wr);
            ml += (wl - ml) * mfxW;
            mr += (wr - mr) * mfxW;
        }
        if (afxW > 1e-4f) {
            const float dryL = ml, dryR = mr;
            /* the analog effect: a state-variable filter - turned left a low-pass closing, right a high-pass opening;
             * in the middle it is out of the way - and a drive into a diode-ish clip */
            float lr[2] = {ml, mr};
            for (int ch = 0; ch < 2; ++ch) {
                float x = lr[ch];
                if (filt < 0.49f) {
                    float hz = 18000.0f * std::pow(0.004f, (0.49f - filt) / 0.49f);
                    x = svf(afx[ch][0], afx[ch][1], x, hz, 0.35f, sr).lp;
                } else if (filt > 0.51f) {
                    float hz = 20.0f * std::pow(300.0f, (filt - 0.51f) / 0.49f);
                    x = svf(afx[ch][0], afx[ch][1], x, hz, 0.35f, sr).hp;
                }
                if (drvWet > 0.0f)
                    x += (sat(x * drv) / drv * drvMake - x) * drvWet;
                lr[ch] = x;
            }
            ml = dryL + (lr[0] - dryL) * afxW;
            mr = dryR + (lr[1] - dryR) * afxW;
        }
        /* the analog summing bus: a touch of the second harmonic, the loudest peaks rounded a little, the top end
         * rolling off gently from 17 kHz (the DC the bend makes goes out just below) */
        {
            auto bus = [](float x) {
                float y = x + 0.025f * x * x;
                return y / (1.0f + 0.08f * std::fabs(y));
            };
            ml = onepole(busLp[0], bus(ml), busA);
            mr = onepole(busLp[1], bus(mr), busA);
        }
        /* DC out, the master, a soft limit */
        float yl = ml - dcLx + 0.9995f * dcL, yr = mr - dcRx + 0.9995f * dcR;
        dcLx = ml;
        dcRx = mr;
        dcL = yl;
        dcR = yr;
        auto lim = [](float x) {
            float a = std::fabs(x);
            return a < 0.7f ? x : std::copysign(0.7f + 0.29f * std::tanh((a - 0.7f) / 0.29f), x);
        };
        float ol = lim(yl * vol * 0.55f), orr = lim(yr * vol * 0.55f);
        L[i] = ol;
        if (R)
            R[i] = orr;
        mPeak = std::max(mPeak * 0.99995f, std::fabs(ol));
    }
    for (int t = 0; t < NTR; ++t)
        level[t].store(std::max(lvlPeak[t], level[t].load() * 0.85f));
    masterLevel.store(mPeak);
}

void Engine::process(float *L, float *R, int n, const Transport &tt, float *const *out)
{
    /* the parameters this block: the knobs, blended into the morph target */
    const float morph = morphSet ? param[(size_t)gidx(G_MORPH)] : 0.0f;
    for (int p = 0; p < numParams(); ++p) {
        const ParamDef &d = params()[(size_t)p];
        float v = param[(size_t)p];
        if (morph > 0.0f && isSound(p) && d.steps == 0)
            v += (morphTarget[(size_t)p] - v) * morph;
        if (d.track >= 0)
            tpT[d.track][d.tp] = v;
        else
            gpT[d.tp] = v;
    }
    {
        int di = stepOf(gidx(G_DLY_TIME), gpT[G_DLY_TIME]);
        dlyTimeS = (float)(DIV_BEATS[di] * 60.0 / std::max(20.0, tt.bpm));
    }
    evs.clear();
    bpmNow = tt.bpm;
    if (!tt.playing || !led)
        due.clear();
    if (tt.playing) {
        const double end = std::isnan(tt.end) ? tt.ppq + tt.bpm / 60.0 / sr * n : tt.end;
        const double spb = std::max(1.0e-12, (end - tt.ppq) / std::max(1, n));
        if (!wasPlaying) {
            lastBarStarted = -999999;
            fillBar = crashBar = -1000;
            score.store(0);
            rnd = rnd * 1664525u + 1013904223u;
        }
        collect(tt.ppq, end, spb, tt.bpm, n);
        /* by position, equal ones in their order; in place (std::stable_sort asks for memory on the audio thread) */
        for (size_t i = 1; i < evs.size(); ++i) {
            const Ev x = evs[i];
            size_t j = i;
            for (; j > 0 && evs[j - 1].pos > x.pos; --j) evs[j] = evs[j - 1];
            evs[j] = x;
        }
        long k = (long)std::floor(end * 4.0);
        stepNow.store(k < 0 ? 0 : (int)(k % NSTEP));
        varNow.store(varOfBar(k < 0 ? 0 : k / NSTEP));
    } else {
        stepNow.store(-1);
        varNow.store(curVar);
        inFill.store(false);
    }
    wasPlaying = tt.playing;
    playingNow = tt.playing;
    /* in slices of 32: the knobs glide a little each slice */
    float *oo[2 * NTR];
    for (int o = 0; o < n; o += 32) {
        const int m = std::min(32, n - o);
        glide(m);
        if (out != nullptr)
            for (int c = 0; c < 2 * NTR; ++c)
                oo[c] = out[c] != nullptr ? out[c] + o : nullptr;
        render(L + o, R + o, m, out != nullptr ? oo : nullptr, o);
    }
}

void Engine::glide(int n)
{
    const float a = glided ? 1.0f - std::exp(-(float)n / (0.02f * sr)) : 1.0f;
    glided = true;
    for (int p = 0; p < numParams(); ++p) {
        const ParamDef &d = params()[(size_t)p];
        float &v = d.track >= 0 ? tp[d.track][d.tp] : gp[d.tp];
        const float t = d.track >= 0 ? tpT[d.track][d.tp] : gpT[d.tp];
        v = d.steps == 0 ? v + (t - v) * a : t;
    }
}

/* ============================================================================ the pattern as text */
std::string patternToString(const Pattern &p)
{
    static const char *H = "0123456789abcdef";
    std::string s;
    s += H[(p.chain >> 4) & 15];
    s += H[p.chain & 15];
    for (int v = 0; v < NVAR; ++v) {
        const Variation &va = p.v[v];
        s += '|';
        for (int t = 0; t < NTR; ++t)
            s += H[(va.last[t] - 1) & 15];
        int acc = 0;
        for (int i = 0; i < NSTEP; ++i)
            acc |= (va.accent[i] ? 1 : 0) << i;
        for (int sh = 12; sh >= 0; sh -= 4)
            s += H[(acc >> sh) & 15];
        if (va.empty())
            continue;
        for (int t = 0; t < NTR; ++t)
            for (int i = 0; i < NSTEP; ++i) {
                const Step &st = va.s[t][i];
                int b = (st.on ? 1 : 0) | ((std::max(1, (int)st.prob) - 1) & 3) << 1 | ((std::max(1, (int)st.sub) - 1) & 3) << 3 |
                        ((st.nudge + 3) & 7) << 5;
                s += H[(b >> 4) & 15];
                s += H[b & 15];
            }
    }
    return s;
}

Pattern patternFromString(const std::string &s)
{
    Pattern p;
    auto hx = [](char c) {
        return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0));
    };
    if (s.size() < 2)
        return p;
    p.chain = (uint8_t)(hx(s[0]) << 4 | hx(s[1]));
    if (p.chain == 0)
        p.chain = 1;
    size_t i = 2;
    for (int v = 0; v < NVAR && i < s.size() && s[i] == '|'; ++v) {
        ++i;
        Variation &va = p.v[v];
        for (int t = 0; t < NTR && i < s.size(); ++t)
            va.last[t] = (uint8_t)(hx(s[i++]) + 1);
        int acc = 0;
        for (int k = 0; k < 4 && i < s.size(); ++k)
            acc = acc << 4 | hx(s[i++]);
        for (int k = 0; k < NSTEP; ++k)
            va.accent[k] = (uint8_t)((acc >> k) & 1);
        if (i >= s.size() || s[i] == '|')
            continue;
        for (int t = 0; t < NTR; ++t)
            for (int k = 0; k < NSTEP && i + 1 < s.size(); ++k) {
                int b = hx(s[i]) << 4 | hx(s[i + 1]);
                i += 2;
                Step &st = va.s[t][k];
                st.on = b & 1;
                st.prob = (uint8_t)(((b >> 1) & 3) + 1);
                st.sub = (uint8_t)(((b >> 3) & 3) + 1);
                st.nudge = (int8_t)(((b >> 5) & 7) - 3);
            }
    }
    return p;
}
} // namespace tr
