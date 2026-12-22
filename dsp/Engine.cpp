/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Engine.h"
#include "Circuit.h"
#include "Finish.h"
#include "Voice.h"
#include "swtd_vcm.h"
#include "../common/swtd_delay.h"
#include "../common/swtd_hall.h"
#include <cstring>

namespace pap
{
const float *blepTables() { return blepTablesMake(); }

namespace
{
/* the envelope: an RC's attack, an RC's fall. A/D: it turns at the top and falls, key or no key; WITH SUSTAIN: it stays
 * up as long as what fired it does */
struct Env {
    enum { IDLE, ATT, HOLD, DEC };
    float v = 0.0f, kA = 0.01f, kD = 0.001f;
    int st = IDLE;
    bool in = false;
    void fire() { st = ATT; in = true; }
    void let() { in = false; }
    inline float tick(bool sustain)
    {
        switch (st) {
        case ATT:
            v += (1.5f - v) * kA;
            if (v >= 1.0f) { v = 1.0f; st = sustain ? HOLD : DEC; }
            if (!in && sustain) st = DEC;                                 /* (let go on the way up) */
            break;
        case HOLD: if (!in || !sustain) st = DEC; break;
        case DEC: v -= (v + 0.018f) * kD; if (v <= 0.0f) { v = 0.0f; st = IDLE; } break;   /* (the transistor lets go before zero) */
        default: break;
        }
        return v;
    }
};
inline float sq(float x) { return x * x; }
/* a switch turned while a note sounds: the old source fades into the new one (6 ms); turned again meanwhile, that waits */
struct Fade {
    int from = 0, to = 0;
    float x = 1.0f;
    void snap(int v) { from = to = v; x = 1.0f; }
    template <class F> inline float run(int want, float step, F &&src)
    {
        if (x >= 1.0f) { if (want == to) return src(to); from = to; to = want; x = 0.0f; }
        x = minf(1.0f, x + step);
        const float w = x * x * (3.0f - 2.0f * x);
        return src(from) * (1.0f - w) + src(to) * w;
    }
};
inline float pickRaw(int k, float o1, float o2, float nz) { return k == VS_AUDIO ? o1 : k == VS_AUDSUB ? o2 : k == VS_NOISE ? 1.1f * nz : 0.0f; }
inline float fadeRaw(int a, int b, float x, float o1, float o2, float nz)
{
    const float w = x * x * (3.0f - 2.0f * x);
    return pickRaw(a, o1, o2, nz) * (1.0f - w) + pickRaw(b, o1, o2, nz) * w;
}
} // namespace

struct Engine::Impl {
    Osc o1, o2;
    BlRing subR{};
    float subS = 1.0f, y1 = 0, y2 = 0;                                    /* (the sub's side; the oscillators' last values: they modulate) */
    Env fe, ae;
    Ladder4 lp;
    HalfBand up1, up2a, dn1, dn2a, ra, rb;
    Coupler c1, c2, c3, cv;
    Pink pink;
    Wander w1, w2, wc, f1, f2;                                            /* (both oscillators' and the cutoff's drift; the flutter on top) */
    float an = 1.0f, jit1 = 0, jit2 = 0, wcWas = -1.0f, xWas = 0, ctWas = 0;
    bool gate = false;
    int note = 60;
    float vel = 0.8f, velSm = 0.8f, pitch = 60.0f, nzS = 0;
    uint32_t rng = 0x9E3779B9u;
    swtd_vcm_card_t vcm[6];
    /* the mod osc */
    float mph = 0.25f, pulSm = 0;
    bool pulse = false;
    /* the controls, eased */
    Glide2 mpw, tune, omod, oatt, o1mix, o1att, o2p, o2mix, m1, m2, m3, cut, res, fenv, fmod, fatt, avel, vol, emix, hmix, o2lvl, wheel, bendS, press, cc, monG, wave2, fkeyS, fvelS, t60S, repS;
    Fade fOsc, fO1, fVcf, fCtl, fSig, fOut2, fRing;
    bool asleep = true, noLatch = false;                                  /* (noLatch: the song stopped, the keys still down go with it) */
    /* the keys */
    int held[16] = {}, nHeld = 0;
    float hvel[128] = {};
    bool susp[128] = {}, sus = false, latched = false;
    float bend = 0, mod = 0, at = 0, cc74 = 0.5f;
    bool hostPlaying = false;
    double hostBpm = 120.0;
    Finish finish;
    Out out;
    swtd_delay_t echo{};
    swtd::Hall hall;
    float echoT = 0;                                                      /* (the echo's time, on its way) */
    float wasE = 0, wasH = 0, wasV = 0;                                   /* (the block's first values of ECHO, HALL, VOLUME) */
    int quiet = 1 << 28;
};

Engine::Engine()
{
    programInit(prog);
    d = new Impl();
    setVcm(0.5f);
}
Engine::~Engine() { swtd_delay_free(&d->echo); delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    blepTables();
    d->finish.prepare(s);
    d->out.prepare(sr);
    swtd_delay_free(&d->echo);
    swtd_delay_init(&d->echo, sr, 1.8f);
    d->hall.prepare(sr);
    d->rng = 0x9E3779B9u;
    d->w1 = d->w2 = d->wc = d->f1 = d->f2 = Wander();
    d->mph = 0.25f;
    d->pitch = 60.0f;
    d->velSm = 0.8f;
    panic();
}
void Engine::setVcm(float amount) { swtd_vcm_make(d->vcm, 6, 1, swtd_vcm_seed("papagei"), amount); d->an = 2.0f * amount; }

/* ===================================================================================== the keys === */
static void lineOff(Engine::Impl &D) { D.gate = false; D.fe.let(); D.ae.let(); }
static void lineOn(Engine::Impl &D, const Program &P, int note, float vel, bool fire)
{
    D.note = note;
    if (P.p[P_GLIDE] <= 0) D.pitch = (float)note;
    D.gate = true;
    if (!fire) return;
    D.vel = vel;
    if (P.p[P_TRIG] == TR_GATE) D.fe.fire();
    D.ae.fire();
    if (P.p[P_MSYNC]) { D.mph = 0.25f; D.pulse = false; }                 /* (synced: from its start with every new note) */
}
void Engine::setProgram(const Program &p)
{
    prog = p;
    if (!p.p[P_HOLD] && d->latched) { d->latched = false; if (d->nHeld == 0) lineOff(*d); }
}
void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM || prog.p[p] == v) return;
    prog.p[p] = (int16_t)v;
    if (p == P_HOLD && !v && d->latched) { d->latched = false; if (d->nHeld == 0) lineOff(*d); }
    if (p == P_TRIG && v != TR_GATE) d->fe.let();
}
void Engine::noteOn(int, int note, float vel)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    D.susp[note] = false;
    D.hvel[note] = vel;
    for (int i = 0; i < D.nHeld; i++) if (D.held[i] == note) { std::memmove(D.held + i, D.held + i + 1, sizeof(int) * (size_t)(D.nHeld - i - 1)); D.nHeld--; break; }
    if (D.nHeld == 16) { std::memmove(D.held, D.held + 1, sizeof(int) * 15); D.nHeld--; }
    const bool over = D.nHeld > 0;
    D.held[D.nHeld++] = note;
    D.latched = D.noLatch = false;
    lineOn(D, prog, note, vel, !(over && prog.p[P_LEGATO]));
}
void Engine::noteOff(int, int note)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    if (D.sus) { D.susp[note] = true; return; }
    int at = -1;
    for (int i = 0; i < D.nHeld; i++) if (D.held[i] == note) at = i;
    if (at < 0) return;
    std::memmove(D.held + at, D.held + at + 1, sizeof(int) * (size_t)(D.nHeld - at - 1));
    D.nHeld--;
    if (D.nHeld == 0) { if (prog.p[P_HOLD] && !D.noLatch) D.latched = true; else lineOff(D); return; }
    const int k = D.held[D.nHeld - 1];
    if (k != D.note) lineOn(D, prog, k, D.hvel[k], false);                /* back to a key still held: no new hit */
}
int Engine::lineNote() const { return d->gate ? d->note : -1; }
void Engine::bend(int, float v) { d->bend = v; }
void Engine::modWheel(int, float v) { d->mod = v; }
void Engine::pressure(int, float v) { d->at = v; }
void Engine::cutoffCC(int, float v) { d->cc74 = v; }
void Engine::sustain(int, bool on)
{
    d->sus = on;
    if (!on) for (int n = 0; n < 128; n++) if (d->susp[n]) { d->susp[n] = false; noteOff(1, n); }
}
void Engine::allOff()
{
    Impl &D = *d;
    D.nHeld = 0;
    D.sus = D.latched = false;
    std::memset(D.susp, 0, sizeof D.susp);
    lineOff(D);
}
void Engine::panic()
{
    allOff();
    Impl &D = *d;
    D.fe = Env();
    D.ae = Env();
    { Ladder4 z; D.lp = z; }
    D.up1 = D.up2a = D.dn1 = D.dn2a = D.ra = D.rb = HalfBand();
    D.c1 = D.c2 = D.c3 = D.cv = Coupler();
    D.pink = Pink();
    D.wcWas = -1.0f;
    D.jit1 = D.jit2 = D.xWas = D.ctWas = 0.0f;
    D.o1 = Osc();
    D.o2 = Osc();
    D.subR.clear();
    D.y1 = D.y2 = D.nzS = D.pulSm = 0.0f;
    D.bend = D.mod = D.at = 0.0f;
    D.cc74 = 0.5f;
    for (Glide2 *g : {&D.mpw, &D.tune, &D.omod, &D.oatt, &D.o1mix, &D.o1att, &D.o2p, &D.o2mix, &D.m1, &D.m2, &D.m3, &D.cut, &D.res, &D.fenv, &D.fmod, &D.fatt, &D.avel, &D.vol,
                      &D.emix, &D.hmix, &D.o2lvl, &D.wheel, &D.bendS, &D.press, &D.cc, &D.monG, &D.wave2, &D.fkeyS, &D.fvelS, &D.t60S, &D.repS}) *g = Glide2();
    D.asleep = true;
    D.noLatch = false;
    swtd_delay_clear(&D.echo);
    D.hall.clear();
    D.finish.clear();
    D.out.prepare(sr);
    D.wasE = D.wasH = D.wasV = 0.0f;
    D.quiet = 1 << 28;
}
void Engine::host(bool playing, double, double bpm)
{
    if (d->hostPlaying && !playing) { d->noLatch = true; if (d->latched) { d->latched = false; lineOff(*d); } }   /* (the song stops: what HOLD keeps stops with it) */
    d->hostPlaying = playing;
    if (bpm > 10.0 && bpm < 1000.0) d->hostBpm = bpm;
}

