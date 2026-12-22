/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* Every knob and switch, turned while a note sounds (slowly, thrown, jittering; small and large blocks), listened to for
 * crackle: whatever appears over 7 kHz that neither end of the turn has by itself. Then what each of them does along its
 * way, and the filter and its resonance. Run: build-tests/knob_tests (exit 1 on a failure), -v prints every figure. */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <thread>
#include <vector>
using namespace pap;
static std::atomic<int> fails{0};
static std::mutex printing;
static bool loud = false;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); fails++; } } while (0)
static const float SR = 48000.0f;
typedef std::vector<float> Buf;
typedef std::initializer_list<std::pair<int, int>> Set;
static Program with(Program p, Set s) { for (auto &q : s) p.p[q.first] = (int16_t)q.second; return p; }
static void go(Engine &e, float sec, Buf *L = nullptr, Buf *R = nullptr, int block = 256)
{
    std::vector<float> l((size_t)block), r((size_t)block);
    for (int left = (int)(sec * SR); left > 0; left -= block) {
        const int n = std::min(block, left);
        e.render(l.data(), r.data(), n);
        if (L) L->insert(L->end(), l.begin(), l.begin() + n);
        if (R) R->insert(R->end(), r.begin(), r.begin() + n);
    }
}
static void fresh(Engine &e, const Program &p, float vcm = 0) { e.prepare(SR); e.setProgram(p); e.setVcm(vcm); e.setFinish(false); }
static float rms(const Buf &x, size_t a = 0) { double s = 0; for (size_t i = a; i < x.size(); i++) s += (double)x[i] * x[i]; return (float)std::sqrt(s / (double)std::max<size_t>(1, x.size() - a)); }
static float peak(const Buf &x) { float m = 0; for (float v : x) m = std::max(m, std::fabs(v)); return m; }
static float db(float x) { return 20.0f * std::log10(std::max(1e-9f, x)); }
/* the loudest instant over 7 kHz (four one-pole-pairs, 48 dB an octave) */
static float high(const Buf &x, size_t skip = 0)
{
    const double w = 2 * M_PI * 7000 / SR, c = std::cos(w);
    double y1[4] = {}, y2[4] = {}, x1[4] = {}, x2[4] = {}, m = 0;
    static const double Q[4] = {0.5098, 0.6013, 0.9000, 2.5629};
    for (size_t i = 0; i < x.size(); i++) {
        double v = x[i];
        for (int s = 0; s < 4; s++) {
            const double al = std::sin(w) / (2 * Q[s]), a0 = 1 + al;
            const double y = ((1 + c) / 2 * (v - 2 * x1[s] + x2[s]) + 2 * c * y1[s] - (1 - al) * y2[s]) / a0;
            x2[s] = x1[s]; x1[s] = v; y2[s] = y1[s]; y1[s] = y; v = y;
        }
        if (i > skip) m = std::max(m, std::fabs(v));
    }
    return (float)m;
}
static float pitchHz(const Buf &x)
{
    const int N = 32768;
    std::vector<std::complex<double>> a((size_t)N);
    const size_t st = x.size() - (size_t)N;
    for (int i = 0; i < N; i++) a[(size_t)i] = x[st + (size_t)i] * (0.5 - 0.5 * std::cos(2 * M_PI * i / N));
    for (int i = 1, j = 0; i < N; i++) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) std::swap(a[(size_t)i], a[(size_t)j]); }
    for (int len = 2; len <= N; len <<= 1) {
        const std::complex<double> wl = std::polar(1.0, -2 * M_PI / len);
        for (int i = 0; i < N; i += len) { std::complex<double> w(1); for (int j = 0; j < len / 2; j++) { auto u = a[(size_t)(i + j)], v = a[(size_t)(i + j + len / 2)] * w; a[(size_t)(i + j)] = u + v; a[(size_t)(i + j + len / 2)] = u - v; w *= wl; } }
    }
    int k = 3;
    for (int i = 3; i < N / 2 - 1; i++) if (std::abs(a[(size_t)i]) > std::abs(a[(size_t)k])) k = i;
    const double p = std::log(std::abs(a[(size_t)k - 1]) + 1e-12), q = std::log(std::abs(a[(size_t)k]) + 1e-12), r = std::log(std::abs(a[(size_t)k + 1]) + 1e-12);
    return (float)((k + 0.5 * (p - r) / (p - 2 * q + r)) * SR / N);
}

