/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The demo, into a WAV file (16 bit, 48 kHz, stereo): each channel alone (808 and 909), then eight bars of every
 * factory preset (with a fill: STOPPAGE TIME).
 *   render_demo out.wav [preset index] */
#include "Engine.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <vector>

using namespace tr;

static void put16(FILE *f, uint16_t v) { std::fwrite(&v, 2, 1, f); }
static void put32(FILE *f, uint32_t v) { std::fwrite(&v, 4, 1, f); }

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "T000R-demo.wav";
    const int only = argc > 2 ? std::atoi(argv[2]) : -1;
    const float sr = 48000.0f;
    std::vector<float> L, R;
    auto add = [&](Engine &e, int n, Transport t) {
        std::vector<float> l((size_t)n), r((size_t)n);
        const int B = 512;
        for (int i = 0; i < n; i += B) {
            int k = std::min(B, n - i);
            Transport s = t;
            s.ppq = t.ppq + (double)i * t.bpm / 60.0 / sr;
            e.process(l.data() + i, r.data() + i, k, s);
        }
        L.insert(L.end(), l.begin(), l.end());
        R.insert(R.end(), r.begin(), r.end());
    };
    if (only < 0)
        for (int c = 0; c < NTR; ++c)
            for (int m = 0; m < 2; ++m) {
                Engine e;
                e.prepare(sr);
                if (isLayer(c))
                    e.setParam(pidx(c, TP_MIX), m ? 1.0f : 0.0f);
                else
                    e.setParam(pidx(c, TP_MODEL), m ? 1.0f : 0.0f);
                for (int k = 0; k < 3; ++k) {
                    e.hit(c, k == 2 ? 1.0f : 0.75f);
                    add(e, (int)(sr * (c >= T_OH ? 0.6f : 0.3f)), Transport());
                }
            }
    int idx = 0;
    for (const auto &pr : factoryPresets()) {
        int me = idx++;
        if (only >= 0 && me != only)
            continue;
        bool empty = true;
        for (auto &v : pr.pat.v)
            empty = empty && v.empty();
        if (empty)
            continue;
        Engine e;
        e.prepare(sr);
        std::vector<float> v((size_t)numParams());
        presetValues(pr, v.data());
        v[(size_t)gidx(G_FILL)] = valueOf(gidx(G_FILL), 2);   /* a fill every 4 bars */
        for (int i = 0; i < numParams(); ++i)
            e.setParam(i, v[(size_t)i]);
        e.pat = pr.pat;
        Transport t;
        t.playing = true;
        t.bpm = pr.tempo;
        t.ppq = 0.0;
        add(e, (int)(sr * 60.0f / pr.tempo * 32.0f), t);
        std::fprintf(stderr, "%-16s goals %d\n", pr.name, e.score.load());
    }
    FILE *f = std::fopen(out, "wb");
    if (!f)
        return 1;
    uint32_t n = (uint32_t)L.size();
    std::fwrite("RIFF", 1, 4, f);
    put32(f, 36 + n * 4);
    std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, (uint32_t)sr);
    put32(f, (uint32_t)sr * 4);
    put16(f, 4);
    put16(f, 16);
    std::fwrite("data", 1, 4, f);
    put32(f, n * 4);
    float peak = 0.0f;
    for (uint32_t i = 0; i < n; ++i) {
        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
        put16(f, (uint16_t)(int16_t)std::lround(std::clamp(L[i], -1.0f, 1.0f) * 32000.0f));
        put16(f, (uint16_t)(int16_t)std::lround(std::clamp(R[i], -1.0f, 1.0f) * 32000.0f));
    }
    std::fclose(f);
    std::fprintf(stderr, "%u samples, peak %.3f\n", n, peak);
    return 0;
}
