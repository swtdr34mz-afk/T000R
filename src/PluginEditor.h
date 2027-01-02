/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The window: the bar on top (the preset: back / next, its name - a click lists them all -, SAVE, the size A- / A+) and
 * the panel (ui/Panel.h) under it, scaled to the window's width; the window keeps its shape. Its size is kept with the
 * project, and a new instance opens at the size last used. The section zoom: a click on a section's name (a magnifier
 * shows under the mouse) brings it up as large as the window allows, sharp and playable; the X, ESC or a click beside
 * it goes back. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "ui/Panel.h"
#include "ui/Studio.h"
#include "../common/SwtdPicture.h"

namespace trui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(ToorProcessor &p) : proc(p)
    {
        /* PHONE: the phone remote's QR code, a key like SAVE */
        phone = proc.remote.makeButton(juce::Colour(0xffeae2d2), juce::Colour(0xff34312c));
        phone->setBounds(1262, 7, 104, H - 14);
        addAndMakeVisible(*phone);
        /* STEMS: every drum as its own WAV (common/SwtdStems.h) */
        stems.paintFn = swtd::stems::barLook([](float s) { return font(s, true); }, 17.0f, 0xffeae2d2, 0xffffcf5c, 0xff0c0b0a, {0xff3a3732, 0xff272521}, {0xff4a4640, 0xff34312c});
        stems.setBounds(1052, 7, 86, H - 14);
        addAndMakeVisible(stems);
        timerCallback();
        startTimerHz(8);
    }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    std::function<void(float)> onSize;           /* A- / A+ */
    std::function<void()> onStudio;              /* PANEL / STUDIO */
    bool studio = false;
    void poll() { timerCallback(); }
    juce::String tipAt(juce::Point<int> pt) const;

private:
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_SMALLER, B_BIGGER, B_STUDIO, B_UNDO, B_REDO, NB };
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    ToorProcessor &proc;
    swtd::stems::Key stems{proc, proc};
    juce::String shown;
    int seenVersion = -1;
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::Component> phone;
};
} // namespace trui

class ToorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ToorEditor(ToorProcessor &);
    ~ToorEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0a12)); }
    void resized() override;
    bool keyPressed(const juce::KeyPress &k) override { return proc.history.key(k); }
    trui::Panel &getPanel() { return panel; }
    trui::Studio &getStudio() { return studio; }
    trui::Bar &getBar() { return bar; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    ToorProcessor &proc;
    juce::SharedResourcePointer<trui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    trui::Bar bar{proc};
    juce::Component holder;                       /* (the panel's place, under the bar: the zoom works in it) */
    trui::Panel panel;
    trui::Studio studio{proc};                    /* (the STUDIO view: in the panel's place, the bar's key switches) */
    std::unique_ptr<szoom::Driver> zoom;
    bool sized = false;
private:
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "t000r", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "t000r" };
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
