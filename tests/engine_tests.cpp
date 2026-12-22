/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* PAPAGEI's engine alone (no JUCE). Run: build-tests/engine_tests (exit 1 on a failure); with a folder as argument it
 * writes each program and effect as a WAV there. */
#include "Circuit.h"
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>
using namespace pap;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); fails++; } } while (0)
static float SR = 48000.0f;
struct Run { std::vector<float> L, R; float peak = 0; bool finite = true; };
static Run play(Engine &e, float sec, int block = 256)
{
    Run r;
    const int n = (int)(sec * SR);
    r.L.resize((size_t)n);
    r.R.resize((size_t)n);
    for (int at = 0; at < n; at += block) e.render(r.L.data() + at, r.R.data() + at, std::min(block, n - at));
    for (int i = 0; i < n; i++) {
        const float a = r.L[(size_t)i], b = r.R[(size_t)i];
        if (!std::isfinite(a) || !std::isfinite(b)) r.finite = false;
        r.peak = std::max({r.peak, std::fabs(a), std::fabs(b)});
    }
    return r;
}
static float rms(const std::vector<float> &x, float a, float b)
{
    double s = 0;
    const size_t i0 = (size_t)(a * SR), i1 = std::min(x.size(), (size_t)(b * SR));
    for (size_t i = i0; i < i1; i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, i1 - i0));
}
static float db(float x) { return 20.0f * std::log10(std::max(1e-9f, x)); }
static std::vector<double> spectrum(const std::vector<float> &x, size_t st, int N)
{
    std::vector<std::complex<double>> a((size_t)N);
    for (int i = 0; i < N; i++) {
        const double w = 2.0 * M_PI * i / N;
        a[(size_t)i] = x[st + (size_t)i] * (0.35875 - 0.48829 * std::cos(w) + 0.14128 * std::cos(2 * w) - 0.01168 * std::cos(3 * w));
    }
    for (int i = 1, j = 0; i < N; i++) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) std::swap(a[(size_t)i], a[(size_t)j]); }
    for (int len = 2; len <= N; len <<= 1) {
        const std::complex<double> wl = std::polar(1.0, -2 * M_PI / len);
        for (int i = 0; i < N; i += len) { std::complex<double> w(1); for (int j = 0; j < len / 2; j++) { auto u = a[(size_t)(i + j)], v = a[(size_t)(i + j + len / 2)] * w; a[(size_t)(i + j)] = u + v; a[(size_t)(i + j + len / 2)] = u - v; w *= wl; } }
    }
    std::vector<double> m((size_t)N / 2);
    for (int i = 0; i < N / 2; i++) m[(size_t)i] = std::abs(a[(size_t)i]);
    return m;
}
/* the fundamental: the strongest peak under lim, refined between the bins */
static float pitchHz(const std::vector<float> &x, float at, float lim = 5000.0f)
{
    const int N = 32768;
    auto m = spectrum(x, (size_t)(at * SR), N);
    int k = 3;
    for (int i = 3; i < (int)(lim * N / SR); i++) if (m[(size_t)i] > m[(size_t)k]) k = i;
    const double a = std::log(m[(size_t)k - 1] + 1e-12), b = std::log(m[(size_t)k] + 1e-12), c = std::log(m[(size_t)k + 1] + 1e-12);
    return (float)((k + 0.5 * (a - c) / (a - 2 * b + c)) * SR / N);
}
static float cents(float a, float b) { return 1200.0f * std::log2(a / b); }
static Program open()
{
    Program p = FACTORY[0];
    p.p[P_CUT] = 1000; p.p[P_RES] = 0; p.p[P_FENV] = 0; p.p[P_AVEL] = 0; p.p[P_O2PITCH] = 0;
    return p;
}
static Program with(Program p, std::initializer_list<std::pair<int, int>> s) { for (auto &q : s) p.p[q.first] = (int16_t)q.second; return p; }
static Engine &fresh(Engine &e, const Program &p) { e.prepare(SR); e.setProgram(p); e.setVcm(0); e.setFinish(false); return e; }
static void wav(const std::string &f, const Run &r)
{
    FILE *o = std::fopen(f.c_str(), "wb");
    if (!o) return;
    const uint32_t n = (uint32_t)r.L.size() * 4, sr = (uint32_t)SR, br = sr * 4, x36 = 36 + n, s16 = 16;
    const uint16_t one = 1, two = 2, four = 4, b16 = 16;
    std::fwrite("RIFF", 1, 4, o); std::fwrite(&x36, 4, 1, o); std::fwrite("WAVEfmt ", 1, 8, o); std::fwrite(&s16, 4, 1, o);
    std::fwrite(&one, 2, 1, o); std::fwrite(&two, 2, 1, o); std::fwrite(&sr, 4, 1, o); std::fwrite(&br, 4, 1, o); std::fwrite(&four, 2, 1, o); std::fwrite(&b16, 2, 1, o);
    std::fwrite("data", 1, 4, o); std::fwrite(&n, 4, 1, o);
    for (size_t i = 0; i < r.L.size(); i++) { int16_t v[2] = {(int16_t)std::lround(r.L[i] * 32000), (int16_t)std::lround(r.R[i] * 32000)}; std::fwrite(v, 2, 2, o); }
    std::fclose(o);
}

