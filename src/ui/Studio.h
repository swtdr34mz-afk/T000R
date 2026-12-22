/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The STUDIO view, as in HERZRASEN (one look for every swtdr34mz drum machine): the sequencer in the open, for a mouse
 * in a DAW. Drawn on a 1600-wide sheet, scaled to the panel's width.
 *  - all ten channels as rows of the variation's 16 steps: probability and HAT TRICK on the trig, OFFSIDE as its
 *    offset, a level meter and mute per channel; a channel's LAST step dragged at its end; the accent lane under them
 *  - a strip of the channel's main knobs per row (drag sideways, double click: back to its default)
 *  - on top: the variations A..H as tiles with their trigs in small (click: that one; shift-click: in or out of the
 *    chain), the swing; the held step's fields (a right click holds a step); COPY / PASTE / CLEAR; the pads below. */
#pragma once
#include "../Grip.h"
#include "../PluginProcessor.h"

namespace trui
{
class Studio : public juce::Component, private juce::Timer
{
public:
    explicit Studio(ToorProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    bool keyPressed(const juce::KeyPress &k) override;
    void visibilityChanged() override
    {
        if (isVisible()) { startTimerHz(30); timerCallback(); } else stopTimer();
    }
    void hold(int track, int step) { holdT = track; holdS = step; if (track >= 0) proc.selTrack.store(track); repaint(); }
    static constexpr float SW = 1600.0f;
    std::function<void(int)> onSample;   /* SAMPLE: a sound file for the selected channel (the panel's chooser) */

private:
    ToorProcessor &proc;
    int holdT = -1, holdS = -1;
    enum Hit { H_NONE, H_STEP, H_ACC, H_NAME, H_MUTE, H_KNOB, H_VAR, H_SWING, H_LEN, H_FIELD, H_PAD, H_COPY, H_PASTE, H_CLEAR, H_SAMPLE, H_TEMPO };
    struct Where {
        Hit what = H_NONE;
        int track = -1, idx = -1;
    };
    Where at(juce::Point<float> q) const;
    juce::Point<float> sheet(juce::Point<float> p) const { return p / scale(); }
    float scale() const { return (float)getWidth() / SW; }
    Where drag;
    Grip grip;                       /* the tempo while the mouse holds it */
    juce::Point<float> downPos;
    float dragStart = 0.0f, dragVal = 0.0f;
    int paintLast = -1;   /* step painting: the last step set, -1 = no paint */
    bool paintOn = false;
    int insT = -1, insS = -1;   /* the step last set with a click: shown in the STEP panel (ESC: off) */
    void edit(const std::function<void(tr::Variation &)> &f);
    int knobParam(int t, int k) const;
    tr::Pattern snap;
    void timerCallback() override;
};
} // namespace trui
