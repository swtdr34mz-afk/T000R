/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* The panel's parts as photographs of a kind: modelled in 3D and rendered under one studio lamp at the upper left
 * (tools/parts/render_parts.py), their own shadow in the picture's alpha. Each picture is kept with its halved sizes and
 * drawn from the one nearest above the size wanted (scaled down in one step the grain would flicker). */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <map>
#include <vector>

namespace trui
{
/* held while a window is open (through a juce::SharedResourcePointer), let go with the last */
struct Parts {
    const juce::Image &get(const juce::String &name, float pixels);

private:
    std::map<juce::String, std::vector<juce::Image>> parts;
};
constexpr float KEY_M = 26.0f;       /* the room round a key's and a fader cap's picture (its shadow, its light) */
void drawPart(juce::Graphics &, const juce::String &name, juce::Rectangle<float> r);
/* a knob of diameter d (its picture 2d square), its white line at the angle (radians, 0 = up) */
void drawKnob(juce::Graphics &, juce::Point<float> c, float d, uint32_t seed, float angle);
/* a key w x h with the light through it (lit 0..1, in its colour): the picture is (w + 2 KEY_M) x (h + 2 KEY_M) */
juce::Image makeKey(float w, float h, float density, juce::Colour light, float lit);
/* the same key at any size (its corners kept, its middle stretched): the bar's keys */
void drawKeyAt(juce::Graphics &, juce::Rectangle<float> r, bool over, bool on, juce::Colour light);
} // namespace trui