/* ==================================================================================== the sound === */
void Engine::render(float *L, float *R, int n)
{
    Impl &D = *d;
    const Program &P = prog;
    if (!D.gate && D.ae.st == Env::IDLE && D.quiet > (int)(3.0f * sr)) {  /* nothing plays: nothing costs */
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        if (!D.asleep) { swtd_delay_clear(&D.echo); D.hall.clear(); D.asleep = true; }   /* (no old echo left for the next note) */
        D.fe = Env();
        envShow = ampShow = triShow = pulseShow = 0.0f;
        gateShow = false;
        return;
    }
    const float *tab = blepTables();
    auto K = [&](int i) { return (float)P.p[i] * 0.001f; };
    const auto &c1 = D.vcm[0];
    const auto &c2 = D.vcm[1];
    const float ks = 1.0f - std::exp(-1.0f / (0.005f * sr));
    /* the filter and the amplifier run at four times the rate (twice from 88.2 kHz, as it comes from 176.4 up) */
    const int OS = sr < 70000.0f ? 4 : sr < 140000.0f ? 2 : 1;
    const float osr = sr * (float)OS, isr = 1.0f / sr, wF = PI / osr, topHz = minf(20000.0f, osr * 0.23f), swK = 1.0f / (0.006f * sr);
    const float fbK = 1.0f - std::exp(-2.0f * PI * 9.0f / osr), acK = 1.0f - std::exp(-2.0f * PI * 6.5f / sr), an = D.an;
    /* not quite in octaves: each position of the two switches a little off, always the same */
    static const float OCT1[5] = {-2.1f, 1.4f, 0.0f, -1.7f, 2.6f}, OCT2[5] = {0.0f, 1.9f, -1.2f, 0.0f, -2.3f};
    const float oe1 = OCT1[P.p[P_O1OCT]] * an, oe2 = OCT2[P.p[P_O2OCT]] * an;
    const float wk = 1.0f - std::exp(-1.0f / (1.6f * sr)), fk = 1.0f - std::exp(-1.0f / (0.05f * sr));
    const int wn = (int)(2.4f * sr), fn = (int)(0.16f * sr);
    const float nzK = 1.0f - std::exp(-2.0f * PI * 7000.0f / sr), pulK = 1.0f - std::exp(-1.0f / (0.0007f * sr)), noiseG = std::sqrt(sr / 44100.0f);

    /* ---- the controls */
    const float gl = glideSeconds(K(P_GLIDE)), glK = gl > 0.0f ? 1.0f - std::exp(-4.0f / (gl * sr)) : 1.0f;
    D.fe.kA = kOf(attackSeconds(K(P_ATTACK)) * 0.9102f * c1.env, sr);
    D.fe.kD = kOf(decaySeconds(K(P_DECAY)) * 0.25f * c1.env, sr);
    D.ae.kA = kOf(0.0011f, sr);
    D.ae.kD = kOf(decaySeconds(K(P_ADECAY)) * 0.25f * c1.env, sr);
    const bool mon = P.p[P_MON] != 0, sustain = P.p[P_KIND] != 0, sync = P.p[P_SYNC] != 0, ring = P.p[P_RING] != 0;
    const float mHz = P.p[P_MSYNC] ? (float)(D.hostBpm / 60.0) * modSyncDiv(P.p[P_MFREQ], nullptr) : modHz(K(P_MFREQ));
    const float mInc = minf(mHz / sr, 0.45f);
    const int osrc = P.p[P_OSRC], o1src = P.p[P_O1SRC], fsrc = P.p[P_FSRC], trig = P.p[P_TRIG], actl = P.p[P_ACTL], asig = P.p[P_ASIG];
    const float oct1 = 12.0f * (float)(P.p[P_O1OCT] - 2);
    const bool slow = P.p[P_O2OCT] == 0;                                  /* (SUB: a modulator) */
    const float oct2 = 12.0f * (float)(P.p[P_O2OCT] - 3), key2 = P.p[P_O2KEY] ? 1.0f : 0.0f, env2 = P.p[P_O2ENV] ? 24.0f : 0.0f;
    const float br = (float)P.p[P_BEND];
    const float lv = K(P_VOL), lo2 = K(P_O2LVL);
    const int out2 = lo2 > 0.0f || D.o2lvl.b <= 1e-5f ? P.p[P_O2SRC] : D.fOut2.to;   /* (going out: with the source it had) */
    const float o2t = slow ? (float)P.p[P_O2PITCH] * 0.002f * 48.0f : pitchSemis(P.p[P_O2PITCH]);
    struct Pair { Glide2 *g; float t; };
    const Pair prs[] = {{&D.mpw, 0.03f + 0.94f * K(P_MPW)}, {&D.tune, (float)P.p[P_TUNE] * 0.004f}, {&D.omod, sq(K(P_OMOD)) * 12.0f}, {&D.oatt, sq(K(P_OATT)) * 24.0f},
                        {&D.o1mix, K(P_O1MIX)}, {&D.o1att, sq(K(P_O1ATT)) * 24.0f}, {&D.o2p, o2t}, {&D.o2mix, K(P_O2MIX)},
                        {&D.m1, K(P_MIX1)}, {&D.m2, K(P_MIX2)}, {&D.m3, ring ? 1.25f * K(P_MIX3) : sq(K(P_MIX3))},
                        {&D.cut, K(P_CUT)}, {&D.res, K(P_RES)}, {&D.fenv, K(P_FENV) * 8.5f}, {&D.fmod, sq(K(P_FMOD)) * 4.5f}, {&D.fatt, sq(K(P_FATT)) * 6.0f},
                        {&D.avel, K(P_AVEL)}, {&D.vol, lv * lv * 1.35f}, {&D.emix, K(P_EMIX)}, {&D.hmix, K(P_HMIX)}, {&D.o2lvl, lo2 * lo2 * 0.8f},
                        {&D.wheel, D.mod}, {&D.bendS, D.bend}, {&D.press, D.at}, {&D.cc, D.cc74},
                        {&D.monG, mon ? 1.0f : 0.0f}, {&D.wave2, P.p[P_O2WAVE] ? 1.0f : 0.5f}, {&D.fkeyS, P.p[P_FKEY] ? 1.0f / 12.0f : 0.0f}, {&D.fvelS, P.p[P_FVEL] ? 4.0f : 0.0f}};
    const float t60 = 0.5f * std::pow(16.0f, K(P_HSIZE)), rep = 0.96f * K(P_EREP);
    if (D.asleep) {                                                       /* (woken: the controls are where they were turned to meanwhile) */
        for (auto &q : prs) q.g->init = false;
        D.t60S.init = D.repS.init = false;
        D.fOsc.snap(osrc); D.fO1.snap(o1src); D.fVcf.snap(fsrc); D.fCtl.snap(actl); D.fSig.snap(asig); D.fOut2.snap(out2); D.fRing.snap(ring);
        D.wasE = K(P_EMIX); D.wasH = K(P_HMIX); D.wasV = lv * lv * 1.35f;
        D.echoT = echoSeconds(K(P_ETIME));
        D.asleep = false;
    }
    for (auto &q : prs) q.g->to(q.t);
    D.t60S.to(t60);
    D.repS.to(rep);
    const float wantT = echoSeconds(K(P_ETIME));
    swtd_delay_cfg_t ec = {D.echoT, 0.75f, rep, SWTD_DL_STEREO, 0, 3800.0f};
    const float slowK = 1.0f - std::exp(-1.0f / (0.06f * sr)), velK = 1.0f - std::exp(-1.0f / (0.002f * sr));
    Wave w1, w2;
    float peak = 0.0f, triPk = 0.0f;
    bool any = false;

    for (int i = 0; i < n; i++) {
        for (auto &q : prs) q.g->run(q.t, ks);
        /* it is never quite still: slow drift, a faster flutter on top, both oscillators and the cutoff each their own way */
        const float dr1 = (D.w1.run(D.rng, wk, wn) * 5.5f + D.f1.run(D.rng, fk, fn) * 1.1f) * an, dr2 = (D.w2.run(D.rng, wk, wn) * 5.5f + D.f2.run(D.rng, fk, fn) * 1.1f) * an;
        const float drc = D.wc.run(D.rng, wk, wn) * 0.035f * an;
        /* -- the mod osc: both of its waves at once */
        float tri = 0.0f, pul = 0.0f;
        const float mg = D.monG.b;
        if (mon || mg > 1e-4f) {
            D.mph += mInc;
            if (D.mph >= 1.0f) D.mph -= 1.0f;
            tri = (1.0f - 4.0f * std::fabs(D.mph - 0.5f)) * mg;
            float pp = D.mph - 0.25f;                                     /* (the pulse starts where the triangle crosses up) */
            if (pp < 0.0f) pp += 1.0f;
            const bool hi = pp < D.mpw.b;
            if (trig == TR_MOD) { if (hi && mon && !D.pulse && D.gate) D.fe.fire(); else if (!hi) D.fe.let(); }
            D.pulse = hi;
            pul = hi ? mg : 0.0f;
        } else { D.pulse = false; if (trig == TR_MOD) D.fe.let(); }
        D.pulSm += (pul - D.pulSm) * pulK;                                /* (as a level or a cutoff: without a click) */
        triPk = tri;
        any |= pul > 0.5f;
        const float fen = D.fe.tick(sustain), aen = D.ae.tick(true);
        const float white = rndF(D.rng);
        D.nzS += (white - D.nzS) * nzK;
        const float nz = D.nzS * noiseG, pink = D.pink.run(white);

        /* -- the pitch */
        D.pitch += ((float)D.note - D.pitch) * glK;
        const float p = D.pitch + D.bendS.b * br + D.tune.b;
        const float osig = D.fOsc.run(osrc, swK, [&](int k) { return k == OS_PULSE ? D.pulSm : k == OS_NOISE ? pink * 1.6f : k == OS_ENV ? fen : D.y2; });
        const float both = tri * (D.omod.b + D.wheel.b * D.wheel.b * 1.5f) + osig * D.oatt.b;
        const float s1 = D.fO1.run(o1src, swK, [&](int k) { return k == O1S_TRI ? tri : k == O1S_AUDSUB ? D.y2 : k == O1S_ENV ? fen : pink * 1.6f; });
        const float n1 = p + oct1 + both + s1 * D.o1att.b + (swtd_vcm_cents(&c1, p) + dr1 + oe1) * 0.01f;
        const float n2 = (60.0f + (p - 60.0f) * key2) + oct2 + both + D.o2p.b + env2 * fen + (swtd_vcm_cents(&c2, p) + dr2 + oe2) * 0.01f;
        /* (the ramp's reset takes its time: the higher, the flatter; and no two cycles are the same length) */
        const float lag = 0.9e-6f * an;
        float h1 = 440.0f * fexp2((n1 - 69.0f) * (1.0f / 12.0f)), h2 = slow ? 2.0f * fexp2((n2 - oct2 - 60.0f) * (1.0f / 12.0f)) : 440.0f * fexp2((n2 - 69.0f) * (1.0f / 12.0f));
        h1 *= (1.0f + D.jit1) / (1.0f + h1 * lag);
        h2 *= (1.0f + D.jit2) / (1.0f + h2 * lag);
        const float i1 = clampf(h1 * isr, 1e-7f, 0.45f), i2 = clampf(h2 * isr, 1e-7f, 0.45f);
        w2.set(D.wave2.b, 0.488f);                                        /* (no square is quite one) */
        w1.set((0.02f + 0.98f * D.o1mix.b) * 0.5f, 0.5f);                 /* (the triangle is folded from the ramp: a trace of it stays) */
        bool wr1, wr2;
        float wd1 = 0.0f, wd2 = 0.0f;
        const float o1 = D.o1.tick(tab, w1, i1, -1.0f, wr1, wd1);
        /* SYNC - and without it a trace of the same: both ramps hang on one supply, one's reset dips the other's threshold. Almost
           there, it falls with it: close tunings do not beat evenly, they lean on each other */
        const bool dip = wr1 && !slow && D.o2.ph > 1.0f - 0.0007f * an - i2 && D.o2.ph + i2 < 1.0f;
        const float top = D.o2.tick(tab, w2, i2, (sync && wr1) || dip ? wd1 : -1.0f, wr2, wd2);
        if (wr1) D.jit1 = rndF(D.rng) * 0.00045f * an;
        if (wr2) D.jit2 = rndF(D.rng) * 0.00045f * an;
        if (wr2) {
            D.subR.add(tab, -2.0f * D.subS, wd2, 0);
            D.subS = -D.subS;
            if (trig == TR_AUDSUB) { if (D.subS > 0.0f) { if (D.gate) D.fe.fire(); } else D.fe.let(); }
        }
        const float sub = D.subR.out(D.subS), mx = D.o2mix.b;
        const float o2 = minf(1.0f, 2.0f * mx) * top + minf(1.0f, 2.0f * (1.0f - mx)) * sub * 0.8f;
        D.y1 = o1;
        D.y2 = o2;

        /* -- the mixer; the ring at twice the rate, its sums kept from folding */
        const float third = D.fRing.run(ring, swK, [&](int k) {
            if (!k) return nz * 1.3f;
            float a0, a1, b0, b1;
            D.ra.up(o1, a0, a1);
            D.rb.up(o2, b0, b1);
            return D.ra.down(a0 * b0, a1 * b1);
        });
        /* no buffers in front of the filter: each source through its capacitor and its resistor onto one point, where all of them
           load each other */
        const float x = (D.m1.b * D.c1.run(o1, acK) + D.m2.b * D.c2.run(o2, acK) + D.m3.b * D.c3.run(third, acK)) / (0.62f + 0.19f * (D.m1.b + D.m2.b + D.m3.b)) * 1.42f + nz * 0.0011f;

        /* -- the filter's controls */
        const float fs = D.fVcf.run(fsrc, swK, [&](int k) { return k == FS_PULSE ? D.pulSm : k == FS_AUDSUB ? o2 : k == FS_AUDIO ? o1 : nz; });
        const float cut = 4.321928f + D.cut.b * 9.813781f + c1.cutoff + drc + (D.cc.b - 0.5f) * 8.0f + D.fenv.b * fen + tri * D.fmod.b + fs * D.fatt.b
                        + D.fkeyS.b * (p - 60.0f) + D.fvelS.b * (D.velSm - 0.6f) + D.press.b * 2.0f;
        const float ra = D.res.b, k = (4.45f * ra * (0.62f + 0.38f * ra)) * (1.0f + 0.6f * c1.reso), comp = 1.0f + 0.30f * k;
        const float fc = clampf(fexp2(cut), 12.0f, topHz);
        if (D.wcWas < 0.0f) D.wcWas = fc;

        /* -- the amplifier's control */
        D.velSm += (D.vel - D.velSm) * velK;
        const float vg = 1.0f - D.avel.b + D.avel.b * D.velSm * (0.4f + 0.6f * D.velSm);
        /* SUSTAIN: up with the key, its own decay after it. ENVELOPE: fired by an oscillator, only while a key lets it */
        float ctl = D.fCtl.run(actl, swK, [&](int k) {
            return k == VC_ENV ? (trig == TR_GATE ? fen : fen * aen) : k == VC_PULSE ? aen * (1.0f - mg + D.pulSm) : k == VC_TRI ? aen * (1.0f - 0.5f * mg + 0.5f * tri) : aen;
        });
        ctl *= vg * c1.level;

        /* -- both at the high rate, the controls drawn between the samples */
        float in[4], ou[4];
        {
            float a0, a1;
            D.up1.up(x, a0, a1);
            if (OS == 1) in[0] = x;
            else if (OS == 4) { D.up2a.up(a0, in[0], in[1]); D.up2a.up(a1, in[2], in[3]); }
            else { in[0] = a0; in[1] = a1; }
        }
        /* (the filter's share of what goes in, and the sources that skip it) */
        const float share = D.fSig.run(asig, swK, [](int k) { return k == VS_FILTER ? 1.0f : 0.0f; });
        const Fade fs0 = D.fSig;
        const float raw = 0.6f * (fs0.x >= 1.0f ? pickRaw(fs0.to, o1, o2, nz) : fadeRaw(fs0.from, fs0.to, fs0.x, o1, o2, nz)), os = 1.0f / (float)OS;
        for (int q = 0; q < OS; q++) {
            const float f = (float)(q + 1) * os, hz = D.wcWas + (fc - D.wcWas) * f, ct = D.ctWas + (ctl - D.ctWas) * f;
            const float y = D.lp.run(in[q], tanR(wF * hz), k, fbK);
            ou[q] = ampPair(y * comp * 0.74f * share + D.xWas + (raw - D.xWas) * f, ct);
        }
        D.wcWas = fc;
        D.ctWas = ctl;
        D.xWas = raw;
        const float a = D.cv.run((OS == 1 ? ou[0] : OS == 4 ? D.dn1.down(D.dn2a.down(ou[0], ou[1]), D.dn2a.down(ou[2], ou[3])) : D.dn1.down(ou[0], ou[1])), acK);

        /* -- OUTPUT II: past the filter (or the amplifier once more), driven, with the key */
        float two = 0.0f;
        if (D.o2lvl.b > 1e-5f) {
            const float s2 = D.fOut2.run(out2, swK, [&](int k) { return k == O2_VCA ? a * 2.0f : vg * aen * (k == O2_AUDIO ? o1 : k == O2_AUDSUB ? o2 : nz); });
            two = (softT(s2 * 2.2f + 0.12f) - 0.1195f) * D.o2lvl.b;
        } else D.fOut2.snap(out2);
        L[i] = R[i] = a * 0.80f + two * 0.42f;
    }
    D.lp.flush();
    for (HalfBand *h : {&D.up1, &D.up2a, &D.dn1, &D.dn2a, &D.ra, &D.rb}) h->flush();
    for (Coupler *c : {&D.c1, &D.c2, &D.c3, &D.cv}) c->flush();
    if (!D.lp.sane()) panic();

    /* ---- the console, the echo, the hall, the volume, the output stage */
    if (finishOn) {
        D.finish.setContext(D.gate ? 1 : 0, D.note);
        D.finish.process(L, R, n);
    }
    for (int i = 0; i < n; i++) {
        float l = L[i], r = R[i], wl, wr, hl, hr;
        const float f = (float)(i + 1) / (float)n;
        ec.fb = D.repS.run(rep, slowK);
        /* TIME: the tape speeds up or slows down on its way there, but never so far that it chirps */
        ec.time = D.echoT += clampf(wantT - D.echoT, -1.5f * isr, 0.75f * isr);
        swtd_delay_tick(&D.echo, &ec, l, r, &wl, &wr);
        const float e = D.wasE + (D.emix.b - D.wasE) * f;
        l += wl * e * 0.9f;
        r += wr * e * 0.9f;
        D.hall.run((l + r) * 0.5f, D.t60S.run(t60, slowK), 4200.0f, hl, hr);
        const float h = D.wasH + (D.hmix.b - D.wasH) * f, v = D.wasV + (D.vol.b - D.wasV) * f;
        l = l * (1.0f - 0.35f * h) + hl * h * 1.1f;
        r = r * (1.0f - 0.35f * h) + hr * h * 1.1f;
        peak = maxf(peak, maxf(std::fabs(l), std::fabs(r)));               /* (before the volume: an echo runs out at LEVEL 0, too) */
        l *= v;
        r *= v;
        if (!D.out.run(l, r)) { panic(); std::fill(L + i, L + n, 0.0f); std::fill(R + i, R + n, 0.0f); break; }
        L[i] = l;
        R[i] = r;
    }
    D.wasE = D.emix.b;
    D.wasH = D.hmix.b;
    D.wasV = D.vol.b;
    D.hall.flush();
    D.quiet = peak < 3e-5f && !D.gate ? std::min(1 << 28, D.quiet + n) : 0;
    envShow = D.fe.v;
    ampShow = D.ae.v;
    triShow = mon ? 0.5f + 0.5f * triPk : 0.0f;
    pulseShow = any ? 1.0f : 0.0f;
    gateShow = D.gate;
}
} // namespace pap
