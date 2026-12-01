/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The demo, filmed by the plugin itself: 16 bars at 128 BPM (30 seconds), seven grooves in the classic TR way -
 * 909 techno, 808 electro, 909 house, 808 trap hats, a swung garage groove, italo toms, an 808 break - and the hands
 * on the knobs, faders and keys while they play: the layer's MIX from 808 to 909, tune and decay, the selected
 * channel's filter, TR-REC and HAT TRICK, swing and OFFSIDE, the analog filter, the isolator, MORPH, a fill and the
 * goal after it. Every frame drawn as the plugin draws it, the sound rendered with it sample for sample (offline:
 * nothing can drop out). tools/edit_demo.py cuts it.
 *   ToorFilm OUTDIR [scale]     -> OUTDIR/f00000.jpg ..., OUTDIR/audio.wav, OUTDIR/meters.csv */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <vector>

using namespace tr;

namespace
{
constexpr double BPM = 128.0, FPS = 30.0, SR = 48000.0;
constexpr int BARS = 16;
constexpr int SPF = (int)(SR / FPS);      /* 1600 samples a frame */
constexpr int SUB = 50;                   /* (a bar is 90000 samples: sub-blocks of 50 meet every bar exactly) */

float sstep(float a, float b, float x)
{
    float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
/* there and back: from, to the top at 'peak' (0..1 of the span), back to 'back' */
float swell(float t, float from, float to, float back, float peak = 0.55f)
{
    if (t < peak)
        return from + (to - from) * sstep(0.0f, peak, t);
    return to + (back - to) * sstep(peak, 1.0f, t);
}
void writeWav(const juce::File &f, const juce::AudioBuffer<float> &b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os(new juce::FileOutputStream(f));
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate(SR).withNumChannels(2).withBitsPerSample(24);
    auto w = wav.createWriterFor(os, opts);
    w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
} // namespace

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "film");
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 2.4f;
    const int onlyFrom = argc > 3 ? std::atoi(argv[3]) : -1;      /* (stills: draw only these frames) */
    const int onlyTo = argc > 4 ? std::atoi(argv[4]) : -1;
    out.createDirectory();
    toorclock::fixed() = 0;

