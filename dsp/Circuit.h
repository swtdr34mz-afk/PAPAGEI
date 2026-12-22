/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* The circuit, not its frequency response.
 *
 *   Ladder   four pairs of transistors, a capacitor between each pair, the resonance fed back into the lowest pair. The
 *            capacitors' voltages (in units of 2 VT) follow
 *                dv1/dt = wc (T(u - k f) - T(v1)),   dvi/dt = wc (T(vi-1) - T(vi)),   T(x) = tanh x - d tanh^2 x
 *            d: the pairs never match exactly, each a little different: even harmonics that move with the cutoff. f: v4
 *            through the feedback's coupling capacitor. Solved by the trapezoidal rule, the loop without a delay, the
 *            curves by iteration: tests/engine_tests.cpp holds it against the equation solved in tiny steps.
 *            Nothing makes up for the bass that resonance takes, but a part of it in the stage behind.
 *   Amp      the amplifier's one long-tailed pair: the same curve, its offset lets a trace of the control through
 *   Coupler  a capacitor between two modules: what makes a real square's flat top lean
 *   Pink     noise with 3 dB an octave less towards the top */
#pragma once
#include "Dsp.h"

namespace pap
{
/* tanh(x) / x: 2e-5 off up to 4, saturating smoothly past it */
inline float tanhx(float x)
{
    const float a = std::fabs(x);
    if (a > 4.6f) return 1.0f / a;
    const float q = x * x;
    return (135135.0f + q * (17325.0f + q * (378.0f + q))) / (135135.0f + q * (62370.0f + q * (3150.0f + q * 28.0f)));
}
struct Ladder4 {
    float s[4] = {}, a[5] = {1, 1, 1, 1, 1}, y4 = 0.0f, fbLp = 0.0f;
    float d[5] = {0.030f, -0.022f, 0.036f, -0.015f, 0.026f};               /* (each pair's mismatch) */
    /* one step: u the input, g = tan(pi fc / rate), k the feedback, fbK the coupling capacitor's step */
    inline float run(float u, float g, float k, float fbK)
    {
        float y[5] = {}, was = 1e9f, yWas = 1e9f;
        for (int it = 0; it < 4; it++) {
            /* y4 = A y0 + B through the four stages, their curves taken as slopes; y0 = u - k (y4 - fbLp) closes the loop */
            float A = 1.0f, B = 0.0f, inv[4];
            for (int i = 0; i < 4; i++) {
                inv[i] = 1.0f / (1.0f + g * a[i + 1]);
                const float c = g * a[i] * inv[i];
                A *= c;
                B = B * c + s[i] * inv[i];
            }
            const float yo = (A * (u + k * fbLp) + B) / (1.0f + A * k);
            y[0] = u - k * (yo - fbLp);
            for (int i = 0; i < 4; i++) y[i + 1] = (s[i] + g * a[i] * y[i]) * inv[i];
            for (int i = 0; i < 5; i++) { const float t = tanhx(y[i]); a[i] = t * (1.0f - d[i] * t * y[i]); }
            if (std::fabs(y[4] - was) + std::fabs(y[0] - yWas) < 2e-4f) break;            /* (mostly after two or three) */
            was = y[4];
            yWas = y[0];
        }
        for (int i = 0; i < 4; i++) s[i] = 2.0f * y[i + 1] - s[i];
        y4 = y[4];
        fbLp += (y4 - fbLp) * fbK;
        return y4;
    }
    void flush() { for (float &v : s) v = flushDn(v); fbLp = flushDn(fbLp); }
    bool sane() const { return std::isfinite(s[0] + s[1] + s[2] + s[3] + fbLp); }
};
inline float ampPair(float x, float ctl)
{
    const float v = x + 0.035f;
    return (v * tanhx(v) - 0.0349857f + 0.006f) * ctl;
}
struct Coupler {
    float lp = 0.0f;
    inline float run(float x, float k) { lp += (x - lp) * k; return x - lp; }
    void flush() { lp = flushDn(lp); }
};
struct Pink {
    float b0 = 0, b1 = 0, b2 = 0;
    inline float run(float w)
    {
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        return (b0 + b1 + b2 + w * 0.1848f) * 0.33f;
    }
};
/* a slow wander: a new aim now and then, followed through two stages; never a step */
struct Wander {
    float aim = 0, a = 0, b = 0;
    int n = 0;
    inline float run(uint32_t &rng, float k, int every)
    {
        if (--n <= 0) { n = every / 2 + (int)((float)every * (0.5f + 0.5f * rndF(rng))); aim = rndF(rng); }
        a += (aim - a) * k;
        b += (a - b) * k;
        return b;
    }
};
} // namespace pap