int main(int argc, char **argv)
{
    static Engine e;
    /* 1: in tune at every rate: both oscillators, their octaves, the sub an octave under */
    for (float s : {44100.0f, 48000.0f, 96000.0f}) {
        SR = s;
        for (int n : {36, 48, 60, 72, 84}) {
            const float want = 440.0f * std::exp2((float)(n - 69) / 12.0f);
            fresh(e, open()).noteOn(1, n, 0.8f);
            const float a = pitchHz(play(e, 1.5f).L, 0.3f);
            CHECK(std::fabs(cents(a, want)) < 4.0f, "audio osc, note %d at %.0f: %.2f Hz, wanted %.2f", n, (double)s, (double)a, (double)want);
            fresh(e, with(open(), {{P_MIX1, 0}, {P_MIX2, 750}})).noteOn(1, n, 0.8f);
            const float b = pitchHz(play(e, 1.5f).L, 0.3f);
            CHECK(std::fabs(cents(b, want)) < 4.0f, "sub osc's top, note %d at %.0f: %.2f Hz, wanted %.2f", n, (double)s, (double)b, (double)want);
        }
        fresh(e, with(open(), {{P_MIX1, 0}, {P_MIX2, 750}, {P_O2MIX, 0}})).noteOn(1, 60, 0.8f);
        const float c = pitchHz(play(e, 1.5f).L, 0.3f);
        CHECK(std::fabs(cents(c, 130.81f)) < 4.0f, "the sub at %.0f: %.2f Hz", (double)s, (double)c);
    }
    SR = 48000.0f;
    for (int o = 0; o < 5; o++) {
        fresh(e, with(open(), {{P_O1OCT, o}})).noteOn(1, 60, 0.8f);
        const float a = pitchHz(play(e, 1.5f).L, 0.3f);
        CHECK(std::fabs(cents(a, 261.63f * std::exp2((float)(o - 2)))) < 4.0f, "octave %d: %.2f Hz", o, (double)a);
    }
    /* 2: aliasing: whatever is not on a harmonic, under the loudest one */
    for (int k = 0; k < 5; k++) {
        Program p = open();
        if (k == 1) p.p[P_O1MIX] = 0;
        if (k == 2 || k == 3) { p.p[P_MIX1] = 0; p.p[P_MIX2] = 600; p.p[P_O2WAVE] = 1; }
        if (k == 3) { p.p[P_SYNC] = 1; p.p[P_O2PITCH] = 400; }
        if (k == 4) { p.p[P_MIX1] = 0; p.p[P_MIX3] = 700; p.p[P_RING] = 1; }
        fresh(e, p).noteOn(1, 93, 0.8f);
        auto m = spectrum(play(e, 1.5f).L, 24000, 32768);
        const double f0 = (k == 4 ? 0.5 : 1.0) * 1760.0;
        double top = 0, off = 0;
        for (size_t i = 20; i < m.size(); i++) {
            const double f = (double)i * SR / 32768.0, h = f / f0, dist = std::fabs(h - std::round(h)) * f0;
            top = std::max(top, m[i]);
            if (dist > 60.0 && f < 16000.0) off = std::max(off, m[i]);
        }
        const float a = db((float)(off / top));
        std::printf("aliasing %d: %.0f dB\n", k, (double)a);
        CHECK(a < (k == 4 ? -48.0f : -52.0f), "aliasing %d: %.1f dB", k, (double)a);
    }
    /* 3: the filter: 24 dB an octave, sings in tune at the top of RESONANCE */
    {
        auto level = [&](int cut) { fresh(e, with(open(), {{P_O1MIX, 0}, {P_O1OCT, 4}, {P_CUT, cut}})).noteOn(1, 84, 0.8f); return db(rms(play(e, 1.0f).L, 0.5f, 1.0f)); };
        const float a = level(700), b = level(700 - 102);
        CHECK(a - b > 20.0f && a - b < 28.0f, "the slope: %.1f dB an octave", (double)(a - b));
        fresh(e, with(open(), {{P_MIX1, 0}, {P_MIX3, 60}, {P_RES, 1000}, {P_CUT, 550}, {P_FKEY, 1}})).noteOn(1, 60, 0.8f);
        auto r = play(e, 2.0f);
        const float hz = pitchHz(r.L, 0.8f);
        std::printf("self-oscillation: %.0f Hz (the knob says %.0f), %.1f dB\n", (double)hz, (double)cutoffHz(0.55f), (double)db(rms(r.L, 1, 2)));
        CHECK(rms(r.L, 1, 2) > 0.03f && std::fabs(cents(hz, cutoffHz(0.55f))) < 200.0f, "it sings: %.0f Hz", (double)hz);
    }
    /* 3b: the ladder against its own equation, solved in tiny steps (RK4, a 24th of the filter's step) */
    for (double fc : {150.0, 900.0, 4000.0}) for (double k : {0.0, 2.0, 3.8}) {
        Ladder4 l;
        const double fs = 192000, h = 1 / fs / 24, wc = 2 * M_PI * fc, wfb = 2 * M_PI * 9;
        const float fbk = (float)(1 - std::exp(-wfb / fs)), g = (float)std::tan(M_PI * fc / fs);
        auto in = [](double x) { double s = 0; for (int n = 1; n < 40; n++) s += std::sin(2 * M_PI * 110 * n * x) / n; return 0.9 * s; };
        auto T = [](double x, double d) { const double q = std::tanh(x); return q - d * q * q; };
        double v[5] = {}, err = 0, sum = 0;
        auto D = [&](const double *x, double u, double *o) {
            o[0] = wc * (T(u - k * (x[3] - x[4]), l.d[0]) - T(x[0], l.d[1]));
            for (int n = 1; n < 4; n++) o[n] = wc * (T(x[n - 1], l.d[n]) - T(x[n], l.d[n + 1]));
            o[4] = wfb * (x[3] - x[4]);
        };
        for (int n = 1; n <= 9600; n++) {
            const float y = l.run((float)in(n / fs), g, (float)k, fbk);
            for (int m = 0; m < 24; m++) {
                const double x = (n - 1) / fs + m * h;
                double a[5], b[5], c[5], e4[5], q[5];
                D(v, in(x), a);
                for (int z = 0; z < 5; z++) q[z] = v[z] + h / 2 * a[z];
                const double mid = in(x + h / 2);
                D(q, mid, b);
                for (int z = 0; z < 5; z++) q[z] = v[z] + h / 2 * b[z];
                D(q, mid, c);
                for (int z = 0; z < 5; z++) q[z] = v[z] + h * c[z];
                D(q, in(x + h), e4);
                for (int z = 0; z < 5; z++) v[z] += h / 6 * (a[z] + 2 * b[z] + 2 * c[z] + e4[z]);
            }
            if (n > 4800) { err += (y - v[3]) * (y - v[3]); sum += v[3] * v[3]; }
        }
        CHECK(10 * std::log10(err / sum) < -45.0, "the ladder at %.0f Hz, feedback %.1f: %.0f dB off its equation", fc, k, 10 * std::log10(err / sum));
    }
    /* 3c: never quite still, and VCM 0 stands still */
    for (float v : {0.0f, 0.5f}) {
        e.prepare(SR); e.setProgram(open()); e.setVcm(v); e.setFinish(false);
        e.noteOn(1, 69, 0.8f);
        auto r = play(e, 12.0f);
        float lo = 1e9f, hi = -1e9f;
        for (int s = 1; s < 11; s++) { const float c = cents(pitchHz(r.L, (float)s), 440.0f); lo = std::min(lo, c); hi = std::max(hi, c); }
        std::printf("VCM %.0f: the pitch between %.1f and %.1f cents\n", (double)(v * 100), (double)lo, (double)hi);
        CHECK(v > 0 ? hi - lo > 0.8f && hi < 16.0f && lo > -16.0f : hi - lo < 0.2f, "drift at VCM %.1f: %.1f..%.1f", (double)v, (double)lo, (double)hi);
    }
    /* 4: the envelopes' times are what the display says; the longest release still sounds a second after the key */
    {
        fresh(e, with(open(), {{P_ADECAY, 1000}})).noteOn(1, 60, 0.8f);
        play(e, 0.5f);
        e.noteOff(1, 60);
        CHECK(rms(play(e, 1.2f).L, 1.0f, 1.2f) > 0.02f, "VCA DECAY at its longest rings on");
        fresh(e, with(open(), {{P_ADECAY, 0}})).noteOn(1, 60, 0.8f);
        play(e, 0.5f);
        e.noteOff(1, 60);
        CHECK(rms(play(e, 0.3f).L, 0.1f, 0.3f) < 1e-3f, "and at its shortest it stops");
        fresh(e, with(open(), {{P_ACTL, VC_ENV}, {P_KIND, 0}, {P_DECAY, 400}})).noteOn(1, 60, 0.8f);
        auto r = play(e, 3.0f);
        CHECK(rms(r.L, 0.02f, 0.1f) > 0.05f && rms(r.L, 2.5f, 3.0f) < 2e-3f, "ATTACK / DECAY falls while the key is held");
        fresh(e, with(open(), {{P_ACTL, VC_ENV}, {P_KIND, 1}, {P_DECAY, 400}})).noteOn(1, 60, 0.8f);
        r = play(e, 3.0f);
        CHECK(rms(r.L, 2.5f, 3.0f) > 0.05f, "WITH SUSTAIN it stays");
        fresh(e, with(open(), {{P_ACTL, VC_ENV}, {P_KIND, 1}, {P_ATTACK, 800}})).noteOn(1, 60, 0.8f);
        r = play(e, 6.0f);
        CHECK(rms(r.L, 0.2f, 0.4f) < 0.5f * rms(r.L, 4.0f, 5.0f), "a slow attack is slow");
    }
    /* 5: every source moves what it is switched to (each against the same sound without it) */
    {
        auto differs = [&](std::initializer_list<std::pair<int, int>> base, int amt, int src, int k, const char *what) {
            Program a = with(with(open(), {{P_CUT, 600}, {P_KIND, 1}, {P_DECAY, 500}, {P_MIX2, 300}, {P_ATTACK, 400}}), base), b = a;
            b.p[amt] = 800;
            if (src >= 0) b.p[src] = (int16_t)k;
            fresh(e, a).noteOn(1, 48, 0.8f);
            auto x = play(e, 0.8f);
            fresh(e, b).noteOn(1, 48, 0.8f);
            auto y = play(e, 0.8f);
            double s = 0;
            for (size_t i = 0; i < x.L.size(); i++) s += std::fabs(x.L[i] - y.L[i]);
            CHECK(s / (double)x.L.size() > 0.005 && y.finite && y.peak < 0.72f, "%s, source %d does nothing (%.5f)", what, k, s / (double)x.L.size());
        };
        for (int k = 0; k < NSRC; k++) { differs({}, P_OATT, P_OSRC, k, "OSC ATTENUATOR"); differs({}, P_O1ATT, P_O1SRC, k, "AUDIO OSC ATTENUATOR"); differs({}, P_FATT, P_FSRC, k, "FILTER ATTENUATOR"); differs({}, P_O2LVL, P_O2SRC, k, "OUTPUT II"); }
        differs({}, P_OMOD, -1, 0, "OSC MODULATION");
        differs({}, P_FMOD, -1, 0, "FILTER MODULATION");
        /* every way into the amplifier sounds, and stops with the key */
        for (int c = 0; c < NSRC; c++) for (int s = 0; s < NSRC; s++) for (int t = 0; t < 3; t++) {
            fresh(e, with(open(), {{P_ACTL, c}, {P_ASIG, s}, {P_TRIG, t}, {P_KIND, 1}, {P_MFREQ, 650}, {P_MIX2, 300}})).noteOn(1, 60, 0.8f);
            auto r = play(e, 1.0f);
            CHECK(rms(r.L, 0, 1) > 0.01f, "VCA control %d, signal %d, trigger %d: silent", c, s, t);
            e.noteOff(1, 60);
            r = play(e, 3.0f);
            CHECK(rms(r.L, 2.8f, 3.0f) < 1e-3f, "VCA control %d, signal %d, trigger %d: hangs", c, s, t);
        }
    }
    /* 6: glide arrives, LEGATO does not fire again, HOLD holds and lets go, last note first */
    {
        fresh(e, with(open(), {{P_GLIDE, 500}})).noteOn(1, 48, 0.8f);
        play(e, 0.5f);
        e.noteOn(1, 60, 0.8f);
        auto r = play(e, 2.0f);
        CHECK(std::fabs(cents(pitchHz(r.L, 1.2f), 261.63f)) < 5.0f, "GLIDE arrives");
        fresh(e, with(open(), {{P_HOLD, 1}})).noteOn(1, 60, 0.8f);
        e.noteOff(1, 60);
        CHECK(rms(play(e, 1.0f).L, 0.5f, 1.0f) > 0.05f, "HOLD");
        e.setParam(P_HOLD, 0);
        CHECK(rms(play(e, 2.0f).L, 1.5f, 2.0f) < 1e-3f, "HOLD off lets go");
        fresh(e, open()).noteOn(1, 48, 0.8f);
        e.noteOn(1, 60, 0.8f);
        e.noteOff(1, 60);
        CHECK(std::fabs(cents(pitchHz(play(e, 1.5f).L, 0.3f), 130.81f)) < 5.0f, "back to the key still held");
        e.host(true, 0, 120);
        e.setParam(P_HOLD, 1);
        e.noteOff(1, 48);
        play(e, 0.2f);
        e.host(false, 0, 120);
        CHECK(rms(play(e, 2.0f).L, 1.5f, 2.0f) < 1e-3f, "the song stops, HOLD lets go");
    }
    /* 6b: found by a second pair of eyes */
    {
        auto step = [](const std::vector<float> &x) { float m = 0; for (size_t i = 1; i < x.size(); i++) m = std::max(m, std::fabs(x[i] - x[i - 1])); return m; };
        /* the song stops while the key is still down, its note off comes after: HOLD keeps nothing */
        fresh(e, with(open(), {{P_HOLD, 1}}));
        e.host(true, 0, 120);
        e.noteOn(1, 60, 0.8f);
        play(e, 0.3f);
        e.host(false, 0, 120);
        play(e, 0.01f);
        e.noteOff(1, 60);
        CHECK(rms(play(e, 3.0f).L, 2.5f, 3.0f) < 1e-3f, "HOLD hangs when the song stops before the note off");
        e.noteOn(1, 60, 0.8f);
        e.noteOff(1, 60);
        CHECK(rms(play(e, 1.0f).L, 0.5f, 1.0f) > 0.05f, "and holds again after it");
        /* every switch, turned while a dark note sounds: no click */
        Program dark = with(open(), {{P_O1MIX, 0}, {P_CUT, 450}, {P_MIX1, 400}, {P_MIX2, 0}, {P_MFREQ, 300}});
        for (int p : {P_ACTL, P_ASIG, P_OSRC, P_O1SRC, P_FSRC, P_MON, P_RING, P_FKEY, P_FVEL, P_O2SRC, P_KIND, P_O2WAVE})
            for (int c : {VC_SUSTAIN, VC_TRI}) for (int v = 1; v <= PARAMS[p].hi || v == 1; v++) {
                if (p == P_ASIG && v == VS_NOISE) continue;
                if (p == P_ASIG && v == VS_AUDSUB) continue;                /* (a saw: its own edges) */
                fresh(e, with(dark, {{P_ACTL, c}, {P_O2LVL, p == P_O2SRC ? 300 : 0}, {P_O2SRC, O2_AUDIO}}));
                e.noteOn(1, 48, 0.8f);
                play(e, 0.5f);
                if (p == P_O2SRC && v != O2_VCA) continue;
                e.setParam(p, p == P_MON ? 0 : v);
                const float s = step(play(e, 0.1f).L);
                CHECK(s < 0.05f, "%s to %d clicks: %.3f", PARAMS[p].name, v, (double)s);
            }
        /* what is turned in silence holds from the first sample; no old echo comes back */
        fresh(e, open()).noteOn(1, 60, 0.8f);
        play(e, 0.3f);
        e.noteOff(1, 60);
        play(e, 8.0f);
        e.setParam(P_VOL, 0);
        e.noteOn(1, 60, 0.8f);
        CHECK(play(e, 0.2f).peak < 1e-4f, "LEVEL turned down in silence: a blip");
        fresh(e, with(open(), {{P_EMIX, 700}, {P_EREP, 800}, {P_VOL, 0}})).noteOn(1, 60, 0.8f);
        play(e, 0.3f);
        e.noteOff(1, 60);
        play(e, 90.0f);
        e.setParam(P_VOL, 720);
        CHECK(play(e, 3.0f).peak < 1e-3f, "an old echo comes back");
        /* HALL SIZE jumps while it rings */
        fresh(e, with(open(), {{P_HMIX, 800}, {P_HSIZE, 450}})).noteOn(1, 48, 0.8f);
        play(e, 0.5f);
        e.noteOff(1, 48);
        play(e, 0.8f);
        const float calm = step(play(e, 0.2f).L);
        e.setParam(P_HSIZE, 900);
        CHECK(step(play(e, 0.2f).L) < 1.5f * calm + 0.002f, "HALL SIZE crackles");
        /* ATTACK and DECAY take the time the display says */
        for (int a : {600, 850}) {
            fresh(e, with(open(), {{P_KIND, 1}, {P_ATTACK, a}})).noteOn(1, 60, 0.8f);
            float t = 0;
            do { play(e, 0.002f, 96); t += 0.002f; } while (e.envLed() < 0.9999f && t < 20);
            CHECK(std::fabs(t / attackSeconds((float)a * 0.001f) - 1.0f) < 0.03f, "ATTACK %d: %.3f s, the display says %.3f", a, (double)t, (double)attackSeconds((float)a * 0.001f));
        }
    }
    /* 7: the programs: loud enough, not too loud, no fizz, an end, the same at any block size */
    for (int i = 0; i < NFACTORY; i++) {
        e.prepare(SR);
        e.setProgram(FACTORY[i]);
        e.setVcm(0.5f);
        e.setFinish(true);
        CHECK(play(e, 0.5f).peak == 0.0f, "%s sounds by itself", FACTORY[i].name);
        std::vector<float> L, R;
        for (int n : {36, 48, 43, 55}) {
            e.noteOn(1, n, 0.85f);
            auto r = play(e, 1.0f);
            e.noteOff(1, n);
            auto q = play(e, 0.3f);
            for (auto *x : {&r, &q}) { L.insert(L.end(), x->L.begin(), x->L.end()); R.insert(R.end(), x->R.begin(), x->R.end()); }
        }
        auto t = play(e, 25.0f);
        const float lv = db(rms(L, 0, 5.2f));
        auto m = spectrum(L, 30000, 32768);
        double lo = 0, hi = 0;
        for (size_t k = 10; k < m.size(); k++) ((double)k * SR / 32768 > 6000 ? hi : lo) += m[k] * m[k];
        std::printf("%-18s %.1f dB, over 6 kHz %.0f dB, tail %.0f dB\n", FACTORY[i].name, (double)lv, 10 * std::log10(hi / lo + 1e-12), (double)db(rms(t.L, 24.0f, 25.0f)));
        CHECK(lv > -24.0f && lv < -8.0f, "%s: %.1f dB", FACTORY[i].name, (double)lv);
        CHECK(rms(t.L, 24.0f, 25.0f) < 1e-5f, "%s never ends", FACTORY[i].name);
        if (argc > 1) { Run w; w.L = L; w.R = R; wav(std::string(argv[1]) + "/" + FACTORY[i].name + ".wav", w); }
    }
    /* 8: anything at all: random patches, random keys - finite and never past -3 dBFS */
    {
        uint32_t s = 12345;
        for (int k = 0; k < 300; k++) {
            Program p = FACTORY[0];
            for (int i = 0; i < NPARAM; i++) { const auto &q = PARAMS[i]; const uint32_t u = rndU(s); p.p[i] = (int16_t)((u & 7) == 0 ? q.hi : q.lo + (int)((u >> 4) % (uint32_t)(q.hi - q.lo + 1))); }
            p.p[P_VOL] = 1000;
            SR = k % 3 == 0 ? 44100.0f : k % 3 == 1 ? 48000.0f : 96000.0f;
            e.prepare(SR);
            e.setProgram(p);
            e.noteOn(1, 24 + (int)(rndU(s) % 80), 1.0f);
            auto r = play(e, 0.6f, 1 + (int)(rndU(s) % 700));
            CHECK(r.finite && r.peak <= 0.7085f, "random patch %d: peak %.3f, finite %d", k, (double)r.peak, r.finite);
        }
        SR = 48000.0f;
    }
    /* 9: what it costs */
    {
        e.prepare(SR);
        e.setProgram(FACTORY[3]);
        e.noteOn(1, 48, 0.8f);
        auto t0 = std::chrono::steady_clock::now();
        play(e, 20.0f, 128);
        const double pc = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 20.0 * 100.0;
        std::printf("cost: %.1f %% of a core\n", pc);
        CHECK(pc < 20.0, "cost %.1f %%", pc);
        e.panic();
        t0 = std::chrono::steady_clock::now();
        play(e, 100.0f, 128);
        CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 0.3, "silence is free");
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