    ToorProcessor proc;
    proc.setPlayConfigDetails(0, 2, SR, SUB);
    proc.prepareToPlay(SR, SUB);
    auto set = [&](int p, float v) { proc.param(p)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v)); };
    auto T = [](int t, int tp) { return pidx(t, tp); };
    auto G = [](int g) { return gidx(g); };
    auto kit = [&](int preset) {
        proc.setCurrentProgram(preset);
        set(G(G_TEMPO), bpmToValue((float)BPM));
        set(G(G_VOLUME), 0.78f);
        set(G(G_FILL), 0.0f);
    };
    kit(0);
    proc.uiScaleSet = true;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *te = dynamic_cast<ToorEditor *>(ed.get());
    auto &panel = te->getPanel();
    ed->setSize((int)std::lround(trui::Panel::W * 1.0), (int)std::lround((trui::Panel::H + trui::Bar::H) * 1.0));
    const int IW = (int)std::lround(trui::Panel::W * scale), IH = (int)std::lround((trui::Panel::H + trui::Bar::H) * scale);

    const int frames = (int)std::lround(BARS * 4.0 * 60.0 / BPM * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF), blk(2, SUB);
    juce::FileOutputStream meters(out.getChildFile("meters.csv"));
    meters.setPosition(0);
    meters.truncate();
    meters << "frame,beat,bd,master\n";
    juce::JPEGImageFormat jpg;
    jpg.setQuality(0.93f);

    proc.setInternalPlay(true);
    int lastBar = -1;
    long sample = 0;
    for (int f = 0; f < frames; f++) {
        /* ---- the sound: 32 sub-blocks a frame, the hands moving between them */
        for (int s = 0; s < SPF; s += SUB, sample += SUB) {
            const double beat = (double)sample / SR * BPM / 60.0;
            const int bar = juce::jlimit(0, BARS - 1, (int)(beat / 4.0 + 1e-9));
            const float t = (float)(beat / 4.0 - bar);
            const float tb = (float)std::fmod(beat, 8.0) / 8.0f;      /* (across a pair of bars) */
            const bool enter = bar != lastBar;
            lastBar = bar;
            switch (bar) {
            case 0:     /* 909 techno: KICK OFF */
                if (enter) {
                    kit(0);
                    panel.trackKey(T_BD);
                }
                break;
            case 1:
                set(T(T_OH, TP_DECAY), swell(t, 0.42f, 0.62f, 0.45f));
                break;
            case 2:     /* 808 electro: the layer's MIX from 808 to 909 and back */
                if (enter) {
                    kit(3);
                    panel.trackKey(T_BD);
                    set(T(T_BD, TP_MIX), 0.0f);
                }
                set(T(T_BD, TP_MIX), swell(tb, 0.0f, 1.0f, 0.35f, 0.5f));
                break;
            case 3:
                set(T(T_BD, TP_MIX), swell(tb, 0.0f, 1.0f, 0.35f, 0.5f));
                set(T(T_BD, TP_DECAY), swell(t, 0.72f, 0.85f, 0.7f));
                break;
            case 4:     /* 909 house: tune and decay */
                if (enter) {
                    kit(1);
                    panel.trackKey(T_SD);
                }
                set(T(T_HC, TP_TUNE), swell(t, 0.5f, 0.68f, 0.52f));
                set(T(T_OH, TP_DECAY), swell(t, 0.35f, 0.6f, 0.4f));
                set(T(T_LT, TP_TUNE), swell(t, 0.6f, 0.42f, 0.6f));
                break;
            case 5:     /* the selected channel: C1 CUTOFF, C2 RESO, C5 REV */
                if (enter)
                    panel.trackKey(T_HC);
                set(T(T_HC, TP_CUTOFF), swell(t, 1.0f, 0.55f, 1.0f, 0.5f));
                set(T(T_HC, TP_RESO), swell(t, 0.15f, 0.45f, 0.15f, 0.5f));
                set(T(T_HC, TP_REV), swell(t, 0.3f, 0.55f, 0.3f, 0.6f));
                break;
            case 6:     /* 808 trap hats: TR-REC, the steps */
                if (enter) {
                    kit(6);
                    panel.mode = trui::Panel::M_STEP;
                    panel.edit = trui::Panel::E_NONE;
                    panel.trackKey(T_CH);
                }
                break;
            case 7:     /* HAT TRICK: a step of 3, then 4 */
                if (enter) {
                    panel.edit = trui::Panel::E_SUB;
                    auto p = proc.pattern();
                    for (int k = 0; k < NVAR; ++k)
                        p.v[k].s[T_CH][9] = Step{1, 4, 3, 0}, p.v[k].s[T_CH][14] = Step{1, 4, 4, 0};
                    proc.setPattern(p);
                }
                break;
            case 8:     /* swung garage: PROB, OFFSIDE, SWING */
                if (enter) {
                    kit(5);
                    panel.edit = trui::Panel::E_OFFSIDE;
                    panel.trackKey(T_RS);
                    set(G(G_SWING), 0.4f);
                }
                set(G(G_SWING), swell(tb, 0.4f, 0.72f, 0.6f, 0.6f));
                break;
            case 9:
                if (enter)
                    panel.edit = trui::Panel::E_PROB;
                set(G(G_SWING), swell(tb, 0.4f, 0.72f, 0.6f, 0.6f));
                break;
            case 10:    /* italo toms: the analog filter, closing and opening */
                if (enter) {
                    kit(9);
                    panel.edit = trui::Panel::E_NONE;
                    panel.trackKey(T_LT);
                    set(G(G_AFX_ON), 1.0f), set(G(G_AFX_DRIVE), 0.12f), set(G(G_AFX_FILTER), 0.5f);
                }
                set(G(G_AFX_FILTER), t < 0.55f ? 0.5f - 0.34f * sstep(0.0f, 0.55f, t) : 0.16f + 0.34f * sstep(0.55f, 1.0f, t));
                break;
            case 11:    /* the isolator: the lows out, back in */
                if (enter) {
                    set(G(G_AFX_ON), 0.0f);
                    set(G(G_MFX_TYPE), valueOf(G(G_MFX_TYPE), MFX_ISOLATOR));
                    set(G(G_MFX_C1), 0.5f), set(G(G_MFX_C2), 0.5f), set(G(G_MFX_C3), 0.5f);
                    set(G(G_MFX_ON), 1.0f);
                }
                set(G(G_MFX_C1), t < 0.75f ? 0.5f - 0.5f * sstep(0.05f, 0.3f, t) : 0.5f * sstep(0.75f, 0.98f, t));
                set(G(G_MFX_C3), swell(t, 0.5f, 0.75f, 0.5f, 0.4f));
                break;
            case 12:    /* an 808 break: MORPH into a darker, longer, roomier kit */
                if (enter) {
                    kit(4);
                    panel.trackKey(T_SD);
                    const int keep[] = {T(T_BD, TP_DECAY), T(T_BD, TP_MIX), T(T_SD, TP_TUNE), T(T_SD, TP_REV), T(T_CH, TP_CTRL1),
                                        T(T_OH, TP_DECAY), G(G_REV_LEVEL), T(T_SD, TP_MIX), T(T_CH, TP_DECAY)};
                    float was[9];
                    for (int i = 0; i < 9; ++i)
                        was[i] = proc.value(keep[i]);
                    set(keep[0], 0.85f), set(keep[1], 0.0f), set(keep[2], 0.36f), set(keep[3], 0.4f), set(keep[4], 0.25f);
                    set(keep[5], 0.7f), set(keep[6], 0.75f), set(keep[7], 0.2f), set(keep[8], 0.6f);
                    proc.storeMorph();
                    for (int i = 0; i < 9; ++i)
                        set(keep[i], was[i]);
                    set(G(G_MORPH), 0.0f);
                }
                set(G(G_MORPH), sstep(0.05f, 0.85f, t));
                break;
            case 13:
                set(G(G_MORPH), 1.0f - sstep(0.15f, 0.9f, t));
                if (beat > 55.5)
                    proc.fillOnce = true;          /* (STOPPAGE TIME: the next bar rolls) */
                break;
            case 14:    /* back to 909 techno: the fill */
                if (enter) {
                    kit(0);
                    set(G(G_MORPH), 0.0f);
                    proc.clearMorph();
                }
                break;
            case 15:    /* the goal */
                break;
            default:
                break;
            }
            blk.clear();
            juce::MidiBuffer m;
            proc.processBlock(blk, m);
            for (int c = 0; c < 2; c++)
                all.copyFrom(c, f * SPF + s, blk, c, 0, SUB);
            toorclock::fixed() = (juce::int64)std::lround((double)(sample + SUB) / SR * 1000.0);
        }

        const double beat = (double)(f + 1) * BPM / 60.0 / FPS;
        meters << f << "," << juce::String(beat, 4) << "," << juce::String(proc.level[T_BD].load(), 4) << ","
               << juce::String(proc.masterLevel.load(), 4) << "\n";
        if (onlyFrom >= 0 && (f < onlyFrom || f > onlyTo))
            continue;
        panel.poll();
        te->getBar().poll();
        juce::Image img(juce::Image::RGB, IW, IH, true);
        {
            juce::Graphics g(img);
            g.addTransform(juce::AffineTransform::scale(scale));
            ed->paintEntireComponent(g, true);
        }
        juce::File jf = out.getChildFile(juce::String::formatted("f%05d.jpg", f));
        jf.deleteFile();
        {
            juce::FileOutputStream os(jf);
            jpg.writeImageToStream(img, os);
        }
        if (f % 30 == 0)
            std::printf("frame %d / %d\n", f, frames), std::fflush(stdout);
    }
    meters.flush();
    writeWav(out.getChildFile("audio.wav"), all);
    std::printf("%d frames, %.1f s\n", frames, frames / FPS);
    return 0;
}
