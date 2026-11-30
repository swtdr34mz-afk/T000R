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
float Voice::noise()
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float)(int32_t)rng * (1.0f / 2147483648.0f);
}

void Voice::trigger(float velocity, float accent)
{
    /* (what still sounds of the last hit fades out under the new one: no click) */
    y[15] = active ? y[14] * fade : 0.0f;
    t = 0.0f;
    vel = velocity;
    acc = accent;
    active = true;
    fade = 1.0f;
    for (auto &p : ph)
        p = 0.0;
    /* (the metal keeps running: real oscillators do not restart) */
    for (int i = 0; i < 14; ++i)
        y[i] = 0.0f;
    for (auto &e : env)
        e = 0.0f;
}

float Voice::process(const float *p)
{
    if (!active)
        return 0.0f;
    const float dt = 1.0f / sr;
    const float k = std::pow(2.0f, tuneSemis(p[TP_TUNE]) / 12.0f);
    const float ds = decayScale(p[TP_DECAY]) * (1.0f + acc * 0.25f);
    const float c1 = p[TP_CTRL1], c2 = p[TP_CTRL2], c3 = p[TP_CTRL3];
    const float mix = p[TP_MIX];
    const float a808 = std::cos(mix * PI * 0.5f), a909 = std::sin(mix * PI * 0.5f);
    const bool m909 = p[TP_MODEL] >= 0.5f;
    float out = 0.0f, ampMax = 0.0f;

    switch (track) {
    case T_BD: {
        /* 808: a bridged-T resonator rung by a pulse - a sine that drops a little in pitch, the click through TONE's
         * low-pass. 909: a triangle core bent towards a sine, swept down hard, with its noise-and-pulse attack. */
        float o = 0.0f;
        if (a808 > 0.01f) {
            float f = 49.0f * k * (1.0f + 0.55f * std::exp(-t * 55.0f));
            ph[0] += f * dt;
            float amp = std::exp(-t / (0.42f * ds));
            float click = std::exp(-t / 0.0012f) * (0.25f + 0.9f * c1);
            float cl = onepole(y[0], click, coef(400.0f + 9000.0f * c2 * c2, sr));
            float body = std::sin(TWO_PI * (float)ph[0]) * amp;
            o += a808 * (body * 1.05f + cl * 0.8f);
            ampMax = std::max(ampMax, amp);
        }
        if (a909 > 0.01f) {
            float sweep = 1.2f + 3.2f * c2;
            float f = 53.0f * k * (1.0f + sweep * std::exp(-t / 0.016f));
            ph[1] += f * dt;
            float amp = std::exp(-t / (0.3f * ds)) * (t < 0.0006f ? t / 0.0006f : 1.0f);
            float core = shapeSine(tri(ph[1] + 0.25)) * amp;
            float nz = noise();
            float hpN = nz - onepole(y[1], nz, coef(1800.0f, sr));
            float atk = (hpN * std::exp(-t / 0.005f) * 0.45f + std::exp(-t / 0.0007f) * 0.9f) * c1;
            o += a909 * (core * 1.1f + atk);
            ampMax = std::max(ampMax, amp);
        }
        float drv = 1.0f + c3 * c3 * 9.0f;
        out = sat(o * drv * (1.0f + acc * 0.3f)) / sat(drv * 0.85f);
        break;
    }
    case T_SD: {
        /* 808: two resonators (238 / 476 Hz), TONE between them, the snares (high-passed noise) by SNAPPY. 909: two
         * swept triangle cores, the noise low- and high-passed (TONE: its brightness). SNAP DEC: the snares' length. */
        float nz = noise();
        float snd = 0.0f;
        float nDec = (0.05f + 0.32f * c3 * c3) * ds;
        if (a808 > 0.01f) {
            ph[0] += 238.0f * k * dt;
            ph[1] += 476.0f * k * dt;
            float e1 = std::exp(-t / (0.055f * ds)), e2 = std::exp(-t / (0.032f * ds));
            float body = (1.0f - c2 * 0.7f) * std::sin(TWO_PI * (float)ph[0]) * e1 + (0.35f + c2 * 0.8f) * std::sin(TWO_PI * (float)ph[1]) * e2;
            float hp = nz - onepole(y[0], nz, coef(1900.0f, sr));
            float sn = onepole(y[1], hp, coef(9000.0f, sr)) * std::exp(-t / nDec) * (0.15f + 1.3f * c1);
            snd += a808 * (body * 0.95f + sn);
            ampMax = std::max(ampMax, std::max(e1, std::exp(-t / nDec)));
        }
        if (a909 > 0.01f) {
            float bend = 1.0f + 0.45f * std::exp(-t / 0.012f);
            ph[2] += 185.0f * k * bend * dt;
            ph[3] += 330.0f * k * bend * dt;
            float e1 = std::exp(-t / (0.07f * ds)), e2 = std::exp(-t / (0.045f * ds));
            float body = shapeSine(tri(ph[2] + 0.25)) * e1 * 0.85f + shapeSine(tri(ph[3] + 0.25)) * e2 * 0.55f;
            float lp = onepole(y[2], nz, coef(2500.0f + 11000.0f * c2, sr));
            float hp = lp - onepole(y[3], lp, coef(450.0f, sr));
            float sn = hp * std::exp(-t / nDec) * (0.2f + 1.4f * c1);
            snd += a909 * (body + sn);
            ampMax = std::max(ampMax, std::max(e1, std::exp(-t / nDec)));
        }
        out = soft(snd * (1.0f + acc * 0.35f));
        break;
    }
    case T_LT:
    case T_HT: {
        /* 808: a sine that bends down a little, a breath of pink noise. 909: a swept triangle core, more noise. */
        const float base = (track == T_LT ? 92.0f : 168.0f) * k;
        float nz = noise();
        float o = 0.0f;
        if (a808 > 0.01f) {
            float f = base * (1.0f + (0.08f + 0.35f * c1) * std::exp(-t / 0.06f));
            ph[0] += f * dt;
            float amp = std::exp(-t / ((track == T_LT ? 0.3f : 0.22f) * ds));
            float pn = onepole(y[0], nz, coef(1200.0f, sr)) * std::exp(-t / 0.02f) * c2 * 0.9f;
            o += a808 * (std::sin(TWO_PI * (float)ph[0]) * amp + pn);
            ampMax = std::max(ampMax, amp);
        }
        if (a909 > 0.01f) {
            float f = base * 1.06f * (1.0f + (0.25f + 1.1f * c1) * std::exp(-t / 0.035f));
            ph[1] += f * dt;
            float amp = std::exp(-t / ((track == T_LT ? 0.34f : 0.26f) * ds));
            float n2 = onepole(y[1], nz, coef(5000.0f, sr)) * std::exp(-t / 0.06f) * c2 * 0.7f;
            o += a909 * (shapeSine(tri(ph[1] + 0.25)) * amp + n2);
            ampMax = std::max(ampMax, amp);
        }
        float drv = 1.0f + c3 * c3 * 7.0f;
        out = sat(o * drv * (1.0f + acc * 0.3f)) / sat(drv * 0.85f);
        break;
    }
    case T_RS: {
        /* 808: two tiny resonators (495 / 1690 Hz) clipped; 909: three sine bursts and a click, high-passed */
        float e = std::exp(-t / ((m909 ? 0.022f : 0.012f) * ds));
        float o;
        if (!m909) {
            ph[0] += 495.0f * k * dt;
            ph[1] += 1690.0f * k * dt;
            o = sat((std::sin(TWO_PI * (float)ph[0]) * (1.0f - c1 * 0.6f) + std::sin(TWO_PI * (float)ph[1]) * (0.5f + c1)) * e * 2.2f);
        } else {
            ph[0] += 220.0f * k * dt;
            ph[1] += 500.0f * k * dt;
            ph[2] += 1000.0f * k * dt;
            float nz = noise() * std::exp(-t / 0.0015f);
            o = (std::sin(TWO_PI * (float)ph[0]) * 0.5f + std::sin(TWO_PI * (float)ph[1]) * 0.8f +
                 std::sin(TWO_PI * (float)ph[2]) * (0.3f + c1)) * e + nz * 0.6f;
        }
        float hp = o - onepole(y[0], o, coef(m909 ? 380.0f + 900.0f * c1 : 180.0f, sr));
        out = hp * 0.9f * (1.0f + acc * 0.3f);
        ampMax = e;
        break;
    }
    case T_HC: {
        /* noise through a band-pass, struck three times in quick succession, then the room's tail (SPREAD: the
         * claps' spacing and the tail) */
        float gap = (m909 ? 0.0105f : 0.0085f) + 0.012f * c1;
        float tb = std::fmod(t, gap);
        float burst = t < 3.0f * gap ? std::exp(-tb / 0.0032f) : 0.0f;
        float tailT = t - 3.0f * gap;
        float tail = tailT > 0.0f ? std::exp(-tailT / ((m909 ? 0.14f : 0.11f) * ds)) * (0.55f + 0.3f * c1) : 0.0f;
        float nz = noise();
        auto b = svf(y[0], y[1], nz, (m909 ? 1250.0f : 1050.0f) * k, 0.55f, sr);
        float o = b.bp * (burst + tail) * 2.6f;
        if (m909) {
            auto b2 = svf(y[2], y[3], nz, 2400.0f * k, 0.3f, sr);
            o += b2.bp * tail * 0.6f;
        }
        out = o * (1.0f + acc * 0.3f);
        ampMax = std::max(burst, tail);
        break;
    }
    case T_CH:
    case T_OH:
    case T_CC:
    case T_RC: {
        /* the metal: six square waves at odd ratios. 808: through two band-passes (the hats the upper one only).
         * 909: the metal and noise, high-passed and coarsely quantised (its sound came from 6-bit memories) */
        float m = 0.0f;
        const float fk = track == T_RC && m909 ? 1.62f * k : k;
        for (int i = 0; i < 6; ++i) {
            ph[i] += METAL[i] * fk * dt;
            m += sq(ph[i]);
        }
        m *= (1.0f / 6.0f);
        float nz = noise();
        float o = 0.0f, amp = 0.0f;
        const float tone = c1;
        /* (two-pole high-passes: the metal's low squares stay out of the hats and cymbals) */
        auto hp2 = [&](int slot, float x, float hz) { return svf(y[slot], y[slot + 1], x, hz, 0.12f, sr).hp; };
        if (track == T_CH || track == T_OH) {
            float dec = (track == T_CH ? 0.042f : 0.38f) * ds;
            amp = std::exp(-t / dec) * (t < 0.0004f ? t / 0.0004f : 1.0f);
            if (!m909) {
                auto b = svf(y[0], y[1], m, 7100.0f, 0.55f, sr);
                float hp = hp2(2, b.bp, 5200.0f + 3000.0f * tone);
                o = hp * amp * 3.4f;
            } else {
                float src = m * 0.7f + nz * 0.45f;
                float hp = hp2(2, hp2(4, src, 6800.0f + 3000.0f * tone), 5000.0f);
                float q = std::round(hp * amp * 24.0f) / 24.0f;
                o = (q * 0.6f + hp * amp * 0.4f) * 2.6f;
            }
        } else if (track == T_CC) {
            amp = std::exp(-t / (1.1f * ds));
            if (!m909) {
                auto lo = svf(y[0], y[1], m, 3440.0f, 0.45f, sr);
                auto hi = svf(y[2], y[3], m, 7100.0f, 0.5f, sr);
                float eLo = std::exp(-t / (0.42f * ds));
                float l2 = hp2(4, lo.bp, 1600.0f);
                float h2 = hp2(6, hi.bp, 5000.0f);
                o = (l2 * eLo * (1.0f - tone * 0.6f) + h2 * amp * (0.8f + tone)) * 2.6f;
            } else {
                float src = m * 0.55f + nz * 0.6f;
                float hp = hp2(0, hp2(2, src, 4200.0f + 3000.0f * tone), 2500.0f);
                float burst = std::exp(-t / 0.03f);
                float q = std::round(hp * 20.0f) / 20.0f;
                o = (q * 0.5f + hp * 0.5f) * (amp + burst * 0.5f) * 2.1f;
            }
        } else {
            amp = std::exp(-t / (1.3f * ds));
            if (!m909) {
                /* (a ping: the metal's lower band and a bell) */
                ph[6] += 820.0f * k * dt;
                auto lo = svf(y[0], y[1], m, 3440.0f * k, 0.6f, sr);
                float l2 = hp2(2, lo.bp, 1400.0f);
                o = (l2 * 1.8f + std::sin(TWO_PI * (float)ph[6]) * 0.3f * (0.4f + tone)) * std::exp(-t / (0.5f * ds)) * 1.8f;
                amp = std::exp(-t / (0.5f * ds));
            } else {
                ph[6] += 3150.0f * k * dt;
                ph[7] += 4720.0f * k * dt;
                float hp = hp2(0, hp2(2, m, 3500.0f + 3000.0f * tone), 2200.0f);
                float bell = (std::sin(TWO_PI * (float)ph[6]) + std::sin(TWO_PI * (float)ph[7]) * 0.7f) * 0.18f * (0.3f + tone);
                float q = std::round(hp * 20.0f) / 20.0f;
                o = ((q * 0.5f + hp * 0.5f) * 1.7f + bell) * amp * 1.4f;
            }
        }
        out = o * (1.0f + acc * 0.3f);
        ampMax = amp;
        break;
    }
    default:
        break;
    }
    if (y[15] != 0.0f) {
        out += y[15];
        y[15] *= 0.985f;
        if (std::fabs(y[15]) < 1e-5f)
            y[15] = 0.0f;
    }
    if (fade < 1.0f) {
        fade *= 0.9965f;
        out *= fade;
        if (fade < 1e-4f)
            active = false;
    }
    out *= vel;
    y[14] = out;
    t += dt;
    if (t > 0.05f && ampMax < 2e-4f && std::fabs(y[15]) < 1e-5f)
        active = false;
    return out;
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
    for (int t = 0; t < NTR; ++t) {
        voice[t].track = t;
        voice[t].rng = 0x1234567u + 7919u * (uint32_t)t;
        level[t].store(0.0f);
    }
    evs.reserve(256);
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    for (auto &v : voice) {
        v.sr = sr;
        v.active = false;
    }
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
void Engine::collect(double ppq0, double ppq1, double spb, double bpm, int n)
{
    if (ppq1 <= ppq0)
        return;
    const double swing = (double)gp[G_SWING] * 0.125;     /* the offbeat 16ths, late by up to a third of a 16th */
    const double msToBeats = bpm / 60000.0;
    const int fillEvery = FILL_BARS[stepOf(gidx(G_FILL), gp[G_FILL])];
    const float accLvl = gp[G_ACCENT];
    long k0 = (long)std::floor(ppq0 * 4.0) - 3, k1 = (long)std::floor(ppq1 * 4.0) + 2;
    if (k0 < 0)
        k0 = 0;
    for (long kk = k0; kk <= k1; ++kk) {
        const long bar = kk / NSTEP;
        const int inBar = (int)(kk % NSTEP);
        /* a bar begins: is it a fill, or the goal after one? */
        /* (a moment belongs to the block whose sample it rounds to: none counted twice at a block's edge) */
        auto inBlock = [&](double beat, int &pos) {
            double d = std::floor((beat - ppq0) / spb + 0.5);
            if (d < 0.0 || d >= (double)n)
                return false;
            pos = (int)d;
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
            if (!st.on || tp[t][TP_MUTE] >= 0.5f)
                continue;
            const double nudge = (double)st.nudge / 12.0 * 0.25 + (double)nudgeMs(tp[t][TP_OFFSIDE]) * msToBeats;
            const int sub = std::max(1, (int)st.sub);
            for (int j = 0; j < sub; ++j) {
                double at = stepBeat + nudge + (double)j * 0.25 / (double)sub;
                int pos = 0;
                if (!inBlock(at, pos))
                    continue;
                if (st.prob < 4) {
                    /* (the dice: one throw per step and channel, the same for all its HAT TRICK hits) */
                    uint32_t hsh = (uint32_t)kk * 2654435761u ^ (uint32_t)(t + 1) * 40503u ^ rnd;
                    hsh ^= hsh >> 15;
                    hsh *= 2246822519u;
                    hsh ^= hsh >> 13;
                    if ((float)(hsh & 0xffff) / 65536.0f > 0.25f * (float)st.prob)
                        break;
                }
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

void Engine::render(float *L, float *R, int n, float *const *out)
{
    const float revLevel = gp[G_REV_LEVEL];
    const float revFb = 0.72f + 0.26f * gp[G_REV_TIME];
    const float revDamp = 0.3f + 0.25f * (1.0f - gp[G_REV_TIME]);
    const float dlyLevel = gp[G_DLY_LEVEL], dlyFb = gp[G_DLY_FDBK] * 0.88f;
    const bool mfxOn = gp[G_MFX_ON] >= 0.5f, afxOn = gp[G_AFX_ON] >= 0.5f;
    const float vol = gp[G_VOLUME] * gp[G_VOLUME] * 1.6f;
    float filt = gp[G_AFX_FILTER] + ccFilter * 0.5f;
    filt = clamp01(filt);
    const float drv = 1.0f + gp[G_AFX_DRIVE] * gp[G_AFX_DRIVE] * 10.0f;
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
    size_t e = 0;
    for (int i = 0; i < n; ++i) {
        while (e < evs.size() && evs[e].pos <= i) {
            const Ev &ev = evs[e++];
            if (ev.track == T_CH)
                voice[T_OH].choke();
            voice[ev.track].trigger(ev.vel * (1.0f + ev.acc * 0.55f), ev.acc);
            flash.fetch_or(1u << ev.track);
        }
        float ml = 0.0f, mr = 0.0f, revIn = 0.0f, dlyInL = 0.0f, dlyInR = 0.0f;
        for (int t = 0; t < NTR; ++t) {
            Voice &v = voice[t];
            Strip &s = strip[t];
            float x = v.active ? v.process(tp[t]) : 0.0f;
            if (x == 0.0f && s.compEnv < 1e-5f && std::fabs(s.s1) < 1e-6f && std::fabs(s.s2) < 1e-6f) {
                if (out != nullptr && out[2 * t] != nullptr) {
                    out[2 * t][i] = 0.0f;
                    out[2 * t + 1][i] = 0.0f;
                }
                continue;
            }
            if (filterOn[t])
                x = svf(s.s1, s.s2, x, cut[t], res[t], sr).lp;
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
        if (mfxOn)
            mfx(ml, mr);
        if (afxOn) {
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
                x = sat(x * drv) / std::max(0.5f, sat(drv * 0.6f)) * 0.75f;
                lr[ch] = x;
            }
            ml = lr[0];
            mr = lr[1];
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
            tp[d.track][d.tp] = v;
        else
            gp[d.tp] = v;
    }
    {
        int di = stepOf(gidx(G_DLY_TIME), gp[G_DLY_TIME]);
        dlyTimeS = (float)(DIV_BEATS[di] * 60.0 / std::max(20.0, tt.bpm));
    }
    evs.clear();
    if (tt.playing) {
        const double spb = tt.bpm / 60.0 / sr;
        if (!wasPlaying) {
            lastBarStarted = -999999;
            fillBar = crashBar = -1000;
            score.store(0);
            rnd = rnd * 1664525u + 1013904223u;
        }
        collect(tt.ppq, tt.ppq + spb * n, spb, tt.bpm, n);
        std::stable_sort(evs.begin(), evs.end(), [](const Ev &a, const Ev &b) { return a.pos < b.pos; });
        long k = (long)std::floor((tt.ppq + spb * n) * 4.0);
        stepNow.store(k < 0 ? 0 : (int)(k % NSTEP));
        varNow.store(varOfBar(k < 0 ? 0 : k / NSTEP));
    } else {
        stepNow.store(-1);
        varNow.store(curVar);
        inFill.store(false);
    }
    wasPlaying = tt.playing;
    playingNow = tt.playing;
    render(L, R, n, out);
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
