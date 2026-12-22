/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI; from HERRIN) */
#include "Toggle.h"
#include <cmath>
namespace toggle
{
using juce::Colour;
struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }   /* 0..1 */
    float bi() { return next() * 2.0f - 1.0f; }
};
/* ---------------------------------------------------------------------------- the real toggle --- */
/* (the lamp: from the top left, as everywhere on the panel) */
static const juce::Point<float> LIGHT { -0.55f, -0.83f };

/* chrome: what a polished surface facing n (a unit vector in the panel's plane, its tilt t: 0 flat, 1 edge-on)
 * reflects - the dark room, the lamp where it faces it, a bright rim of sky on the edges */
static Colour chromeAt(juce::Point<float> n, float t, float spec = 1.0f)
{
    float facing = juce::jlimit(-1.0f, 1.0f, n.x * LIGHT.x + n.y * LIGHT.y);
    float base = 0.22f + 0.30f * (1.0f - t) + 0.35f * juce::jmax(0.0f, facing) * t;
    float hot = std::pow(juce::jmax(0.0f, facing), 18.0f) * spec * t;
    float v = juce::jlimit(0.0f, 1.0f, base + hot * 0.9f - juce::jmax(0.0f, -facing) * 0.16f * t);
    return Colour::fromFloatRGBA(v * 0.97f, v * 0.98f, v, 1.0f);
}

void toggleMount(juce::Graphics &g, juce::Point<float> c, float nut, juce::uint32 variant)
{
    Rng rv(variant * 2654435761u + 7u);
    const float washer = nut * 1.32f;
    /* where it is screwed in: a soft dark ring round the washer, a soft shadow */
    for (int i = 6; i >= 1; i--) {
        g.setColour(Colour(0xff000000).withAlpha(0.07f));
        float e = (float)i * 0.9f;
        g.fillEllipse(c.x - washer - e + 0.8f, c.y - washer - e + 1.6f, 2 * (washer + e), 2 * (washer + e));
    }
    /* the washer: a thin brushed ring, lit at the upper left, its outer edge catching the lamp */
    {
        juce::ColourGradient wg(Colour(0xffb9bcc0), c.x + LIGHT.x * washer, c.y + LIGHT.y * washer, Colour(0xff2c2e31),
                                c.x - LIGHT.x * washer, c.y - LIGHT.y * washer, false);
        wg.addColour(0.45, Colour(0xff6c6f73));
        g.setGradientFill(wg);
        g.fillEllipse(c.x - washer, c.y - washer, 2 * washer, 2 * washer);
        Rng br(variant + 11u);                                       /* the brushing: fine concentric rings */
        for (int i = 0; i < 9; i++) {
            float rr = nut * 0.98f + (washer - nut) * br.next();
            g.setColour(Colour(br.next() < 0.5f ? 0x14ffffff : 0x18000000));
            g.drawEllipse(c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.35f);
        }
        g.setColour(Colour(0x70ffffff));
        juce::Path rim; rim.addCentredArc(c.x, c.y, washer - 0.4f, washer - 0.4f, 0.0f, -2.3f, -0.6f, true);
        g.strokePath(rim, juce::PathStrokeType(0.8f));
        g.setColour(Colour(0xc0000000)); g.drawEllipse(c.x - washer, c.y - washer, 2 * washer, 2 * washer, 0.6f);
    }
    /* the hex nut: six flats, each lit by how it faces the lamp; its top face a little duller; turned its own way */
    {
        float rot = rv.next() * juce::MathConstants<float>::pi / 3.0f;
        juce::Point<float> v[6], in[6];
        const float top = nut * 0.74f;
        for (int i = 0; i < 6; i++) {
            float a = rot + (float)i * juce::MathConstants<float>::pi / 3.0f;
            v[i] = c + juce::Point<float>(std::cos(a), std::sin(a)) * nut;
            in[i] = c + juce::Point<float>(std::cos(a), std::sin(a)) * top;
        }
        juce::Path outline;
        outline.startNewSubPath(v[0]);
        for (int i = 1; i < 6; i++) outline.lineTo(v[i]);
        outline.closeSubPath();
        juce::DropShadow(Colour(0xa0000000), 3, { 1, 2 }).drawForPath(g, outline);
        for (int i = 0; i < 6; i++) {                                /* the chamfered flats round the top */
            int j = (i + 1) % 6;
            juce::Path f;
            f.startNewSubPath(v[i]); f.lineTo(v[j]); f.lineTo(in[j]); f.lineTo(in[i]); f.closeSubPath();
            auto mid = (v[i] + v[j]) * 0.5f - c;
            float len = std::sqrt(mid.x * mid.x + mid.y * mid.y);
            juce::Point<float> n(mid.x / len, mid.y / len);
            auto col = chromeAt(n, 0.85f, 0.9f + 0.2f * rv.next());
            juce::ColourGradient fg(col.brighter(0.08f), in[i].x, in[i].y, col.darker(0.25f), v[j].x, v[j].y, false);
            g.setGradientFill(fg); g.fillPath(f);
            g.setColour(Colour(0x60000000)); g.strokePath(f, juce::PathStrokeType(0.35f));
        }
        juce::Path topFace;
        topFace.startNewSubPath(in[0]);
        for (int i = 1; i < 6; i++) topFace.lineTo(in[i]);
        topFace.closeSubPath();
        juce::ColourGradient tg(Colour(0xff9da0a5), c.x + LIGHT.x * top, c.y + LIGHT.y * top, Colour(0xff45474b),
                                c.x - LIGHT.x * top, c.y - LIGHT.y * top, false);
        g.setGradientFill(tg); g.fillPath(topFace);
        for (int i = 0; i < 3; i++) {                                /* fine tool marks on the nut's face */
            float a = rv.next() * 6.283f, rr = top * (0.5f + 0.4f * rv.next());
            g.setColour(Colour(0x22ffffff));
            g.drawLine(c.x + std::cos(a) * rr * 0.4f, c.y + std::sin(a) * rr * 0.4f, c.x + std::cos(a) * rr, c.y + std::sin(a) * rr, 0.3f);
        }
        g.setColour(Colour(0x90000000)); g.strokePath(outline, juce::PathStrokeType(0.5f));
    }
    /* the threaded bushing through it: a short chrome cylinder, its thread as rings, the dark hole the lever leaves by */
    {
        const float bu = nut * 0.5f;
        juce::ColourGradient bg(Colour(0xffd9dce0), c.x + LIGHT.x * bu, c.y + LIGHT.y * bu, Colour(0xff1d1e20), c.x - LIGHT.x * bu,
                                c.y - LIGHT.y * bu, false);
        bg.addColour(0.35, Colour(0xff8a8d92));
        g.setGradientFill(bg); g.fillEllipse(c.x - bu, c.y - bu, 2 * bu, 2 * bu);
        for (int i = 1; i <= 2; i++) {
            float rr = bu * (1.0f - 0.16f * (float)i);
            g.setColour(Colour(0x50000000)); g.drawEllipse(c.x - rr, c.y - rr + 0.3f, 2 * rr, 2 * rr, 0.45f);
            g.setColour(Colour(0x30ffffff)); g.drawEllipse(c.x - rr, c.y - rr - 0.2f, 2 * rr, 2 * rr, 0.3f);
        }
        const float hole = bu * 0.52f;
        juce::ColourGradient hg(Colour(0xff000000), c.x - hole * 0.3f, c.y - hole * 0.3f, Colour(0xff26272a), c.x + hole, c.y + hole, true);
        g.setGradientFill(hg); g.fillEllipse(c.x - hole, c.y - hole, 2 * hole, 2 * hole);
    }
}

