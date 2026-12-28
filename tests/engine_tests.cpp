/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* T000R!'s engine tests, without JUCE: every channel in both circuits at three rates (it sounds, it ends, nothing
 * explodes), the sequencer (a step plays once at any buffer size, LAST, HAT TRICK, mute, the fill and its goal), the
 * pattern's text form, every factory preset (it plays, stays in bounds, is silent while stopped). */
#include "Engine.h"
#include "../src/HostClock.h"
#include <memory>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace tr;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++fails;                                                                                                   \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                           \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

/* the hits the engine played on channel ch (its flash bit, looked at every 32 samples) */
static int hitsOf(Engine &e, int ch, int n, Transport t, float sr)
{
    std::vector<float> l(32), r(32);
    int count = 0;
    for (int i = 0; i < n; i += 32) {
        Transport s = t;
        s.ppq = t.ppq + (double)i * t.bpm / 60.0 / sr;
        e.process(l.data(), r.data(), 32, s);
        if (e.flash.exchange(0) & (1u << ch))
            ++count;
    }
    return count;
}

static void run(Engine &e, std::vector<float> &l, std::vector<float> &r, int n, Transport t, int block, float sr)
{
    l.assign((size_t)n, 0.0f);
    r.assign((size_t)n, 0.0f);
    for (int i = 0; i < n; i += block) {
        int k = std::min(block, n - i);
        Transport s = t;
        s.ppq = t.ppq + (double)i * t.bpm / 60.0 / sr;
        e.process(l.data() + i, r.data() + i, k, s);
    }
}

/* the onsets: where the signal jumps from quiet */
static int onsets(const std::vector<float> &x, float sr)
{
    int n = 0, hold = 0;
    float env = 0.0f;
    bool armed = true;       /* (it was quiet: the next rise is a hit, however softly it starts) */
    for (size_t i = 0; i < x.size(); ++i) {
        float a = std::fabs(x[i]);
        if (hold > 0)
            --hold;
        if (env < 0.01f)
            armed = true;
        if (a > 0.05f && armed && hold == 0) {
            ++n;
            armed = false;
            hold = (int)(sr * 0.03f);
        }
        env = std::max(a, env * 0.995f);
    }
    return n;
}

