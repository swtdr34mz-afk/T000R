/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The panel, 1600 x 988 units, drawn as the real thing (Render.h): the case in night-blue enamel, the field of
 * controls a sheet of brushed steel, tall black knobs, tall fader caps, black rubber keys lit from inside, the
 * scoreboard behind its glass. The static parts (the enamel and the steel, the print, the logo, the badge, grime and
 * dust) are one picture, made again only when the size changes; the controls are components above it.
 *
 * The layout is the TR way: the effects along the top (ACCENT, REVERB, DELAY, MASTER FX, ANALOG FX), the ten
 * channels below them (three rows of knobs, a fader, its key), the 16 step keys along the bottom, the pattern's keys
 * on the left, the scoreboard, the selected channel's mixer (C1..C6) and MORPH on the right. STUDIO swaps the
 * channels for a grid with every channel's every parameter at once.
 *
 * A right click on any knob or fader opens the host's menu for its parameter (MIDI learn, automation); it never
 * changes a value. */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "Render.h"

namespace trui
{
class Panel : public juce::Component, private juce::Timer
{
public:
    static juce::AudioProcessorParameter *tipParam(juce::Component &c, juce::String &label);
    static constexpr int W = 1600, H = 988;
    explicit Panel(ToorProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void poll();
    std::vector<szoom::Section> zoomSections() const;
    szoom::Sharp sharp;

    struct Knob;
    struct Fader;
    struct Btn;
    struct Display;
    struct Studio;

    /* the step keys' modes */
    enum Mode { M_STEP, M_PLAY };
    enum Edit { E_NONE, E_ACCENT, E_PROB, E_OFFSIDE, E_SUB, E_LAST };
    Mode mode = M_STEP;
    Edit edit = E_NONE;
    bool muteMode = false, chainMode = false;
    void touched(int param);                 /* a knob was turned: the display shows it */
    void message(const juce::String &a, const juce::String &b = {});
    void stepKey(int s, const juce::ModifierKeys &mods);
    void trackKey(int t);
    void stepTrack(int d);
    void selectTrack(int t);       /* only shows it: no mute touched */
    void bindChannel(int t);       /* C1..C6 turn this channel */
    int boundTo = -1;
    /* the selected channel's sound engine (ANALOG / FM / SAMPLE) */
    int engineOf(int t) const;
    juce::String engineText(int t) const;
    void setEngine(int t, int e);
    void chooseSample(int t);
    std::unique_ptr<juce::FileChooser> chooser;
    void varKey(int v);
    ToorProcessor &proc;

    /* (for the snapshot tool: the geometry checks) */
    std::vector<juce::Rectangle<float>> controlBounds() const;
    std::vector<juce::String> overlaps() const;

private:
    juce::SharedResourcePointer<dfui::Workers> workers;
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Knob *> knobs;
    std::vector<Fader *> faders;
    std::vector<Btn *> buttons;
    Display *display = nullptr;
    Studio *studio = nullptr;
    std::vector<juce::Component *> channelParts;    /* (hidden under STUDIO) */
    int lastTouch = -1;
    juce::uint32 lastTouchAt = 0;
    juce::String msgA, msgB;
    juce::uint32 msgUntil = 0;
    juce::uint32 tapLast = 0, goalSeen = 0, goalUntil = 0;
    double tapAvg = 0.0;

    void build();
    juce::Image makeBackground(juce::Rectangle<float> area, float sc);
    void timerCallback() override { poll(); }

    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};

/* the fonts, shared by all open windows */
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold;
};
juce::Font font(float size, bool bold = false);
} // namespace trui