void toggleBat(juce::Graphics &g, juce::Point<float> c, juce::Point<float> tilt, float length, juce::uint32 variant)
{
    Rng rv(variant * 40503u + 3u);
    auto tip = c + tilt * length;
    auto d = tip - c;
    float L = std::sqrt(d.x * d.x + d.y * d.y);
    const float w0 = length * 0.17f, w1 = length * 0.11f, ball = length * 0.2f;   /* (base, neck, the ball tip) */
    juce::Point<float> ax = L > 0.5f ? juce::Point<float>(d.x / L, d.y / L) : juce::Point<float>(0.0f, -1.0f);
    juce::Point<float> nx(-ax.y, ax.x);                                     /* across the rod */
    /* its shadow on the panel: long and soft, away from the lamp (the lever stands up from the panel) */
    {
        juce::Point<float> sh(-LIGHT.x * length * 0.55f, -LIGHT.y * length * 0.55f);
        for (int i = 0; i < 5; i++) {
            float k = (float)i;
            g.setColour(Colour(0xff000000).withAlpha(0.13f - 0.02f * k));
            juce::Path s;
            s.startNewSubPath(c);
            s.lineTo(tip + sh * (0.6f + 0.1f * k));
            g.strokePath(s, juce::PathStrokeType(w0 * (1.4f + 0.45f * k), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        auto bs = tip + sh * 0.75f;
        g.setColour(Colour(0x50000000)); g.fillEllipse(bs.x - ball * 1.3f, bs.y - ball * 1.1f, ball * 2.6f, ball * 2.2f);
    }
    if (L > 0.5f) {
        /* the rod: a tapering polished cylinder - across it the room dark at the edges, the lamp a bright stripe
         * on the side facing it, the panel's black reflected along the far side */
        juce::Path rod;
        rod.startNewSubPath(c + nx * w0); rod.lineTo(tip + nx * w1); rod.lineTo(tip - nx * w1); rod.lineTo(c - nx * w0); rod.closeSubPath();
        float side = nx.x * LIGHT.x + nx.y * LIGHT.y;                    /* (which edge faces the lamp) */
        auto lit = side > 0 ? 1.0f : -1.0f;
        auto mid = (c + tip) * 0.5f;
        juce::ColourGradient cg(Colour(0xff1b1c1e), mid.x + nx.x * w0 * lit, mid.y + nx.y * w0 * lit, Colour(0xff1b1c1e),
                                mid.x - nx.x * w0 * lit, mid.y - nx.y * w0 * lit, false);
        cg.addColour(0.12, Colour(0xff8c9096));
        cg.addColour(0.26, Colour(0xfff6f8fa));                          /* the lamp */
        cg.addColour(0.38, Colour(0xffa5a9ae));
        cg.addColour(0.62, Colour(0xff3b3d40));                          /* the dark room */
        cg.addColour(0.84, Colour(0xff6f7277));                          /* the panel's sheen, faint */
        g.setGradientFill(cg); g.fillPath(rod);
        /* along it: brighter toward the tip (nearer the lamp, nearer the eye) */
        juce::ColourGradient lg(Colour(0x40000000), c.x, c.y, Colour(0x00000000), tip.x, tip.y, false);
        g.setGradientFill(lg); g.fillPath(rod);
        g.setColour(Colour(0x70000000)); g.strokePath(rod, juce::PathStrokeType(0.4f));
        /* a fine scratch or two in the chrome */
        for (int i = 0; i < 2; i++) {
            float t0 = 0.2f + 0.6f * rv.next(), off = rv.bi() * w1 * 0.6f;
            auto p0 = c + d * t0 + nx * off;
            g.setColour(Colour(0x30ffffff)); g.drawLine(p0.x, p0.y, p0.x + ax.x * 2.5f, p0.y + ax.y * 2.5f, 0.25f);
        }
    }
    /* the ball tip: a polished sphere - the room's dark, the lamp's hot spot and its soft glow, a rim of light */
    {
        juce::ColourGradient sg(Colour(0xffe9ecef), tip.x + LIGHT.x * ball * 0.45f, tip.y + LIGHT.y * ball * 0.45f, Colour(0xff16171a),
                                tip.x - LIGHT.x * ball * 1.1f, tip.y - LIGHT.y * ball * 1.1f, true);
        sg.addColour(0.35, Colour(0xff8e9298));
        sg.addColour(0.7, Colour(0xff35373b));
        g.setGradientFill(sg); g.fillEllipse(tip.x - ball, tip.y - ball, 2 * ball, 2 * ball);
        juce::Path rim; rim.addCentredArc(tip.x, tip.y, ball - 0.35f, ball - 0.35f, 0.0f, 1.9f, 3.6f, true);   /* (the lower right) */
        g.setColour(Colour(0x55c8ccd2)); g.strokePath(rim, juce::PathStrokeType(0.6f));
        auto hs = tip + LIGHT * (ball * 0.42f);
        juce::ColourGradient hg(Colour(0xf0ffffff), hs.x, hs.y, Colour(0x00ffffff), hs.x + ball * 0.5f, hs.y, true);
        g.setGradientFill(hg); g.fillEllipse(hs.x - ball * 0.5f, hs.y - ball * 0.5f, ball, ball);
        g.setColour(Colour(0xffffffff)); g.fillEllipse(hs.x - ball * 0.13f, hs.y - ball * 0.1f, ball * 0.26f, ball * 0.2f);
        g.setColour(Colour(0x90000000)); g.drawEllipse(tip.x - ball, tip.y - ball, 2 * ball, 2 * ball, 0.4f);
        /* a fingerprint's dullness on some */
        if (rv.next() < 0.4f) {
            g.setColour(Colour(0x14ffffff));
            g.fillEllipse(tip.x - ball * 0.6f + rv.bi() * ball * 0.2f, tip.y - ball * 0.2f, ball * 1.0f, ball * 0.8f);
        }
    }
}
} // namespace toggle
