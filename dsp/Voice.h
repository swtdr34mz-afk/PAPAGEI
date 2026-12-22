/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* The voice's parts (from AR5CH, there from PROBLEM 6): the band-limited oscillator, the four saturating stages of the
 * filter solved without a delay, eased controls, the output stage that guards ears and speakers. */
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Dsp.h"

namespace pap
{
/* the oscillators' tables: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once
 * (the band-limited step) and its residual once more (the ramp's), at 1024 points a sample. Made once, shared */
inline const float *blepTablesMake()
{
    static const std::vector<float> t = [] {
        const int H = BL_H, OSN = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) { term *= (x / (2 * k)) * (x / (2 * k)); s += term; }
            return s;
        };
        std::vector<double> h((size_t)N), B((size_t)N), Q((size_t)N);
        for (int i = 0; i < N; i++) {
            const double x = -H + (double)i / OSN, r = x / H, w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            h[(size_t)i] = fc * (x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x)) * w;
        }
        double acc = 0;
        for (int i = 1; i < N; i++) B[(size_t)i] = (acc += 0.5 * (h[(size_t)i - 1] + h[(size_t)i]) / OSN);
        const double total = B[(size_t)(2 * H * OSN)];
        for (auto &b : B) b /= total;
        acc = 0;
        for (int i = 1; i < N; i++) {
            const double x0 = -H + (double)(i - 1) / OSN, x1 = -H + (double)i / OSN;
            double e0 = B[(size_t)i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[(size_t)i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0) e0 = B[(size_t)i - 1];
            Q[(size_t)i] = (acc += 0.5 * (e0 + e1) / OSN);
        }
        const double drift = Q[(size_t)(2 * H * OSN)];
        std::vector<float> out((size_t)(2 * N));
        for (int i = 0; i < N; i++) {
            out[(size_t)i] = (float)B[(size_t)i];
            out[(size_t)(N + i)] = (float)(Q[(size_t)i] - drift * std::min(1.0, (double)i / (2 * H * OSN)));
        }
        out[(size_t)N - 1] = 1.0f;
        out[(size_t)(2 * N) - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

inline float kOf(float tau, float sr) { return 1.0f - std::exp(-1.0f / (std::max(1e-5f, tau) * sr)); }
inline float tanR(float w)                       /* (good up to the top of the cutoff's range) */
{
    const float w2 = w * w;
    return w * (135135.0f + w2 * (-17325.0f + w2 * 378.0f)) / (135135.0f + w2 * (-62370.0f + w2 * (3150.0f - w2 * 28.0f)));
}

/* ------------------------------------------------------------- the oscillators --- */
/* TRIANGLE (shape 0) - SAW (0.5) - PULSE (1), crossfaded, the pulse's DC taken out */
struct Wave {
    float wt = 0, ws = 1, wp = 0, pw = 0.5f, dc = 0;
    void set(float shape, float width)
    {
        shape = clampf(shape, 0.0f, 1.0f);
        pw = clampf(width, 0.004f, 0.996f);
        if (shape < 0.5f) { ws = shape * 2.0f; wt = 1.0f - ws; wp = 0.0f; }
        else { wp = (shape - 0.5f) * 2.0f; ws = 1.0f - wp; wt = 0.0f; }
        dc = wp * (2.0f * pw - 1.0f);
    }
    inline float at(float ph) const
    {
        float y = ws * (2.0f * ph - 1.0f) - dc;
        if (wt > 0.0f) y += wt * (1.0f - 4.0f * std::fabs(ph - 0.5f));
        if (wp > 0.0f) y += ph < pw ? wp : -wp;
        return y;
    }
};
struct Osc {
    float ph = 0.0f;
    BlRing r{};
    inline float slope(const Wave &w, float p, float inc) const { return w.wt * (p < 0.5f ? 4.0f : -4.0f) * inc; }
    /* reset >= 0: hard sync, that many samples ago. wrapped (wd: how long ago): the phase came round */
    inline float tick(const float *tab, const Wave &w, float inc, float reset, bool &wrapped, float &wd)
    {
        const float old = ph;
        float p = old + inc;
        wrapped = false;
        if (reset >= 0.0f) {
            float pr = old + inc * (1.0f - reset);
            if (pr >= 1.0f) pr -= 1.0f;
            r.add(tab, w.at(0.0f) - w.at(pr), reset, 0);
            if (w.wt > 0.0f) r.add(tab, slope(w, 0.0f, inc) - slope(w, pr, inc), reset, 1);
            p = inc * reset;
            wrapped = true;
            wd = reset;
        } else if (p >= 1.0f) {
            p -= 1.0f;
            wrapped = true;
            wd = minf(p / inc, 0.999f);
            if (w.wp > 0.0f && old < w.pw)                             /* (a very wide pulse: falls and rises in one sample) */
                r.add(tab, -2.0f * w.wp, minf((p + 1.0f - w.pw) / inc, 0.999f), 0);
            r.add(tab, 2.0f * w.wp - 2.0f * w.ws, wd, 0);
            if (w.wt > 0.0f) r.add(tab, 8.0f * w.wt * inc, wd, 1);
            if (w.wp > 0.0f && p >= w.pw) r.add(tab, -2.0f * w.wp, minf((p - w.pw) / inc, 0.999f), 0);
        } else {
            if (w.wp > 0.0f && old < w.pw && p >= w.pw) r.add(tab, -2.0f * w.wp, minf((p - w.pw) / inc, 0.999f), 0);
            if (w.wt > 0.0f && old < 0.5f && p >= 0.5f) r.add(tab, -8.0f * w.wt * inc, minf((p - 0.5f) / inc, 0.999f), 1);
        }
        ph = p;
        return r.out(w.at(p));
    }
};

/* ------------------------------------------------------------------ the filters --- */
/* a stage's curve: L tanh(x / L) */
inline float stage(float x)
{
    const float L = 1.2f, t = x * (1.0f / L);
    if (t > 3.0f) return L;
    if (t < -3.0f) return -L;
    const float t2 = t * t;
    return L * t * (27.0f + t2) / (27.0f + 9.0f * t2);
}
/* the mixer runs hot into the filter, a little lopsided (even harmonics): one oscillator already leans on it, two and
 * the sub press into each other as in one circuit - denser and rounder, not louder */
inline float hot(float in)
{
    const float h = in * 2.3f;
    return 0.92f * softT((h + 0.10f * h * h) * (1.0f / 1.5f));
}
struct Ladder {
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    inline float run(float x, float G, float ig, float G4, float k)
    {
        const float drv = 1.4f, G2 = G * G;
        const float S = (G2 * G * s1 + G2 * s2 + G * s3 + s4) * ig;
        float u = sat((x - k * S) * G4 * drv) * (1.0f / drv);
        float rs = stage(u - s1) * G, y1 = rs + s1;
        s1 = y1 + rs;
        rs = stage(y1 - s2) * G;
        const float y2 = rs + s2;
        s2 = y2 + rs;
        rs = stage(y2 - s3) * G;
        const float y3 = rs + s3;
        s3 = y3 + rs;
        rs = stage(y3 - s4) * G;
        const float y4 = rs + s4;
        s4 = y4 + rs;
        return y4;
    }
    void flush() { s1 = flushDn(s1); s2 = flushDn(s2); s3 = flushDn(s3); s4 = flushDn(s4); }
};

/* a value following its target in two stages: an S-curve, no zipper */
struct Glide2 {
    float a = 0.0f, b = 0.0f;
    bool init = false;
    inline float run(float t, float k) { a += (t - a) * k; b += (a - b) * k; return b; }
    void to(float t) { if (!init) { a = b = t; init = true; } }
};

/* the output stage: a little weight under 120 Hz, a guard against shrill highs, a limiter that rides the gain
 * (never past -3 dBFS) */
struct Out {
    float sr = 0, warmK = 0, hfK = 0, limK = 0, limA = 0, warm[2] = {}, lp[2][3] = {}, hfE = 0, g = 1, dx[2] = {}, dy[2] = {};
    void prepare(float s)
    {
        *this = Out();
        sr = s;
        warmK = 1.0f - std::exp(-2.0f * PI * 120.0f / s);
        hfK = 1.0f - std::exp(-2.0f * PI * 6000.0f / s);
        limK = 1.0f - std::exp(-1.0f / (0.15f * s));
        limA = 1.0f - std::exp(-1.0f / (0.0008f * s));
    }
    static inline float knee(float x, float t, float c)
    {
        const float a = std::fabs(x);
        if (a <= t) return x;
        const float r = c - t, y = t + r * softT((a - t) / r);
        return x < 0.0f ? -y : y;
    }
    inline bool run(float &l, float &r)
    {
        if (!std::isfinite(l) || !std::isfinite(r)) { const float s = sr; prepare(s); l = r = 0.0f; return false; }
        float x[2] = {l, r}, lo[2];
        for (int c = 0; c < 2; c++) {
            const float y = x[c] - dx[c] + 0.9995f * dy[c];             /* (no DC) */
            dx[c] = x[c];
            dy[c] = flushDn(y);
            warm[c] = flushDn(warm[c] + (y - warm[c]) * warmK);
            x[c] = lo[c] = knee(y + 0.22f * warm[c], 0.9f, 1.3f);
            for (float &z : lp[c]) { z = flushDn(z + (lo[c] - z) * hfK); lo[c] = z; }
        }
        const float hl = x[0] - lo[0], hr = x[1] - lo[1], a = maxf(std::fabs(hl), std::fabs(hr));
        hfE = a > hfE ? hfE + (a - hfE) * 0.02f : flushDn(hfE * 0.9995f);
        const float cut = clampf((hfE - 0.25f) * 2.5f, 0.0f, 0.85f);
        x[0] -= cut * hl;
        x[1] -= cut * hr;
        const float pk = maxf(std::fabs(x[0]), std::fabs(x[1])), want = pk > 0.62f ? 0.62f / pk : 1.0f;
        g += (want - g) * (want < g ? limA : limK);
        l = knee(x[0] * g, 0.67f, 0.707f);
        r = knee(x[1] * g, 0.67f, 0.707f);
        return true;
    }
};
} // namespace pap