int main()
{
    /* ANALOG FX on with the filter in the middle and no drive: the sound untouched (a user report) */
    {
        Engine a, b;
        a.prepare(48000.0f);
        b.prepare(48000.0f);
        b.setParam(gidx(G_AFX_ON), 1.0f);
        b.setParam(gidx(G_AFX_FILTER), 0.5f);
        b.setParam(gidx(G_AFX_DRIVE), 0.0f);
        a.hit(T_SD, 1.0f);
        b.hit(T_SD, 1.0f);
        std::vector<float> al, ar, bl, br;
        run(a, al, ar, 24000, Transport(), 256, 48000.0f);
        run(b, bl, br, 24000, Transport(), 256, 48000.0f);
        float d = 0.0f, pk = 0.0f;
        for (size_t i = 0; i < al.size(); ++i) {
            d = std::max(d, std::fabs(al[i] - bl[i]) + std::fabs(ar[i] - br[i]));
            pk = std::max(pk, std::fabs(al[i]));
        }
        CHECK(pk > 0.01f && d < 1e-4f * pk, "analog FX at rest changes the sound: %g (peak %g)", d, pk);
    }
    /* every channel, both circuits, three rates */
    for (float sr : {44100.0f, 48000.0f, 96000.0f})
        for (int c = 0; c < NTR; ++c)
            for (int m = 0; m < 2; ++m) {
                Engine e;
                e.prepare(sr);
                e.setParam(isLayer(c) ? pidx(c, TP_MIX) : pidx(c, TP_MODEL), m ? 1.0f : 0.0f);
                e.hit(c, 1.0f);
                std::vector<float> l, r;
                run(e, l, r, (int)(sr * (c >= T_CC ? 16.0f : 4.0f)), Transport(), 256, sr);
                float peak = 0.0f, tail = 0.0f;
                bool finite = true;
                for (size_t i = 0; i < l.size(); ++i) {
                    finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
                    peak = std::max(peak, std::fabs(l[i]));
                    if (i > l.size() * 3 / 4)
                        tail = std::max(tail, std::fabs(l[i]));
                }
                CHECK(finite, "%s %s at %.0f: not finite", TR_SHORT[c], m ? "909" : "808", sr);
                CHECK(peak > 0.05f, "%s %s at %.0f: too quiet (%.3f)", TR_SHORT[c], m ? "909" : "808", sr, peak);
                CHECK(peak < 1.0f, "%s %s at %.0f: clips (%.3f)", TR_SHORT[c], m ? "909" : "808", sr, peak);
                CHECK(tail < 0.003f, "%s %s at %.0f: does not end (%.4f)", TR_SHORT[c], m ? "909" : "808", sr, tail);
            }

    /* FM: every type on every channel - it sounds, stays finite, under clipping, and ends */
    for (int c = 0; c < NTR; ++c)
        for (int ty = 0; ty < NFM; ++ty) {
            const float sr = 48000.0f;
            Engine e;
            e.prepare(sr);
            e.setParam(pidx(c, TP_ENGINE), valueOf(pidx(c, TP_ENGINE), ENG_FM));
            e.setParam(pidx(c, TP_FMTYPE), valueOf(pidx(c, TP_FMTYPE), ty));
            e.setParam(pidx(c, TP_CTRL1), 1.0f);
            e.setParam(pidx(c, TP_DECAY), 1.0f);
            e.hit(c, 1.0f);
            std::vector<float> l, r;
            run(e, l, r, (int)(sr * 12.0f), Transport(), 256, sr);
            float peak = 0.0f, tail = 0.0f;
            bool finite = true;
            for (size_t i = 0; i < l.size(); ++i) {
                finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
                peak = std::max(peak, std::fabs(l[i]));
                if (i > l.size() * 3 / 4)
                    tail = std::max(tail, std::fabs(l[i]));
            }
            CHECK(finite, "FM %s on %s: not finite", FM_NAME[ty], TR_SHORT[c]);
            CHECK(peak > 0.05f, "FM %s on %s: too quiet (%.3f)", FM_NAME[ty], TR_SHORT[c], peak);
            CHECK(peak < 1.0f, "FM %s on %s: clips (%.3f)", FM_NAME[ty], TR_SHORT[c], peak);
            CHECK(tail < 0.003f, "FM %s on %s: does not end (%.4f)", FM_NAME[ty], TR_SHORT[c], tail);
        }
    /* SAMPLE: silent without one; with one it plays it (at TUNE's pitch: an octave up, half as long), and a
     * DECAY under the middle cuts it short */
    {
        const float sr = 48000.0f;
        SampleData sd;
        sd.rate = 44100.0f;
        sd.d.resize(44100);   /* one second of a 220 Hz sine */
        for (size_t i = 0; i < sd.d.size(); ++i)
            sd.d[i] = 0.5f * std::sin(6.2831853f * 220.0f * (float)i / 44100.0f);
        auto len = [&](float tune, float decay, bool load) {
            Engine e;
            e.prepare(sr);
            e.setParam(pidx(T_SD, TP_ENGINE), valueOf(pidx(T_SD, TP_ENGINE), ENG_SAMPLE));
            e.setParam(pidx(T_SD, TP_TUNE), tune);
            e.setParam(pidx(T_SD, TP_DECAY), decay);
            e.setParam(pidx(T_SD, TP_CUTOFF), 1.0f);
            if (load)
                e.samples[T_SD].store(&sd);
            e.hit(T_SD, 1.0f);
            std::vector<float> l, r;
            run(e, l, r, (int)(sr * 2.0f), Transport(), 256, sr);
            size_t lastLoud = 0;
            for (size_t i = 0; i < l.size(); ++i)
                if (std::fabs(l[i]) > 0.02f)
                    lastLoud = i;
            return (float)lastLoud / sr;
        };
        CHECK(len(0.5f, 0.5f, false) == 0.0f, "SAMPLE: sounds without a sample");
        float full = len(0.5f, 0.5f, true), up = len(1.0f, 0.5f, true), shortd = len(0.5f, 0.2f, true);
        CHECK(full > 0.95f && full < 1.05f, "SAMPLE: plays %.3f s of a 1 s sample", full);
        CHECK(up > 0.45f && up < 0.55f, "SAMPLE: an octave up plays %.3f s (want 0.5)", up);
        CHECK(shortd < 0.5f, "SAMPLE: DECAY low does not shorten it (%.3f s)", shortd);
    }

    /* a channel with its own output: out of the mix - or, for Audio Units, in the mix and on its output both */
    for (int also = 0; also < 2; ++also) {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        e.outsAlsoMix = also == 1;
        std::vector<float> l(4096), r(4096), ol(4096), orr(4096);
        float *outs[2 * NTR] = {};
        outs[2 * T_BD] = ol.data();
        outs[2 * T_BD + 1] = orr.data();
        e.hit(T_BD, 1.0f);
        e.process(l.data(), r.data(), 4096, Transport(), outs);
        float mix = 0.0f, own = 0.0f;
        for (int i = 0; i < 4096; ++i)
            mix = std::max(mix, std::fabs(l[(size_t)i])), own = std::max(own, std::fabs(ol[(size_t)i]));
        CHECK(own > 0.05f, "own output silent (%d)", also);
        CHECK(also ? mix > 0.05f : mix < 0.01f, "mix with own output: %.3f (%d)", mix, also);
    }
    /* the sequencer: four kicks a bar, at any buffer size, the same */
    {
        const float sr = 48000.0f;
        int counts[3];
        int bs[3] = {1, 64, 1024};
        for (int b = 0; b < 3; ++b) {
            Engine e;
            e.prepare(sr);
            e.setParam(pidx(T_BD, TP_DECAY), 0.0f);
            for (int s = 0; s < NSTEP; s += 4)
                e.pat.v[0].s[T_BD][s].on = 1;
            Transport t;
            t.playing = true;
            t.bpm = 120.0;
            std::vector<float> l, r;
            run(e, l, r, (int)(sr * 2.0f) - 100, t, bs[b], sr);   /* one bar */
            counts[b] = onsets(l, sr);
        }
        CHECK(counts[0] == 4 && counts[1] == 4 && counts[2] == 4, "kicks a bar: %d %d %d", counts[0], counts[1], counts[2]);
    }
    /* LAST: a 3-step rim against 16 */
    {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        e.pat.v[0].s[T_RS][0].on = 1;
        e.pat.v[0].last[T_RS] = 3;
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        int n = hitsOf(e, T_RS, (int)(sr * 2.0f) - 100, t, sr);
        CHECK(n == 6, "LAST 3: %d hits in a bar (6 expected)", n);
    }
    /* HAT TRICK: a step of 3 */
    {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        e.setParam(pidx(T_CH, TP_DECAY), 0.1f);
        e.pat.v[0].s[T_CH][0].on = 1;
        e.pat.v[0].s[T_CH][0].sub = 3;
        Transport t;
        t.playing = true;
        t.bpm = 60.0;
        int n = hitsOf(e, T_CH, (int)(sr * 0.24f), t, sr);
        CHECK(n == 3, "HAT TRICK 3: %d hits", n);
    }
    /* mute */
    {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        e.pat.v[0].s[T_BD][0].on = 1;
        e.setParam(pidx(T_BD, TP_MUTE), 1.0f);
        Transport t;
        t.playing = true;
        std::vector<float> l, r;
        run(e, l, r, 20000, t, 256, sr);
        float pk = 0;
        for (float x : l)
            pk = std::max(pk, std::fabs(x));
        CHECK(pk < 1e-4f, "muted BD sounds (%.4f)", pk);
    }
    /* the fill every 2 bars: goals */
    {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        e.setParam(gidx(G_FILL), valueOf(gidx(G_FILL), 1));
        e.pat.v[0].s[T_BD][0].on = 1;
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        std::vector<float> l, r;
        run(e, l, r, (int)(sr * 2.0f * 6.5f), t, 512, sr);
        CHECK(e.score.load() == 3, "goals after 6 bars, a fill every 2: %d", e.score.load());
    }
    /* the pattern as text */
    {
        Pattern p;
        p.chain = 0x05;
        p.v[0].s[T_SD][4] = Step{1, 2, 3, -2};
        p.v[2].accent[7] = 1;
        p.v[2].last[T_CH] = 12;
        p.v[2].s[T_RC][15].on = 1;
        Pattern q = patternFromString(patternToString(p));
        CHECK(q.chain == 0x05 && q.v[0].s[T_SD][4].on && q.v[0].s[T_SD][4].prob == 2 && q.v[0].s[T_SD][4].sub == 3 &&
                  q.v[0].s[T_SD][4].nudge == -2 && q.v[2].accent[7] && q.v[2].last[T_CH] == 12 && q.v[2].s[T_RC][15].on,
              "the pattern's text form");
    }
    /* every factory preset: it plays, it stays in bounds; stopped it is silent */
    for (const auto &pr : factoryPresets()) {
        const float sr = 48000.0f;
        Engine e;
        e.prepare(sr);
        std::vector<float> v((size_t)numParams());
        presetValues(pr, v.data());
        for (int i = 0; i < numParams(); ++i)
            e.setParam(i, v[(size_t)i]);
        e.pat = pr.pat;
        std::vector<float> l, r;
        run(e, l, r, (int)(sr * 1.0f), Transport(), 512, sr);
        float pk = 0;
        for (float x : l)
            pk = std::max(pk, std::fabs(x));
        CHECK(pk < 1e-4f, "%s sounds by itself (%.4f)", pr.name, pk);
        Transport t;
        t.playing = true;
        t.bpm = pr.tempo;
        run(e, l, r, (int)(sr * 8.0f), t, 333, sr);
        pk = 0;
        bool fin = true;
        for (size_t i = 0; i < l.size(); ++i) {
            fin = fin && std::isfinite(l[i]) && std::isfinite(r[i]);
            pk = std::max(pk, std::max(std::fabs(l[i]), std::fabs(r[i])));
        }
        bool empty = true;
        for (auto &va : pr.pat.v)
            empty = empty && va.empty();
        CHECK(fin, "%s: not finite", pr.name);
        CHECK(empty || pk > 0.1f, "%s: too quiet (%.3f)", pr.name, pk);
        CHECK(pk <= 1.0f, "%s: clips (%.3f)", pr.name, pk);
    }
    /* clicks: every knob jumped while drums ring (each one up and down from its default). Measured as the hiss
       of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of the loudest window before or after) - a click stands out */
    {
        std::vector<float> cl(8000), cr(8000);
        float worst = 0.0f;
        std::string worstWhat;
        for (int p = 0; p < numParams(); ++p) {
            if (params()[(size_t)p].steps != 0)
                continue;
            for (int dir = 0; dir < 2; ++dir) {
                const float def = (params()[(size_t)p].def), to = dir ? (def > 0.5f ? 0.0f : 1.0f) : (def > 0.5f ? 0.2f : 0.8f);
                auto en = std::make_unique<Engine>();
                en->prepare(48000.0f);
                Transport tr;
                int at = 0;
                auto go = [&](int n) { for (int k = 0; k < n; k += 64) { int m = std::min(64, n - k); en->process(cl.data() + at, cr.data() + at, m, tr); at += m; } };
                go(1000);
                at = 0;
                (en->hit(0, 1.0f), en->hit(3, 1.0f));
                go(3008);
                at = 0;
                go(1792);
                en->setParam(p, to);
                go(4800);
                const int W = 64;
                auto hf = [&](int w) { double s = 0; for (int i = std::max(2, w * W); i < (w + 1) * W; ++i) { float a = cl[i] - 2 * cl[i - 1] + cl[i - 2], b = cr[i] - 2 * cr[i - 1] + cr[i - 2]; s += a * a + b * b; } return s; };
                std::vector<double> bef, aft;
                for (int q = 0; q < 28; ++q) bef.push_back(hf(q));
                double burst = 0;
                for (int q = 28; q < 40; ++q) burst = std::max(burst, hf(q));
                for (int q = 50; q < 88; ++q) aft.push_back(hf(q));
                std::sort(bef.begin(), bef.end());
                std::sort(aft.begin(), aft.end());
                double usual = std::max({bef[bef.size() / 2], aft[aft.size() / 2], bef.back() / 4, aft.back() / 4}) + 1e-9;
                float ratio = (float)(burst / usual);
                bool finite = true;
                for (int i = 0; i < 6592; ++i) finite = finite && std::isfinite(cl[i]) && std::isfinite(cr[i]);
                CHECK(finite, "click test: %s gives NaN", params()[(size_t)p].name);
                if (ratio > worst) { worst = ratio; worstWhat = params()[(size_t)p].name; worstWhat += dir ? " (all the way)" : ""; }
            }
        }
        std::printf("clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat.c_str(), worst);
        CHECK(worst < 400.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat.c_str(), worst);
    }
    /* THE CLOCK (src/HostClock.h) with the engine: a DAW's position as it is really told - rounded to ticks, jittering -
     * and a one-bar loop going round inside a block: every step once, FILL still comes */
    for (int host = 0; host < 3; ++host)
        for (int blk : {64, 441, 1024})
            for (double bpm : {120.0, 133.7})
                for (int mode = 0; mode < 2; ++mode) {
                    auto ep = std::make_unique<Engine>();
                    Engine &e = *ep;
                    e.prepare(48000.0f);
                    for (int s = 0; s < 16; ++s)
                        e.pat.v[0].s[0][s].on = 1;
                    bool asked = false;
                    HostClock clk;
                    std::vector<float> l((size_t)blk), r((size_t)blk);
                    double at = 0.0, all = 0.0;
                    uint32_t rnd = 1;
                    const double len = bpm / 60.0 * blk / 48000.0;
                    while (all < 63.6) {
                        rnd = rnd * 1664525u + 1013904223u;
                        const double told = host == 0 ? std::round(at * 960.0) / 960.0 : host == 1 ? std::max(0.0, at + ((rnd >> 8) / 16777216.0 - 0.5) * 0.002) : at;
                        clk.block(true, told, len, blk / 2400.0);
                        if (clk.jumped)
                            e.rebase(clk.lap);
                        Transport t;
                        t.playing = true, t.bpm = bpm, t.ppq = clk.from, t.end = clk.to;
                        if (mode && !asked && all > 6.0)
                            asked = e.fillOnce = true;
                        e.process(l.data(), r.data(), blk, t);
                        at += len, all += len;
                        if (host == 2 && at >= 4.0 - 1e-9)
                            at = std::max(0.0, at - 4.0);
                    }
                    const int a = (int)e.fired[0].load(), want = (int)std::ceil(all * 4.0 - 1e-9);
                    if (mode == 0)
                        CHECK(a == want, "clock: host %d block %d bpm %.1f: %d hits for %d", host, blk, bpm, a, want);
                    else
                        CHECK(!e.fillOnce && e.fired[1].load() == 4 && e.score.load() == 1, "clock: host %d block %d bpm %.1f: the fill: %d snares for 4, %d goals for 1", host, blk, bpm, (int)e.fired[1].load(), e.score.load());
                }
    /* a new hit while the old one still sounds: the old one goes on from its last sample, whatever the velocities (the
     * attack's own first sample is not counted); the choke takes the same time at every rate, also choked twice */
    for (float sr : {44100.0f, 48000.0f, 96000.0f}) {
        float p[64];
        for (auto &x : p) x = 0.5f;
        p[TP_DECAY] = 1.0f, p[TP_MODEL] = p[TP_ENGINE] = p[TP_MUTE] = 0.0f;
        for (int ch : {(int)T_BD, (int)T_LT, (int)T_HT})
            for (float v1 : {1.0f, 0.4f})
                for (float v2 : {1.0f, 0.3f}) {
                    auto fresh = [&] { Voice v; v.track = ch; v.prepare(sr, 1234u); return v; };
                    Voice c = fresh();
                    c.trigger(v2, 0.0f);
                    const float cold = c.process(p);
                    float worst = 0.0f, level = 0.0f;
                    for (int off = 0; off < 60; ++off) {
                        Voice v = fresh();
                        v.trigger(v1, 0.0f);
                        float a = 0.0f;
                        for (int i = 0; i < (int)(sr * (0.05f + 0.0004f * (float)off)); ++i) a = v.process(p);
                        v.trigger(v2, 0.0f);
                        worst = std::max(worst, std::fabs(v.process(p) - a - cold));
                        level = std::max(level, std::fabs(a));
                    }
                    CHECK(level > 0.1f && worst < 0.06f, "%s hit again (%.1f, then %.1f) at %.0f: a jump of %.3f (the old hit at %.3f)", TR_SHORT[ch], v1, v2, sr, worst, level);
                }
        for (bool twice : {false, true}) {
            Voice v;
            v.track = T_OH, v.prepare(sr, 1234u);
            v.trigger(1.0f, 0.0f);
            for (int i = 0; i < (int)(sr * 0.02f); ++i) v.process(p);
            v.choke();
            int n = 0;
            for (; v.active && n < (int)sr; ++n) {
                if (twice && n == (int)(sr * 0.02f)) v.choke();
                v.process(p);
            }
            const float ms = 1000.0f * (float)n / sr;
            CHECK(ms > 53.0f && ms < 56.5f, "the choke takes %.1f ms at %.0f (%d)", ms, sr, (int)twice);
        }
    }
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