int main(int argc, char **argv)
{
    loud = argc > 1 && !std::strcmp(argv[1], "-v");
    static Engine e;
    Program base = with(FACTORY[0], {{P_FENV, 0}, {P_AVEL, 0}, {P_O2PITCH, 0}, {P_O1MIX, 0}, {P_MIX1, 500}});
    /* the sounds the controls are turned in: soft ones, so that a crackle has nothing to hide behind */
    struct Scene { const char *name; Program p; };
    const Scene scenes[] = {
        {"dark", with(base, {{P_CUT, 480}, {P_RES, 100}})},
        {"resonant", with(base, {{P_CUT, 560}, {P_RES, 780}})},
        {"singing", with(base, {{P_CUT, 520}, {P_RES, 1000}, {P_MIX1, 200}})},
        {"modulated", with(base, {{P_CUT, 420}, {P_RES, 500}, {P_MFREQ, 330}, {P_FMOD, 400}, {P_OMOD, 150}, {P_FATT, 250}, {P_FSRC, FS_AUDIO}, {P_FENV, 300}, {P_KIND, 1}, {P_O1ATT, 100}, {P_OATT, 80}, {P_OSRC, OS_ENV}})},
        {"echo, hall", with(base, {{P_CUT, 480}, {P_EMIX, 500}, {P_HMIX, 500}, {P_EREP, 500}})},
        {"output II", with(base, {{P_CUT, 480}, {P_O2LVL, 400}, {P_O2SRC, O2_AUDIO}, {P_ASIG, VS_FILTER}})},
        {"envelope", with(base, {{P_CUT, 420}, {P_FENV, 350}, {P_KIND, 1}, {P_ACTL, VC_ENV}, {P_ATTACK, 300}, {P_DECAY, 600}})},
    };
    /* 1: turned */
    std::atomic<int> next{0}, n{0};
    const char *only = argc > 2 ? argv[2] : nullptr;
    auto work = [&] {
    Engine e;
    for (int job; (job = next++) < (int)std::size(scenes) * NPARAM;) {
        const Scene &sc = scenes[job / NPARAM];
        const int p = job % NPARAM;
        if (only && std::strcmp(only, sc.name)) continue;
        const auto &d = PARAMS[p];
        const bool knob = d.kind == K_KNOB || d.kind == K_BIPOLAR;
        /* (what brings in a sound with highs of its own, and pitch steps in octaves: heard at rest at every position, below) */
        float still = 0.0f;
        const int pos = knob ? 11 : d.hi - d.lo + 1;
        for (int i = 0; i < pos; i++) {
            Program q = sc.p;
            q.p[p] = (int16_t)(d.lo + (d.hi - d.lo) * i / std::max(1, pos - 1));
            fresh(e, q);
            e.noteOn(1, 45, 0.8f);
            go(e, 0.4f);
            Buf x;
            go(e, sc.p.p[P_FMOD] ? 1.4f : 0.3f, &x);   /* (a whole round of the mod osc) */
            still = std::max(still, high(x, 200));
        }
        float worst = 0.0f;
        int how = 0;
        for (int m = 0; m < 6; m++) {
            Program q = sc.p;
            const int block = m & 1 ? 1024 : 64;
            q.p[p] = (int16_t)(m / 2 == 1 ? d.hi : d.lo);
            fresh(e, q);
            e.noteOn(1, 45, 0.8f);
            go(e, 0.7f);
            Buf x;
            const int blocks = (int)(1.2f * SR) / block;
            for (int b = 0; b < blocks; b++) {
                const float t = (float)b / (float)blocks;
                int v = q.p[p];
                if (m / 2 == 0) v = d.lo + (int)std::lround((float)(d.hi - d.lo) * t);                       /* turned up, evenly */
                else if (m / 2 == 1) v = (int)(t * 8) & 1 ? d.lo : d.hi;                                     /* thrown from end to end */
                else v = d.lo + (int)std::lround((float)(d.hi - d.lo) * (0.5f + 0.5f * std::sin(t * 40.0f)));   /* jerked about */
                e.setParam(p, v);
                go(e, (float)block / SR, &x, nullptr, block);
            }
            const float h = high(x, 200);
            if (h > worst) { worst = h; how = m; }
            CHECK(peak(x) <= 0.7085f, "%s in '%s': %.3f", d.name, sc.name, (double)peak(x));
        }
        const bool ok = worst < still * 2.0f + 0.0016f;
        std::lock_guard<std::mutex> lock(printing);
        if (loud || !ok) std::printf("%-26s %-11s at rest %6.1f dB, turned %6.1f dB (%s, block %d)%s\n", d.name, sc.name, (double)db(still), (double)db(worst), how / 2 == 0 ? "even" : how / 2 == 1 ? "thrown" : "jerked", how & 1 ? 1024 : 64, ok ? "" : "  <<<");
        if (!ok) fails++;
        n++;
    }
    };
    std::vector<std::thread> crew;
    for (unsigned t = 0; t < std::max(2u, std::thread::hardware_concurrency()); t++) crew.emplace_back(work);
    for (auto &t : crew) t.join();
    std::printf("%d controls turned\n", n.load());
    if (only) return fails ? 1 : 0;
    /* 2: every knob does something along all of its way: each tenth differs from the one before */
    for (int p = 0; p < NPARAM; p++) {
        const auto &d = PARAMS[p];
        if (d.kind != K_KNOB && d.kind != K_BIPOLAR) continue;
        Program q = with(FACTORY[0], {{P_FENV, 300}, {P_AVEL, 300}, {P_CUT, 500}, {P_RES, 300}, {P_MIX1, 500}, {P_MIX2, 400}, {P_MIX3, 200}, {P_O2MIX, 500}, {P_MFREQ, 500}, {P_OMOD, 200}, {P_FMOD, 200}, {P_OATT, 200},
                                      {P_O1ATT, 200}, {P_O1SRC, O1S_ENV}, {P_FATT, 200}, {P_FSRC, FS_PULSE}, {P_ATTACK, 400}, {P_EMIX, 300}, {P_HMIX, 300}, {P_ETIME, 300}, {P_O2LVL, 300}, {P_GLIDE, 300}});
        Buf was;
        for (int i = 0; i <= 10; i++) {
            q.p[p] = (int16_t)(d.lo + (d.hi - d.lo) * i / 10);
            fresh(e, q);
            Buf x;
            e.noteOn(1, 45, 0.5f);
            go(e, 0.6f, &x);
            e.noteOn(1, 52, 0.5f);
            go(e, 0.6f, &x);
            e.noteOff(1, 52);
            e.noteOff(1, 45);
            go(e, 1.2f, &x);
            if (i) {
                Buf z = x;
                for (size_t k = 0; k < z.size(); k++) z[k] -= was[k];
                const float r = db(rms(z) / rms(x));
                if (loud) std::printf("%-26s %2d: %.0f dB\n", d.name, i, (double)r);
                CHECK(r > -46.0f, "%s does nothing between %d and %d (%.0f dB)", d.name, i - 1, i, (double)r);
            }
            was = x;
        }
    }
    /* 3: the filter */
    auto level = [&](Program q, int note = 45, Buf *keep = nullptr) { fresh(e, q); e.noteOn(1, note, 0.8f); go(e, 0.6f); Buf x; go(e, 0.8f, &x); if (keep) *keep = x; return db(rms(x)); };
    const Program saw = with(base, {{P_O1MIX, 1000}, {P_MIX1, 750}});
    {   /* CUTOFF: opens evenly; shut is shut, at the start of a note as well */
        float was = -200.0f;
        for (int c = 0; c <= 1000; c += 50) { const float l = level(with(saw, {{P_CUT, c}, {P_RES, 0}})); if (loud) std::printf("cutoff %4d: %.1f dB\n", c, (double)l); CHECK(l > was - 0.6f, "CUTOFF %d: %.1f dB after %.1f", c, (double)l, (double)was); was = l; }
        for (int res : {0, 500, 1000}) {
            fresh(e, with(saw, {{P_CUT, 0}, {P_RES, res}}));
            Buf x;
            for (int i = 0; i < 6; i++) { e.noteOn(1, 60, 1.0f); go(e, 0.2f, &x); e.noteOff(1, 60); go(e, 0.1f, &x); }
            std::printf("shut, resonance %4d: peak %.1f dB, over 7 kHz %.1f dB\n", res, (double)db(peak(x)), (double)db(high(x)));
            CHECK(res == 1000 || db(peak(x)) < -34.0f, "shut and still there: %.1f dB", (double)db(peak(x)));
            CHECK(db(high(x)) < -66.0f, "shut, and the notes tick: %.1f dB", (double)db(high(x)));
        }
    }
    {   /* RESONANCE: the peak at the cutoff grows all along the knob, with a soft and with a hot mixer; it neither jumps nor drops out */
        for (int mix : {300, 1000}) for (int cut : {400, 550, 700}) {
            float was = -200.0f, first = 0, last = 0, lwas = 0;
            for (int r = 0; r <= 1000; r += 100) {
                Buf x;
                const Program q = with(saw, {{P_CUT, cut}, {P_RES, r}, {P_MIX1, mix}, {P_MIX2, mix == 1000 ? 1000 : 0}});
                const float l = level(q, 33, &x);
                /* the energy in the third of an octave round the cutoff against all of it */
                const double w = 2 * M_PI * cutoffHz((float)cut * 0.001f) / SR, al = std::sin(w) / (2 * 2.0), a0 = 1 + al;
                double y1 = 0, y2 = 0, x1 = 0, x2 = 0, s = 0;
                for (float v : x) { const double y = (al * (v - x2) + 2 * std::cos(w) * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = v; y2 = y1; y1 = y; s += y * y; }
                const float k = db((float)std::sqrt(s / (double)x.size())) - l;
                if (loud) std::printf("mixer %4d, cutoff %d, resonance %4d: level %.1f dB, share of the peak %.1f dB\n", mix, cut, r, (double)l, (double)k);
                if (r) CHECK(k > was - 0.7f, "RESONANCE %d (mixer %d, cutoff %d): the peak falls, %.1f after %.1f dB", r, mix, cut, (double)k, (double)was);
                if (r) CHECK(std::fabs(l - lwas) < 5.0f, "RESONANCE %d (mixer %d, cutoff %d): the level jumps %.1f dB", r, mix, cut, (double)(l - lwas));
                if (!r) first = k;
                was = last = k; lwas = l;
            }
            std::printf("resonance, mixer %4d, cutoff %d: the peak gains %.1f dB\n", mix, cut, (double)(last - first));
            CHECK(last - first > 5.0f, "RESONANCE does next to nothing (mixer %d, cutoff %d): %.1f dB", mix, cut, (double)(last - first));
        }
        /* where it begins to sing, and that it sings where CUTOFF says, as loud everywhere, and never runs away */
        for (int cut : {300, 400, 500, 600, 700, 800, 900}) {
            Program q = with(base, {{P_MIX1, 0}, {P_CUT, cut}});
            int from = 0;
            for (int r = 600; r <= 1000 && !from; r += 20) { fresh(e, with(q, {{P_RES, r}})); e.noteOn(1, 45, 0.8f); go(e, 2.0f); Buf x; go(e, 0.5f, &x); if (db(rms(x)) > -40.0f) from = r; }
            Buf x;
            fresh(e, with(q, {{P_RES, 1000}}));
            e.noteOn(1, 45, 0.8f);
            go(e, 2.0f);
            go(e, 1.0f, &x);
            const float hz = pitchHz(x), c = 1200 * std::log2(hz / cutoffHz((float)cut * 0.001f));
            std::printf("cutoff %d: sings from resonance %d, %.0f Hz, %+.0f cents, %.1f dB\n", cut, from, (double)hz, (double)c, (double)db(rms(x)));
            CHECK(from >= 740 && from <= 1000, "cutoff %d: sings from %d", cut, from);
            CHECK(std::fabs(c) < 100.0f, "cutoff %d: sings %.0f cents off", cut, (double)c);
            CHECK(db(rms(x)) > -24.0f && db(rms(x)) < -8.0f, "cutoff %d: sings at %.1f dB", cut, (double)db(rms(x)));
        }
    }
    /* 4: levels: OUTPUT LEVEL 0 and an empty mixer are silent, left as loud as right */
    CHECK(level(with(saw, {{P_VOL, 0}})) < -100.0f, "OUTPUT LEVEL 0: %.1f dB", (double)level(with(saw, {{P_VOL, 0}})));
    CHECK(level(with(saw, {{P_MIX1, 0}, {P_CUT, 1000}, {P_RES, 0}})) < -50.0f, "all of the mixer down: %.1f dB", (double)level(with(saw, {{P_MIX1, 0}, {P_CUT, 1000}, {P_RES, 0}})));
    for (int f = 0; f < NFACTORY; f++) {
        Buf l, r;
        e.prepare(SR); e.setProgram(FACTORY[f]); e.setVcm(0.5f); e.setFinish(true);
        for (int k : {36, 43, 48}) { e.noteOn(1, k, 0.9f); go(e, 0.8f, &l, &r); e.noteOff(1, k); go(e, 0.4f, &l, &r); }
        CHECK(std::fabs(db(rms(l)) - db(rms(r))) < 1.0f, "%s: left %.1f, right %.1f dB", FACTORY[f].name, (double)db(rms(l)), (double)db(rms(r)));
    }
    /* 5: keys: repeated, overlapping, let go, with every kind of envelope, and another program under a held note: no click */
    for (auto &sc : scenes) for (int leg = 0; leg < 2; leg++) {
        Program q = with(sc.p, {{P_LEGATO, leg}});
        float still = 0;
        for (int k : {45, 52, 40}) { Buf x; fresh(e, q); e.noteOn(1, k, 0.8f); go(e, 0.7f); go(e, 0.4f, &x); still = std::max(still, high(x, 200)); }
        fresh(e, q);
        e.noteOn(1, 45, 0.8f);
        go(e, 0.5f);
        Buf x;
        for (int i = 0; i < 24; i++) {
            const int a = i % 3 == 0 ? 52 : i % 3 == 1 ? 40 : 45;
            e.noteOn(1, a, i & 1 ? 0.4f : 1.0f);
            go(e, 0.05f + 0.013f * (float)(i % 5), &x, nullptr, 64);
            e.noteOff(1, a);
            go(e, 0.02f * (float)(i % 3), &x, nullptr, 64);
        }
        const float h = high(x, 200);
        if (loud) std::printf("keys, %s, legato %d: at rest %.1f, played %.1f dB\n", sc.name, leg, (double)db(still), (double)db(h));
        CHECK(h < still * 2.0f + 0.004f, "keys, %s, legato %d: click %.1f dB (at rest %.1f)", sc.name, leg, (double)db(h), (double)db(still));
    }
    for (size_t a = 0; a < std::size(scenes); a++) for (size_t b = 0; b < std::size(scenes); b++) if (a != b) {
        float still = 0;
        for (size_t s : {a, b}) { Buf x; fresh(e, scenes[s].p); e.noteOn(1, 45, 0.8f); go(e, 0.7f); go(e, 0.4f, &x); still = std::max(still, high(x, 200)); }
        fresh(e, scenes[a].p);
        e.noteOn(1, 45, 0.8f);
        go(e, 0.7f);
        Buf x;
        go(e, 0.05f, &x);
        e.setProgram(scenes[b].p);
        go(e, 0.4f, &x);
        CHECK(high(x, 200) < still * 2.0f + 0.004f, "program %s to %s: click %.1f dB", scenes[a].name, scenes[b].name, (double)db(high(x, 200)));
    }
    /* 6: MIDI: CC 74, the wheel, pressure and the bender, thrown about: no crackle, and back where the knob is */
    for (int c = 0; c < 4; c++) {
        fresh(e, scenes[1].p);
        e.noteOn(1, 45, 0.8f);
        go(e, 0.7f);
        Buf x;
        for (int i = 0; i < 40; i++) {
            const float v = (float)((i * 53) % 128) / 127.0f;
            if (c == 0) e.cutoffCC(1, 0.3f + 0.4f * v); else if (c == 1) e.modWheel(1, v); else if (c == 2) e.pressure(1, v); else e.bend(1, 2 * v - 1);
            go(e, 0.02f, &x, nullptr, 64);
        }
        if (loud) std::printf("MIDI %d: %.1f dB\n", c, (double)db(high(x, 200)));
        CHECK(high(x, 200) < 0.006f, "MIDI controller %d crackles: %.1f dB", c, (double)db(high(x, 200)));
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails.load());
    return fails ? 1 : 0;
}
