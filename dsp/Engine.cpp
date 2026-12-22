/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Engine.h"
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
            v += (1.3f - v) * kA;
            if (v >= 1.0f) { v = 1.0f; st = sustain ? HOLD : DEC; }
            if (!in && sustain) st = DEC;                                 /* (let go on the way up) */
            break;
        case HOLD: if (!in || !sustain) st = DEC; break;
        case DEC: v -= v * kD; if (v < 1e-4f) { v = 0.0f; st = IDLE; } break;
        default: break;
        }
        return v;
    }
};
inline float sq(float x) { return x * x; }
} // namespace

struct Engine::Impl {
    Osc o1, o2;
    BlRing subR{};
    float subS = 1.0f, y1 = 0, y2 = 0;                                    /* (the sub's side; the oscillators' last values: they modulate) */
    Env fe, ae;
    Ladder lp;
    HalfBand hb, ra, rb;
    bool gate = false;
    int note = 60;
    float vel = 0.8f, velSm = 0.8f, pitch = 60.0f, topS = 0, bodyS = 0, nzS = 0;
    float dr1 = 0, dr2 = 0, dw1 = 0, dw2 = 0;
    int drN = 0;
    uint32_t rng = 0x9E3779B9u;
    swtd_vcm_card_t vcm[6];
    /* the mod osc */
    float mph = 0.25f, pulSm = 0;
    bool pulse = false;
    /* the controls, eased */
    Glide2 mpw, tune, omod, oatt, o1mix, o1att, o2p, o2mix, m1, m2, m3, cut, res, fenv, fmod, fatt, avel, vol, emix, hmix, o2lvl, wheel, bendS, press, cc;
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
    d->dr1 = d->dr2 = d->dw1 = d->dw2 = 0.0f;
    d->drN = 0;
    d->mph = 0.25f;
    d->pitch = 60.0f;
    d->velSm = 0.8f;
    panic();
}
void Engine::setVcm(float amount) { swtd_vcm_make(d->vcm, 6, 1, swtd_vcm_seed("papagei"), amount); }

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
    D.latched = false;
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
    if (D.nHeld == 0) { if (prog.p[P_HOLD]) D.latched = true; else lineOff(D); return; }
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
    D.lp = Ladder();
    D.hb = D.ra = D.rb = HalfBand();
    D.o1 = Osc();
    D.o2 = Osc();
    D.subR.clear();
    D.y1 = D.y2 = D.topS = D.bodyS = D.nzS = D.pulSm = 0.0f;
    D.bend = D.mod = D.at = 0.0f;
    D.cc74 = 0.5f;
    for (Glide2 *g : {&D.mpw, &D.tune, &D.omod, &D.oatt, &D.o1mix, &D.o1att, &D.o2p, &D.o2mix, &D.m1, &D.m2, &D.m3, &D.cut, &D.res, &D.fenv, &D.fmod, &D.fatt, &D.avel, &D.vol,
                      &D.emix, &D.hmix, &D.o2lvl, &D.wheel, &D.bendS, &D.press, &D.cc}) *g = Glide2();
    swtd_delay_clear(&D.echo);
    D.hall.clear();
    D.finish.clear();
    D.out.prepare(sr);
    D.wasE = D.wasH = D.wasV = 0.0f;
    D.quiet = 1 << 28;
}
void Engine::host(bool playing, double, double bpm)
{
    if (d->hostPlaying && !playing && d->latched) { d->latched = false; lineOff(*d); }   /* (the song stops: what HOLD keeps stops with it) */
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
    const bool os2 = sr < 70000.0f;
    const float wLp = PI / (sr * (os2 ? 2.0f : 1.0f));
    const float topK = 1.0f - std::exp(-2.0f * PI * 9000.0f / sr), bodyK = 1.0f - std::exp(-2.0f * PI * 300.0f / sr);
    const float nzK = 1.0f - std::exp(-2.0f * PI * 7000.0f / sr), pulK = 1.0f - std::exp(-1.0f / (0.0007f * sr)), noiseG = std::sqrt(sr / 44100.0f);

    /* ---- the controls */
    const float gl = glideSeconds(K(P_GLIDE)), glK = gl > 0.0f ? 1.0f - std::exp(-4.0f / (gl * sr)) : 1.0f;
    D.fe.kA = kOf(attackSeconds(K(P_ATTACK)) * 0.6824f * c1.env, sr);
    D.fe.kD = kOf(decaySeconds(K(P_DECAY)) * 0.25f * c1.env, sr);
    D.ae.kA = kOf(0.0011f, sr);
    D.ae.kD = kOf(decaySeconds(K(P_ADECAY)) * 0.25f * c1.env, sr);
    const bool mon = P.p[P_MON] != 0, sustain = P.p[P_KIND] != 0, sync = P.p[P_SYNC] != 0, ring = P.p[P_RING] != 0;
    const float mHz = P.p[P_MSYNC] ? (float)(D.hostBpm / 60.0) * modSyncDiv(P.p[P_MFREQ], nullptr) : modHz(K(P_MFREQ));
    const float mInc = minf(mHz / sr, 0.45f);
    const int osrc = P.p[P_OSRC], o1src = P.p[P_O1SRC], fsrc = P.p[P_FSRC], trig = P.p[P_TRIG], actl = P.p[P_ACTL], asig = P.p[P_ASIG], out2 = P.p[P_O2SRC];
    const float oct1 = 12.0f * (float)(P.p[P_O1OCT] - 2);
    const bool slow = P.p[P_O2OCT] == 0;                                  /* (SUB: a modulator) */
    const float oct2 = 12.0f * (float)(P.p[P_O2OCT] - 3), key2 = P.p[P_O2KEY] ? 1.0f : 0.0f, env2 = P.p[P_O2ENV] ? 24.0f : 0.0f;
    const float fkey = P.p[P_FKEY] ? 1.0f / 12.0f : 0.0f, fvel = P.p[P_FVEL] ? 4.0f : 0.0f, br = (float)P.p[P_BEND];
    const float lv = K(P_VOL), lo2 = K(P_O2LVL);
    const float o2t = slow ? (float)P.p[P_O2PITCH] * 0.002f * 48.0f : pitchSemis(P.p[P_O2PITCH]);
    struct Pair { Glide2 *g; float t; };
    const Pair prs[] = {{&D.mpw, 0.03f + 0.94f * K(P_MPW)}, {&D.tune, (float)P.p[P_TUNE] * 0.004f}, {&D.omod, sq(K(P_OMOD)) * 12.0f}, {&D.oatt, sq(K(P_OATT)) * 24.0f},
                        {&D.o1mix, K(P_O1MIX)}, {&D.o1att, sq(K(P_O1ATT)) * 24.0f}, {&D.o2p, o2t}, {&D.o2mix, K(P_O2MIX)},
                        {&D.m1, 0.55f * K(P_MIX1)}, {&D.m2, 0.55f * K(P_MIX2)}, {&D.m3, ring ? 0.9f * K(P_MIX3) : 0.5f * sq(K(P_MIX3))},
                        {&D.cut, K(P_CUT)}, {&D.res, K(P_RES)}, {&D.fenv, K(P_FENV) * 8.5f}, {&D.fmod, sq(K(P_FMOD)) * 4.5f}, {&D.fatt, sq(K(P_FATT)) * 6.0f},
                        {&D.avel, K(P_AVEL)}, {&D.vol, lv * lv * 1.35f}, {&D.emix, K(P_EMIX)}, {&D.hmix, K(P_HMIX)}, {&D.o2lvl, lo2 * lo2 * 0.8f},
                        {&D.wheel, D.mod}, {&D.bendS, D.bend}, {&D.press, D.at}, {&D.cc, D.cc74}};
    for (auto &q : prs) q.g->to(q.t);
    const swtd_delay_cfg_t ec = {echoSeconds(K(P_ETIME)), 0.75f, 0.96f * K(P_EREP), SWTD_DL_STEREO, 0, 3800.0f};
    const float t60 = 0.5f * std::pow(16.0f, K(P_HSIZE)), velK = 1.0f - std::exp(-1.0f / (0.002f * sr));
    /* the two oscillators drift, each its own slow wander; a trace of it is always there */
    const float dk = 1.0f - std::exp(-1.0f / (1.2f * sr));
    Wave w1, w2;
    w2.set(P.p[P_O2WAVE] ? 1.0f : 0.5f, 0.5f);
    float peak = 0.0f, triPk = 0.0f;
    bool any = false;

    for (int i = 0; i < n; i++) {
        for (auto &q : prs) q.g->run(q.t, ks);
        if (--D.drN <= 0) { D.drN = (int)(sr * (1.5f + 1.25f * (1.0f + rndF(D.rng)))); D.dw1 = rndF(D.rng); D.dw2 = rndF(D.rng); }
        D.dr1 += (D.dw1 - D.dr1) * dk;
        D.dr2 += (D.dw2 - D.dr2) * dk;
        /* -- the mod osc: both of its waves at once */
        float tri = 0.0f, pul = 0.0f;
        if (mon) {
            D.mph += mInc;
            if (D.mph >= 1.0f) D.mph -= 1.0f;
            tri = 1.0f - 4.0f * std::fabs(D.mph - 0.5f);
            float pp = D.mph - 0.25f;                                     /* (the pulse starts where the triangle crosses up) */
            if (pp < 0.0f) pp += 1.0f;
            const bool hi = pp < D.mpw.b;
            if (trig == TR_MOD) { if (hi && !D.pulse && D.gate) D.fe.fire(); else if (!hi) D.fe.let(); }
            D.pulse = hi;
            pul = hi ? 1.0f : 0.0f;
        } else { D.pulse = false; if (trig == TR_MOD) D.fe.let(); }
        D.pulSm += (pul - D.pulSm) * pulK;                                /* (as a level or a cutoff: without a click) */
        triPk = tri;
        any |= pul > 0.5f;
        const float fen = D.fe.tick(sustain), aen = D.ae.tick(true);
        const float white = rndF(D.rng);
        D.nzS += (white - D.nzS) * nzK;
        const float nz = D.nzS * noiseG;

        /* -- the pitch */
        D.pitch += ((float)D.note - D.pitch) * glK;
        const float p = D.pitch + D.bendS.b * br + D.tune.b;
        const float osig = osrc == OS_PULSE ? D.pulSm : osrc == OS_NOISE ? nz : osrc == OS_ENV ? fen : D.y2;
        const float both = tri * (D.omod.b + D.wheel.b * D.wheel.b * 1.5f) + osig * D.oatt.b;
        const float s1 = o1src == O1S_TRI ? tri : o1src == O1S_AUDSUB ? D.y2 : o1src == O1S_ENV ? fen : nz;
        const float n1 = p + oct1 + both + s1 * D.o1att.b + (swtd_vcm_cents(&c1, p) + D.dr1 * 1.6f) * 0.01f;
        const float n2 = (60.0f + (p - 60.0f) * key2) + oct2 + both + D.o2p.b + env2 * fen + (swtd_vcm_cents(&c2, p) + D.dr2 * 1.6f) * 0.01f;
        const float i1 = clampf(440.0f * fexp2((n1 - 69.0f) * (1.0f / 12.0f)) / sr, 1e-7f, 0.45f);
        const float i2 = clampf((slow ? 2.0f * fexp2((n2 - oct2 - 60.0f) * (1.0f / 12.0f)) : 440.0f * fexp2((n2 - 69.0f) * (1.0f / 12.0f))) / sr, 1e-7f, 0.45f);
        w1.set(D.o1mix.b * 0.5f, 0.5f);
        bool wr1, wr2;
        float wd1 = 0.0f, wd2 = 0.0f;
        const float o1 = D.o1.tick(tab, w1, i1, -1.0f, wr1, wd1);
        const float top = D.o2.tick(tab, w2, i2, sync && wr1 ? wd1 : -1.0f, wr2, wd2);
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
        float third = nz * 1.3f;
        if (ring) {
            float a0, a1, b0, b1;
            D.ra.up(o1, a0, a1);
            D.rb.up(o2, b0, b1);
            third = D.ra.down(a0 * b0, a1 * b1);
        }
        const float mix = D.m1.b * o1 + D.m2.b * o2 + D.m3.b * third;
        D.topS = flushDn(D.topS + (mix - D.topS) * topK);
        D.bodyS = flushDn(D.bodyS + (D.topS - D.bodyS) * bodyK);
        const float x = D.topS + 0.22f * D.bodyS;

        /* -- the filter */
        const float fs = fsrc == FS_PULSE ? D.pulSm : fsrc == FS_AUDSUB ? o2 : fsrc == FS_AUDIO ? o1 : nz;
        const float cut = 4.321928f + D.cut.b * 9.813781f + c1.cutoff + (D.cc.b - 0.5f) * 8.0f + D.fenv.b * fen + tri * D.fmod.b + fs * D.fatt.b
                        + fkey * (p - 60.0f) + fvel * (D.velSm - 0.6f) + D.press.b * 2.0f;
        const float ra = D.res.b, rt = clampf((ra - 0.82f) * (1.0f / 0.18f), 0.0f, 1.0f);
        float kr = (4.1f * ra * (0.55f + 0.45f * ra) + 1.1f * rt * rt) * (1.0f + 2.0f * c1.reso);
        {
            float t = clampf((cut - 13.0f) * 1.1f, 0.0f, 1.0f);
            kr *= 1.0f - 0.45f * t * (2.0f - t);
            t = clampf((cut - 4.64f) * 0.8f, 0.0f, 1.0f);
            kr *= 0.55f + 0.45f * t * (2.0f - t);
        }
        const float comp = 1.0f + kr * 0.42f;
        const float g = tanR(wLp * clampf(fexp2(cut), 12.0f, 17500.0f)), ig = 1.0f / (1.0f + g), G = g * ig, G4 = 1.0f / (1.0f + kr * G * G * G * G);
        float y;
        if (os2) {
            float e0, e1;
            D.hb.up(x, e0, e1);
            e0 = D.lp.run(hot(e0), G, ig, G4, kr);
            e1 = D.lp.run(hot(e1), G, ig, G4, kr);
            y = D.hb.down(e0, e1);
        } else
            y = D.lp.run(hot(x), G, ig, G4, kr);
        y *= comp;

        /* -- the amplifier */
        D.velSm += (D.vel - D.velSm) * velK;
        const float vg = 1.0f - D.avel.b + D.avel.b * D.velSm * (0.4f + 0.6f * D.velSm);
        float ctl = aen;                                                   /* SUSTAIN: up with the key, its own decay after it */
        if (actl == VC_ENV) ctl = trig == TR_GATE ? fen : fen * aen;       /* (fired by an oscillator: only while a key lets it) */
        else if (actl == VC_PULSE) ctl = aen * (mon ? D.pulSm : 1.0f);
        else if (actl == VC_TRI) ctl = aen * (mon ? 0.5f + 0.5f * tri : 1.0f);
        const float sig = asig == VS_FILTER ? y : asig == VS_AUDIO ? 0.6f * o1 : asig == VS_AUDSUB ? 0.6f * o2 : 0.7f * nz;
        const float a = softT(sig * 0.8f) * 1.25f * ctl * vg * c1.level;
        /* -- OUTPUT II: past the filter (or the amplifier once more), driven, with the key */
        float two = 0.0f;
        if (D.o2lvl.b > 1e-5f) {
            const float s2 = out2 == O2_AUDIO ? o1 * aen : out2 == O2_AUDSUB ? o2 * aen : out2 == O2_NOISE ? nz * aen : a * 1.6f;
            two = softT(s2 * 2.2f + 0.12f) - 0.1195f;
            two *= D.o2lvl.b * (out2 == O2_VCA ? 1.0f : vg);
        }
        L[i] = R[i] = a * 1.03f + two * 0.6f;
    }
    D.lp.flush();
    D.hb.flush();
    D.ra.flush();
    D.rb.flush();

    /* ---- the console, the echo, the hall, the volume, the output stage */
    if (finishOn) {
        D.finish.setContext(D.gate ? 1 : 0, D.note);
        D.finish.process(L, R, n);
    }
    for (int i = 0; i < n; i++) {
        float l = L[i], r = R[i], wl, wr, hl, hr;
        const float f = (float)(i + 1) / (float)n;
        swtd_delay_tick(&D.echo, &ec, l, r, &wl, &wr);
        const float e = D.wasE + (D.emix.b - D.wasE) * f;
        l += wl * e * 0.9f;
        r += wr * e * 0.9f;
        D.hall.run((l + r) * 0.5f, t60, 4200.0f, hl, hr);
        const float h = D.wasH + (D.hmix.b - D.wasH) * f, v = D.wasV + (D.vol.b - D.wasV) * f;
        l = l * (1.0f - 0.35f * h) + hl * h * 1.1f;
        r = r * (1.0f - 0.35f * h) + hr * h * 1.1f;
        l *= v;
        r *= v;
        if (!D.out.run(l, r)) { panic(); std::fill(L + i, L + n, 0.0f); std::fill(R + i, R + n, 0.0f); break; }
        L[i] = l;
        R[i] = r;
        peak = maxf(peak, maxf(std::fabs(l), std::fabs(r)));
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
