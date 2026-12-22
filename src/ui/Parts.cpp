/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "Parts.h"
#include "BinaryData.h"
#include <cmath>

namespace trui
{
using juce::Image;

const Image &Parts::get(const juce::String &name, float pixels)
{
    auto &v = parts[name];
    if (v.empty()) {
        int n = 0;
        const char *d = BinaryData::getNamedResource((name + "_png").toRawUTF8(), n);
        Image im = d != nullptr ? juce::ImageFileFormat::loadFrom(d, (size_t)n) : Image();
        jassert(im.isValid());
        if (im.isNull())
            im = Image(Image::ARGB, 2, 2, true);
        /* (in main memory: its pixels are read here and in makeKey) */
        v.push_back(juce::SoftwareImageType().convert(im.convertedToFormat(Image::ARGB)));
        while (v.back().getWidth() > 24) {
            const Image src = v.back();
            const int w = src.getWidth() / 2, h = src.getHeight() / 2;
            Image half(Image::ARGB, w, h, true, juce::SoftwareImageType());
            {
                const Image::BitmapData a(src, Image::BitmapData::readOnly);
                Image::BitmapData o(half, Image::BitmapData::writeOnly);
                for (int y = 0; y < h; ++y) {
                    const juce::uint8 *s0 = a.getLinePointer(y * 2), *s1 = a.getLinePointer(y * 2 + 1);
                    juce::uint8 *q = o.getLinePointer(y);
                    for (int x = 0; x < w * 4; ++x) {     /* (premultiplied: the plain mean is right) */
                        const int k = (x / 4) * 8 + x % 4;
                        q[x] = (juce::uint8)((s0[k] + s0[k + 4] + s1[k] + s1[k + 4] + 2) / 4);
                    }
                }
            }
            v.push_back(half);
        }
    }
    size_t k = 0;
    while (k + 1 < v.size() && (float)v[k + 1].getWidth() >= pixels * 0.92f)
        ++k;
    return v[k];
}

static float physical(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

void drawPart(juce::Graphics &g, const juce::String &name, juce::Rectangle<float> r)
{
    juce::SharedResourcePointer<Parts> p;
    g.setOpacity(1.0f);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(p->get(name, r.getWidth() * physical(g)), r);
}

void drawKnob(juce::Graphics &g, juce::Point<float> c, float d, uint32_t seed, float angle)
{
    drawPart(g, "knob" + juce::String((int)((seed >> 7) % 4u)), juce::Rectangle<float>(d * 2.0f, d * 2.0f).withCentre(c));
    /* the line, let into the chamfer and down the skirt's edge: brighter where it faces the lamp, its paint not quite even */
    const float R = d * 0.5f, w = R * 0.135f, face = std::cos(angle + 0.785f);
    const float worn = 0.93f + 0.07f * (float)((seed >> 11) % 100u) / 100.0f;
    const auto turn = juce::AffineTransform::rotation(angle + ((float)((seed >> 3) % 100u) / 100.0f - 0.5f) * 0.03f).translated(c);
    juce::Path cut, line;
    cut.addRoundedRectangle(-w * 0.72f, -R * 0.965f, w * 1.44f, R * 0.375f, w * 0.3f);
    line.addRoundedRectangle(-w * 0.5f, -R * 0.955f, w, R * 0.35f, w * 0.22f);
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillPath(cut, turn);
    const float hi = worn * (0.90f + 0.08f * face), lo = worn * (0.74f + 0.12f * face);      /* (the skirt's end falls away from the light) */
    auto a = juce::Point<float>(0.0f, -R * 0.62f).transformedBy(turn), b = juce::Point<float>(0.0f, -R * 0.955f).transformedBy(turn);
    juce::ColourGradient cg(juce::Colour::fromFloatRGBA(hi, hi, hi, 1.0f), a, juce::Colour::fromFloatRGBA(lo, lo, lo * 1.02f, 1.0f), b, false);
    cg.addColour(0.62, juce::Colour::fromFloatRGBA(hi, hi, hi, 1.0f));
    g.setGradientFill(cg);
    g.fillPath(line, turn);
}

static juce::String keyName(float w, float h)
{
    static const struct { float w, h; const char *n; } K[] = {{46, 26, "a"}, {36, 26, "c"}, {40, 22, "d"}, {40, 15, "e"}, {66, 26, "f"}, {62, 56, "g"}, {44, 44, "h"}};
    const char *best = "a";
    float bd = 1e9f;
    for (auto &k : K)
        if (float q = std::fabs(k.w - w) + std::fabs(k.h - h); q < bd)
            bd = q, best = k.n;
    return best;
}

Image makeKey(float w, float h, float density, juce::Colour light, float lit)
{
    juce::SharedResourcePointer<Parts> p;
    const int W = juce::jmax(4, juce::roundToInt((w + 2.0f * KEY_M) * density)), H = juce::jmax(4, juce::roundToInt((h + 2.0f * KEY_M) * density));
    const auto n = keyName(w, h);
    auto scaled = [&](const juce::String &name) {
        Image im(Image::ARGB, W, H, true, juce::SoftwareImageType());
        juce::Graphics g(im);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(p->get(name, (float)W), juce::Rectangle<float>((float)W, (float)H));
        return im;
    };
    Image key = scaled("key_" + n);
    if (lit <= 0.01f)
        return key;
    /* the lamp under it: its light added to the key and to the panel round it, white where it is hottest */
    const Image glow = scaled("glow_" + n);
    const Image::BitmapData gd(glow, Image::BitmapData::readOnly);
    Image::BitmapData kd(key, Image::BitmapData::readWrite);
    const float cr = light.getFloatRed(), cg = light.getFloatGreen(), cb = light.getFloatBlue();
    for (int y = 0; y < H; ++y) {
        const auto *s = (const juce::PixelARGB *)gd.getLinePointer(y);
        auto *q = (juce::PixelARGB *)kd.getLinePointer(y);
        for (int x = 0; x < W; ++x) {
            const float l = (float)s[x].getGreen() / 255.0f * lit;
            if (l < 0.004f)
                continue;
            const float hot = juce::jmax(0.0f, l - 0.62f) * 1.9f, e = l * 1.35f;
            auto add = [&](int old, float c) { return juce::jmin(255.0f, (float)old + 255.0f * (c * e + hot)); };
            const float r = add(q[x].getRed(), cr), g = add(q[x].getGreen(), cg), b = add(q[x].getBlue(), cb);
            /* (premultiplied: on the bare panel the light lies half over, half on top of it) */
            const float a = juce::jmax((float)q[x].getAlpha(), juce::jmax(r, juce::jmax(g, b)));
            q[x].setARGB((juce::uint8)a, (juce::uint8)r, (juce::uint8)g, (juce::uint8)b);
        }
    }
    return key;
}

void drawKeyAt(juce::Graphics &g, juce::Rectangle<float> r, bool over, bool on, juce::Colour light)
{
    /* the 66 x 26 key at the height wanted: its left and right end as they are, its middle drawn out */
    const float s = r.getHeight() / 26.0f, density = juce::jlimit(1.0f, 4.0f, physical(g) * s), end = KEY_M + 12.0f, w0 = 66.0f + 2.0f * KEY_M, h0 = 26.0f + 2.0f * KEY_M;
    const Image im = makeKey(66.0f, 26.0f, density, light, on ? 0.8f : 0.0f);
    const float ix = (float)im.getWidth() / w0;
    const auto o = r.expanded(KEY_M * s);
    const float xs[4] = {o.getX(), o.getX() + end * s, o.getRight() - end * s, o.getRight()};
    const float us[4] = {0.0f, end * ix, (w0 - end) * ix, w0 * ix};
    g.setOpacity(1.0f);
    for (int k = 0; k < 3; ++k) {
        const int u0 = juce::roundToInt(us[k]), u1 = juce::roundToInt(us[k + 1]);
        const Image part = im.getClippedImage({u0, 0, u1 - u0, im.getHeight()});
        g.drawImageTransformed(part, juce::AffineTransform::scale((xs[k + 1] - xs[k]) / (float)(u1 - u0), h0 * s / (float)im.getHeight()).translated(xs[k], o.getY()));
    }
    if (over) {
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(r.reduced(2.0f * s), 2.0f * s);
    }
}
} // namespace trui
