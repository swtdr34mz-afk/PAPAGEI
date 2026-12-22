/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Parts.h"
#include <cmath>

namespace parts
{
using namespace juce;
static inline float hash(int x, int y, uint32 s)
{
    uint32 h = (uint32)x * 374761393u + (uint32)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) * (1.0f / 65535.0f);
}
static inline float ss(float a, float b, float x) { const float t = jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
static inline float noise1(float x, uint32 s) { const float f = std::floor(x), t = x - f; const int i = (int)f; return hash(i, 7, s) + (hash(i + 1, 7, s) - hash(i, 7, s)) * t * t * (3.0f - 2.0f * t); }

Image knob(float d, Colour metal, float angle, uint32 seed, float scale)
{
    const float size = d * 1.6f, R = d * 0.5f;
    const int n = jmax(8, (int)std::ceil(size * scale));
    Image img(Image::ARGB, n, n, true, SoftwareImageType());
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float mid = size * 0.5f, inv = 1.0f / scale, aa = 0.75f * inv;
    const float two = MathConstants<float>::twoPi;
    const float off = (hash(1, 2, seed) - 0.5f) * 0.05f;                    /* (no pointer printed quite straight) */
    const float wear = hash(3, 4, seed), lamp = -2.35f, spin = (hash(21, 4, seed) - 0.5f) * 0.42f, spin2 = 1.12f + (hash(22, 4, seed) - 0.5f) * 0.5f, tone = 0.92f + 0.14f * hash(23, 4, seed);                     /* (the lamp: up to the left) */
    const float tr = metal.getFloatRed(), tg = metal.getFloatGreen(), tb = metal.getFloatBlue();
    const bool bright = true, pointer = true;
    const float N = 40.0f, capR = R * 0.68f, turn = angle + off;
    const float ca = std::cos(turn), sa = std::sin(turn);
    for (int py = 0; py < n; py++)
        for (int px = 0; px < n; px++) {
            const float x = ((float)px + 0.5f) * inv - mid, y = ((float)py + 0.5f) * inv - mid;
            const float r = std::sqrt(x * x + y * y), th = std::atan2(y, x);
            /* the shadow: long and soft, the knob is tall */
            float sh = 0.0f;
            {
                const float t = jlimit(0.0f, 1.0f, (x * 0.45f + y * 0.89f) / (R * 1.2f));
                const float cx = R * 0.22f * t, cy = R * 0.42f * t, q = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
                sh = 0.72f * (1.0f - ss(R * 0.82f, R * 1.22f, q));
                sh *= 1.0f - ss(size * 0.42f, size * 0.5f, jmax(std::fabs(x), std::fabs(y)));
            }
            const float loc = th - turn;                                    /* (the knob's own angle) */
            const float sc = 0.5f + 0.5f * std::cos(N * loc);
            const float edge = R * (0.978f + 0.022f * sc);
            const float cov = 1.0f - ss(edge - aa, edge + aa, r);
            float cr = 0, cg = 0, cb = 0;
            if (cov > 0.0f) {
                /* the side: black plastic, its flutes catching the lamp */
                const float face = std::cos(th - lamp), rib = std::sin(N * loc) * 0.55f;
                const float side = ss(capR, R, r);
                float v = 0.058f + 0.115f * jmax(0.0f, face * 0.9f + rib * std::sin(th - lamp)) + 0.030f * sc * (0.4f + 0.6f * jmax(0.0f, face));
                v *= 1.0f - 0.5f * side * jmax(0.0f, -face);
                v += 0.16f * ss(0.86f, 1.0f, side) * jmax(0.0f, face) * sc;                          /* (the lower rim's edge) */
                /* handled: the ribs a little shiny, dust down between them */
                const float w = noise1(loc * 5.0f + 20.0f, seed);
                v += 0.030f * wear * w * sc + 0.028f * (1.0f - sc) * noise1(loc * 9.0f + 60.0f, seed + 5u) * (0.3f + wear);
                cr = cg = cb = v;
                cb += 0.006f;
                /* the step up to the cap: a dark gap, a thin bevel in the light */
                const float gap = ss(capR * 1.10f, capR * 1.03f, r);
                cr += (0.012f - cr) * gap; cg += (0.012f - cg) * gap; cb += (0.013f - cb) * gap;
                /* the cap: spun metal - the lamp drawn out into rays across its grooves */
                const float cap = 1.0f - ss(capR - aa, capR + aa, r);
                if (cap > 0.0f) {
                    const float a = th - lamp - spin, c1 = std::fabs(std::cos(a)), c2 = std::fabs(std::cos(a - spin2)), c3 = std::fabs(std::cos(a + 0.62f));
                    const float ray = std::pow(c1, 9.0f) + 0.55f * std::pow(c2, 16.0f) + 0.35f * std::pow(c3, 26.0f);
                    const float groove = 0.5f + 0.5f * hash((int)(r * 9.0f), 11, seed), fine = noise1(th * 38.0f + 300.0f, seed + 9u);
                    float m = bright ? 0.40f + 0.44f * ray + 0.05f * (groove - 0.5f) + 0.06f * (fine - 0.5f) : 0.030f + 0.34f * ray * (0.75f + 0.5f * (fine - 0.5f)) + 0.012f * groove;
                    if (bright) m *= 0.93f + 0.07f * (1.0f - r / capR);
                    /* a thumb's trace, a hairline scratch: they turn with the knob */
                    const float ux = x * ca + y * sa, uy = -x * sa + y * ca;
                    const float tx = (hash(5, 6, seed) - 0.5f) * capR, ty = (hash(6, 7, seed) - 0.5f) * capR;
                    const float smear = std::exp(-((ux - tx) * (ux - tx) + (uy - ty) * (uy - ty) * 1.8f) / (capR * capR * 0.16f));
                    m *= tone * (1.0f - 0.26f * smear * (0.35f + wear));
                    /* the lacquer rubbed off at the rim where fingers turn it, dirt where they do not */
                    const float rim = ss(capR * 0.72f, capR * 0.96f, r), hand = noise1(loc * 2.2f + 40.0f, seed + 13u);
                    m += rim * (0.13f * wear * ss(0.55f, 0.95f, hand) - 0.16f * ss(0.60f, 0.98f, 1.0f - hand));
                    const float sa2 = hash(8, 9, seed) * two, sd = ux * std::cos(sa2) + uy * std::sin(sa2) - ty * 0.6f, sl = -ux * std::sin(sa2) + uy * std::cos(sa2);
                    if (wear > 0.30f && std::fabs(sl) < capR * 0.55f) m += 0.24f * std::exp(-sd * sd * 26.0f) * (1.0f - std::fabs(sl) / (capR * 0.55f));
                    const float sb = hash(18, 9, seed) * two, s2 = ux * std::cos(sb) + uy * std::sin(sb) + tx, l2 = -ux * std::sin(sb) + uy * std::cos(sb) - ty;
                    if (std::fabs(l2) < capR * 0.28f) m -= 0.15f * std::exp(-s2 * s2 * 30.0f) * (1.0f - std::fabs(l2) / (capR * 0.28f));
                    const float bev = ss(capR * 0.90f, capR * 0.97f, r);
                    m += bev * (bright ? 0.30f : 0.22f) * std::cos(a) + (bright ? 0.0f : 0.02f);
                    m = jlimit(0.0f, 1.0f, m);
                    /* (anodised: the colour lies in the metal, the lamp's hottest streaks stay white) */
                    const float w0 = ss(0.72f, 1.0f, m) * 0.55f, mt = m * 1.18f;
                    cr += (mt * (tr + (1.0f - tr) * w0) - cr) * cap; cg += (mt * (tg + (1.0f - tg) * w0) - cg) * cap; cb += (mt * (tb + (1.0f - tb) * w0) - cb) * cap;
                }
                if (pointer) {                                              /* the white mark: over the edge and down the side */
                    const float ux = x * ca + y * sa, uy = std::fabs(-x * sa + y * ca), hw = d * 0.042f;
                    const float in = (1.0f - ss(hw - aa, hw + aa, uy)) * ss(R * 0.60f - aa, R * 0.60f + aa, ux) * (1.0f - ss(R * 0.985f, R * 1.0f, r));
                    const float pv = (0.80f + 0.12f * jmax(0.0f, face)) * (1.0f - 0.14f * wear * noise1(ux * 2.0f + 9.0f, seed + 3u));
                    cr += (pv - cr) * in; cg += (pv * 0.995f - cg) * in; cb += (pv * 0.98f - cb) * in;
                }
            }
            const float al = cov + (1.0f - cov) * sh;
            if (al <= 0.002f) { bd.setPixelColour(px, py, Colours::transparentBlack); continue; }
            const float k = cov / al;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, cr * k), jlimit(0.0f, 1.0f, cg * k), jlimit(0.0f, 1.0f, cb * k), al));
        }
    return img;
}

