/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Parts.h"
#include <cmath>
#include <vector>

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
    g.setColour(Colour(0xff050607));
    g.fillEllipse(c.x - r * 1.08f, c.y - r * 1.08f, 2.16f * r, 2.16f * r);
    ColourGradient l(GLOW.withMultipliedBrightness(0.26f).withMultipliedSaturation(0.8f).interpolatedWith(GLOW.interpolatedWith(Colours::white, 0.8f), on), c.x, c.y, GLOW.withMultipliedBrightness(0.10f).interpolatedWith(GLOW, on), c.x + r, c.y, true);
    l.addColour(0.5, GLOW.withMultipliedBrightness(0.18f).interpolatedWith(GLOW.interpolatedWith(Colours::white, 0.35f), on));
    g.setGradientFill(l);
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colours::white.withAlpha(0.28f + 0.25f * on));
    g.fillEllipse(c.x - r * 0.55f, c.y - r * 0.62f, r * 0.55f, r * 0.38f);
}

Colour glowAt(double seconds)
{
    static const uint32 way[3][5] = {{0xff2cf5c0, 0xff25c4f4, 0xff5a86ff, 0xffb14dff, 0xffff2e88},
                                     {0xffff2e88, 0xffff3f6a, 0xffff5a4c, 0xffff7e38, 0xffffa22e},
                                     {0xffffa22e, 0xfff0c832, 0xffc2e648, 0xff78f080, 0xff2cf5c0}};
    constexpr double third = GLOW_ROUND / 3.0, hold = 3.4;
    /* (fifteen steps a second are plenty for a drift this slow; while a colour is held nothing is painted at all) */
    double t = std::floor(seconds * 15.0) / 15.0;
    t -= GLOW_ROUND * std::floor(t / GLOW_ROUND);
    const int leg = jlimit(0, 2, (int)(t / third));
    double x = jlimit(0.0, 1.0, (t - leg * third - hold) / (third - hold));
    x = x * x * (3.0 - 2.0 * x) * 4.0;
    const int i = jmin(3, (int)x);
    return Colour(way[leg][i]).interpolatedWith(Colour(way[leg][i + 1]), (float)(x - i));
}

/* ------------------------------------------------------------------- the emblem --- */
namespace
{
typedef Point<float> Pt;
/* corners used more than once */
const Pt cA(38, 14), cB(54, 4), cC(70, 7), cD(80, 17), bE(92, 20), bF(102, 32), bG(106, 50), bH(100, 73), bI(92, 57), bJ(83, 46), mL(91, 61), mM(86, 71), mN(76, 66),
    oO(76, 80), oP(85, 106), oQ(84, 142), oR(74, 178), oS(60, 206), nT(27, 32), nU(19, 58), nV(13, 92), nW(11, 132), k1(40, 53), k2(60, 63), wA(25, 86), wB(51, 97), wC(59, 132),
    wD(52, 178), w1(36, 120), f0(14, 162), f1(27, 158), f2(41, 152), g0(21, 234), g1(35, 246), g2(48, 220), bh(89, 31), bi(95, 45), s1(52, 28), s2(61, 18), s3(73, 24), s4(65, 37);
struct Face { std::vector<Pt> v; float tone; };
const std::vector<Face> &faces()
{
    static const std::vector<Face> f = {
        /* the tail first: it hangs behind */
        {{g0, g1, {38, 374}, {27, 338}}, 0.20f}, {{{58, 208}, {46, 212}, {46, 330}, {57, 300}}, 0.17f}, {{g1, g2, {46, 346}, {38, 374}}, 0.34f},
        /* breast and belly */
        {{k2, mN, oO}, 0.26f}, {{k2, oO, wB}, 0.30f}, {{oO, oP, wB}, 0.36f}, {{oP, oQ, wC, wB}, 0.30f}, {{oQ, oR, wD, wC}, 0.23f}, {{oR, oS, wD}, 0.17f}, {{wD, oS, {48, 220}}, 0.13f},
        /* the neck */
        {{nT, k1, nU}, 0.38f}, {{nU, k1, wA}, 0.31f}, {{nU, wA, nV}, 0.36f}, {{k1, k2, wB, wA}, 0.34f},
        /* the wing: two rows of coverts, then the long feathers */
        {{wA, wB, w1}, 0.52f}, {{nV, wA, w1, nW}, 0.42f}, {{wB, wC, f2, w1}, 0.44f}, {{nW, w1, f2, f1, f0}, 0.33f},
        {{f0, f1, g1, g0}, 0.27f}, {{f1, f2, g2, g1}, 0.38f}, {{f2, wC, wD, g2}, 0.30f},
        /* the head */
        {{cA, cB, s2, s1}, 0.66f}, {{cB, cC, s2}, 0.80f}, {{cC, cD, s3, s2}, 0.62f}, {{nT, cA, s1}, 0.52f}, {{nT, s1, k1}, 0.42f},
        {{s1, s4, k1}, 0.64f}, {{s4, k2, k1}, 0.55f}, {{s3, cD, bJ, s4}, 0.72f}, {{s4, bJ, mN, k2}, 0.60f},                      /* (the ara's bare cheek: lighter) */
        /* the beak: the lower one behind, then the great hook */
        {{bJ, mL, mM, mN}, 0.12f}, {{cD, bE, bh}, 0.30f}, {{bE, bF, bh}, 0.42f}, {{bF, bG, bi, bh}, 0.26f}, {{bG, bH, bI, bi}, 0.17f}, {{cD, bh, bJ}, 0.20f}, {{bh, bi, bI, bJ}, 0.13f}};
    return f;
}
Path poly(const Face &f)
{
    Path p;
    bool first = true;
    for (auto &q : f.v) { first ? p.startNewSubPath(q) : p.lineTo(q); first = false; }
    p.closeSubPath();
    return p;
}
} // namespace
const Point<float> EYE(62.5f, 27.0f);