void lamp(Graphics &g, Point<float> c, float r, float on)
{
    if (on > 0.01f)
        for (int i = 0; i < 9; i++) {
            const float t = (float)i / 9.0f, q = r * (1.25f + 1.9f * t);
            g.setColour(GLOW.withAlpha(0.085f * on * (1.0f - t)));
            g.fillEllipse(c.x - q, c.y - q, 2 * q, 2 * q);
        }
    const float b = r * 1.38f;                                              /* the bezel: a turned chrome ring */
    g.setGradientFill(ColourGradient(Colour(0xffc9ccce), c.x - b, c.y - b, Colour(0xff26282a), c.x + b * 0.7f, c.y + b, false));
    g.fillEllipse(c.x - b, c.y - b, 2 * b, 2 * b);
    g.setColour(Colour(0xff0a0504));
    g.fillEllipse(c.x - r * 1.08f, c.y - r * 1.08f, 2.16f * r, 2.16f * r);
    ColourGradient l(Colour(0xff4a1a10).interpolatedWith(Colour(0xfffff0d8), on), c.x, c.y, Colour(0xff1d0906).interpolatedWith(GLOW, on), c.x + r, c.y, true);
    l.addColour(0.5, Colour(0xff34110a).interpolatedWith(GLOW.interpolatedWith(Colours::white, 0.35f), on));
    g.setGradientFill(l);
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colours::white.withAlpha(0.28f + 0.25f * on));
    g.fillEllipse(c.x - r * 0.55f, c.y - r * 0.62f, r * 0.55f, r * 0.38f);
}

Image coat(int w, int h, float scale, Colour base, float lx, float ly, float lr, uint32 seed)
{
    const int W = (int)std::ceil((float)w * scale), H = (int)std::ceil((float)h * scale);
    Image img(Image::RGB, W, H, false, SoftwareImageType());
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float br = base.getFloatRed(), bg = base.getFloatGreen(), bb = base.getFloatBlue(), inv = 1.0f / scale;
    for (int py = 0; py < H; py++)
        for (int px = 0; px < W; px++) {
            const float x = (float)px * inv, y = (float)py * inv;
            const float dx = (x - lx) / lr, dy = (y - ly) / (lr * 0.72f), q = 1.0f / (1.0f + 2.6f * (dx * dx + dy * dy));
            /* the grain: little bumps, their lamp side lit, the other dark - part of the lacquer, not a dusting on it */
            const int gx = (int)(x * 1.7f), gy = (int)(y * 1.7f);
            const float g0 = hash(gx, gy, seed), g1 = hash(gx + 1, gy + 1, seed), bump = g0 - g1;
            const float slow = hash((int)(x / 7.0f), (int)(y / 7.0f), seed + 1u) - 0.5f;
            const float v = 0.78f + 1.35f * q + bump * (0.10f + 0.42f * q) + slow * 0.02f;
            const float t = 1.0f - 0.20f * (y / (float)h);
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, br * v * t), jlimit(0.0f, 1.0f, bg * v * t), jlimit(0.0f, 1.0f, bb * v * t), 1.0f));
        }
    return img;
}

} // namespace parts