void headSteel(Graphics &g, AffineTransform t)
{
    Graphics::ScopedSaveState keep(g);
    g.addTransform(t);
    /* it stands a little off the panel */
    Path all;
    for (auto &f : faces()) all.addPath(poly(f));
    for (int i = 5; i >= 1; i--) { g.setColour(Colours::black.withAlpha(0.13f)); g.fillPath(all, AffineTransform::translation(0.75f * (float)i, 1.0f * (float)i)); }
    int n = 0;
    for (auto &f : faces()) {
        auto p = poly(f);
        auto b = p.getBounds();
        const float k = f.tone, h = hash(n++, 3, 91u) - 0.5f;
        auto steel = [](float v) { v = jlimit(0.02f, 1.0f, v); return Colour::fromFloatRGBA(v * 0.95f, v * 0.985f, v, 1.0f); };
        /* each plate folded its own way: the lamp runs across it */
        ColourGradient c(steel(k * 1.16f + 0.05f), b.getX() + b.getWidth() * (0.15f + 0.3f * h), b.getY(), steel(k * 0.62f), b.getRight(), b.getBottom(), false);
        c.addColour(0.42 + 0.2 * h, steel(k * 0.92f));
        g.setGradientFill(c);
        g.fillPath(p);
        {   /* brushed, each in its own direction */
            Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(p);
            Random q(500 + n);
            const float a = q.nextFloat() * 3.1f, ca = std::cos(a), sa = std::sin(a);
            const auto m = b.getCentre();
            for (int i = 0; i < 26; i++) {
                const float o = (q.nextFloat() - 0.5f) * 50.0f, l = 6.0f + 26.0f * q.nextFloat(), e = (q.nextFloat() - 0.5f) * 30.0f;
                g.setColour((q.nextBool() ? Colours::white : Colours::black).withAlpha(0.03f + 0.05f * q.nextFloat()));
                g.drawLine(m.x - sa * o + ca * (e - l), m.y + ca * o + sa * (e - l), m.x - sa * o + ca * (e + l), m.y + ca * o + sa * (e + l), 0.35f);
            }
        }
        /* its edges: bright towards the lamp, dark away from it */
        const auto &pt = f.v;
        for (size_t i = 0; i < pt.size(); i++) {
            const auto u = pt[i], v = pt[(i + 1) % pt.size()], m = b.getCentre() - (u + v) * 0.5f;
            const float to = (m.x * 0.55f + m.y * 0.83f) / jmax(1.0f, m.getDistanceFromOrigin());
            const auto in = m / jmax(1.0f, m.getDistanceFromOrigin()) * 0.45f;
            g.setColour(to > 0 ? Colours::white.withAlpha(0.10f + 0.38f * to * k) : Colours::black.withAlpha(0.35f));
            g.drawLine(Line<float>(u + in, v + in), 0.55f);
        }
        g.setColour(Colour(0xff030404));
        g.strokePath(p, PathStrokeType(0.75f, PathStrokeType::mitered));
    }
    /* the fine lines an ara has across its cheek */
    g.setColour(Colours::black.withAlpha(0.5f));
    for (int i = 0; i < 3; i++) g.drawLine(55.0f + 1.5f * (float)i, 42.5f + 5.0f * (float)i, 74.0f - 1.5f * (float)i, 43.5f + 5.4f * (float)i, 0.7f);
    /* the socket: a hole with a machined ring */
    Path eye;
    eye.startNewSubPath(s1);
    for (auto q : {s2, s3, s4}) eye.lineTo(q);
    eye.closeSubPath();
    g.setGradientFill(ColourGradient(Colour(0xff010202), 0, 18, Colour(0xff1a1d1f), 0, 38, false));
    g.fillPath(eye);
    g.setGradientFill(ColourGradient(Colour(0xffd5d9db), EYE.x - 5, EYE.y - 5, Colour(0xff1c1e20), EYE.x + 4, EYE.y + 5, false));
    g.fillEllipse(EYE.x - 5.6f, EYE.y - 5.6f, 11.2f, 11.2f);
    g.setColour(Colour(0xff050607));
    g.fillEllipse(EYE.x - 4.4f, EYE.y - 4.4f, 8.8f, 8.8f);
    /* the perch: a steel rod through the panel, two claws round it */
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(47.0f, 206.0f, 57.0f, 7.0f, 2.5f);
    g.setGradientFill(ColourGradient(Colour(0xffb9bfc2), 0, 199, Colour(0xff25282a), 0, 206.5f, false));
    g.fillRoundedRectangle(46.0f, 199.5f, 57.0f, 7.0f, 2.5f);
    for (float x : {58.0f, 65.0f, 73.0f, 80.0f}) {
        Path c;
        c.startNewSubPath(x - 2.4f, 196.5f);
        c.lineTo(x + 2.4f, 196.0f);
        c.lineTo(x + 2.8f, 204.0f);
        c.lineTo(x + 0.6f, 211.5f);
        c.lineTo(x - 2.2f, 204.0f);
        c.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff5a6063), x - 2, 196, Colour(0xff131516), x + 2, 210, false));
        g.fillPath(c);
        g.setColour(Colour(0xff030404));
        g.strokePath(c, PathStrokeType(0.7f));
    }
}
void headLight(Graphics &g, AffineTransform t, float on)
{
    Graphics::ScopedSaveState keep(g);
    g.addTransform(t);
    /* light behind the plates: it shows in a few of the seams */
    Path s;
    auto run = [&s](std::initializer_list<Pt> v) { bool first = true; for (auto &q : v) { first ? s.startNewSubPath(q) : s.lineTo(q); first = false; } };
    run({s4, k2, wB, wC, wD});
    run({k2, k1, wA, nV});
    run({w1, f2, g2, {46, 346}});
    run({f1, g1, {38, 374}});
    run({bJ, bI});
    const float a = 0.30f + 0.70f * on;
    for (int i = 5; i >= 1; i--) { g.setColour(GLOW.withAlpha(0.055f * a)); g.strokePath(s, PathStrokeType(0.9f + 1.5f * (float)i, PathStrokeType::curved, PathStrokeType::rounded)); }
    g.setColour(GLOW.withAlpha(0.35f + 0.6f * on));
    g.strokePath(s, PathStrokeType(0.9f, PathStrokeType::mitered, PathStrokeType::rounded));
    /* the eye: a lens, a ring in it, the lamp behind */
    for (int i = 0; i < 9; i++) { const float q = 4.4f + 1.15f * (float)i; g.setColour(GLOW.withAlpha(0.060f * a * (1.0f - (float)i / 9.0f))); g.fillEllipse(EYE.x - q, EYE.y - q, 2 * q, 2 * q); }
    ColourGradient l(GLOW.interpolatedWith(Colours::white, 0.25f + 0.65f * on).withMultipliedBrightness(0.55f + 0.45f * on), EYE.x, EYE.y, GLOW.withMultipliedBrightness(0.16f + 0.45f * on), EYE.x + 4.1f, EYE.y, true);
    l.addColour(0.45, GLOW.withMultipliedBrightness(0.42f + 0.58f * on));
    g.setGradientFill(l);
    g.fillEllipse(EYE.x - 4.1f, EYE.y - 4.1f, 8.2f, 8.2f);
    g.setColour(Colours::black.withAlpha(0.55f - 0.25f * on));
    g.drawEllipse(EYE.x - 2.4f, EYE.y - 2.4f, 4.8f, 4.8f, 0.7f);
    g.setColour(Colours::white.withAlpha(0.55f));
    g.fillEllipse(EYE.x - 2.7f, EYE.y - 3.0f, 2.0f, 1.3f);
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
