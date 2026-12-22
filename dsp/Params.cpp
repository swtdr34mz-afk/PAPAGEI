/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Params.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace pap
{
static const char *const ONOFF[] = {"Off", "On"};
static const char *const OSRC[] = {"Mod Osc Pulse", "Noise", "Envelope", "Audio/Sub Osc"};
static const char *const O1SRC[] = {"Mod Osc Triangle", "Audio/Sub Osc", "Envelope", "Noise"};
static const char *const FSRC[] = {"Mod Osc Pulse", "Audio/Sub Osc", "Audio Osc", "Noise"};
static const char *const TRIG[] = {"Gate", "Mod Osc", "Audio/Sub Osc", "Off"};
static const char *const ACTL[] = {"Sustain", "Envelope", "Mod Osc Pulse", "Mod Osc Triangle"};
static const char *const ASIG[] = {"Filter", "Audio Osc", "Audio/Sub Osc", "Noise"};
static const char *const O2SRC[] = {"Audio Osc", "Audio/Sub Osc", "Noise", "VCA"};
static const char *const OCT1[] = {"0", "+1", "+2", "+3", "+4"};
static const char *const OCT2[] = {"Sub", "0", "+1", "+2", "+3"};
static const char *const WAVE[] = {"Saw", "Square"};
static const char *const NOISE[] = {"Noise", "Ring Mod"};
static const char *const KINDS[] = {"Attack / Decay", "With Sustain"};

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define BI(id, nm, def) {id, nm, -500, 500, def, K_BIPOLAR, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define OO(id, nm, def) {id, nm, 0, 1, def, K_ONOFF, ONOFF}

/* (the defaults are the INIT PATCH: what a plugin just opened plays) */
const ParamDef PARAMS[NPARAM] = {
    KN("mfreq", "Mod Osc Frequency", 560), KN("mpw", "Mod Osc Pulsewidth", 500), OO("mon", "Mod Osc On", 1), OO("msync", "Mod Osc Sync", 0),
    BI("tune", "Tune", 0), KN("glide", "Glide", 0), KN("omod", "Osc Modulation", 0), KN("oatt", "Osc Attenuator", 0), CH("osrc", "Osc Source", NSRC, OS_PULSE, OSRC),
    CH("o1oct", "Audio Osc Octave", NOCT, 2, OCT1), KN("o1mix", "Audio Osc Waveform", 1000), KN("o1att", "Audio Osc Attenuator", 0), CH("o1src", "Audio Osc Source", NSRC, O1S_TRI, O1SRC),
    CH("o2oct", "Sub Osc Octave", NOCT, 3, OCT2), BI("o2pitch", "Sub Osc Pitch", 45), KN("o2mix", "Sub Osc Waveform Mix", 1000), OO("sync", "Osc Sync", 0),
    CH("o2wave", "Sub Osc Wave", 2, 0, WAVE), OO("o2env", "Sub Osc Envelope", 0), OO("o2key", "Sub Osc Key CV", 1),
    KN("mix1", "Audio Osc Level", 750), KN("mix2", "Sub Osc Level", 0), KN("mix3", "Noise Level", 0), CH("ring", "Ring Mod", 2, 0, NOISE),
    KN("cut", "Cutoff Frequency", 640), KN("res", "Resonance", 120), KN("fenv", "Filter Envelope Amount", 300), KN("fmod", "Filter Modulation", 0),
    OO("fkey", "Filter Key CV", 0), OO("fvel", "Filter Velocity CV", 0), KN("fatt", "Filter Attenuator", 0), CH("fsrc", "Filter Source", NSRC, FS_PULSE, FSRC),
    KN("attack", "Attack Time", 0), CH("kind", "Kind Of Envelope", 2, 0, KINDS), KN("decay", "Decay Time", 480), CH("trig", "Trigger Input", NSRC, TR_GATE, TRIG),
    KN("adecay", "VCA Decay Time", 260), KN("avel", "Velocity Amount", 400), KN("vol", "Output Level", 720), CH("actl", "VCA Control Input", NSRC, VC_SUSTAIN, ACTL), CH("asig", "VCA Signal Input", NSRC, VS_FILTER, ASIG),
    KN("emix", "Echo Mix", 0), KN("etime", "Echo Time", 560), KN("erep", "Echo Repeats", 380), KN("hmix", "Hall Mix", 0), KN("hsize", "Hall Size", 450),
    {"bend", "Pitch Bend Range", 0, 12, 2, K_NUM, nullptr}, OO("hold", "Hold", 0), OO("legato", "Legato", 0), KN("o2lvl", "Output II Level", 0), CH("o2src", "Output II Source", NSRC, O2_AUDSUB, O2SRC),
};

static float expo(float a, float b, float v) { return a * std::pow(b / a, std::clamp(v, 0.0f, 1.0f)); }
float attackSeconds(float v) { return expo(0.0015f, 8.0f, v); }
float decaySeconds(float v) { return expo(0.012f, 16.0f, v); }
float glideSeconds(float v) { return v <= 0.0005f ? 0.0f : expo(0.006f, 4.0f, v); }
float modHz(float v) { return expo(0.05f, 250.0f, v); }
float echoSeconds(float v) { return expo(0.04f, 1.6f, v); }
float cutoffHz(float v) { return expo(20.0f, 18000.0f, v); }
float pitchSemis(int v) { const float x = std::clamp((float)v * 0.002f, -1.0f, 1.0f); return 10.0f * x * std::fabs(x); }
float modSyncDiv(int v, const char **name)
{
    static const char *const N[16] = {"8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2 Dot", "1/2", "1/4 Dot", "1/4", "1/8 Dot", "1/4 Trip", "1/8", "1/8 Trip", "1/16", "1/16 Trip", "1/32", "1/64"};
    static const float D[16] = {1 / 32.0f, 1 / 16.0f, 1 / 8.0f, 0.25f, 1 / 3.0f, 0.5f, 2 / 3.0f, 1, 4 / 3.0f, 1.5f, 2, 3, 4, 6, 8, 16};
    const int i = std::clamp(v * 16 / 1001, 0, 15);
    if (name) *name = N[i];
    return D[i];
}

void paramText(int p, int v, char *out, int len, const int16_t *all)
{
    const size_t n = (size_t)len;
    if (p < 0 || p >= NPARAM) { std::snprintf(out, n, "%d", v); return; }
    const ParamDef &d = PARAMS[p];
    v = std::clamp(v, d.lo, d.hi);
    const float k = (float)v * 0.001f;
    auto secs = [&](float s) {
        if (s < 0.01f) std::snprintf(out, n, "%.1f ms", (double)(s * 1000));
        else if (s < 1.0f) std::snprintf(out, n, "%.0f ms", (double)(s * 1000));
        else std::snprintf(out, n, "%.1f s", (double)s);
    };
    auto hz = [&](float f) {
        if (f < 10.0f) std::snprintf(out, n, "%.2f Hz", (double)f);
        else if (f < 1000.0f) std::snprintf(out, n, "%.0f Hz", (double)f);
        else std::snprintf(out, n, "%.1f kHz", (double)(f * 0.001f));
    };
    switch (p) {
    case P_MFREQ:
        if (all && all[P_MSYNC]) { const char *nm = ""; modSyncDiv(v, &nm); std::snprintf(out, n, "%s", nm); }
        else hz(modHz(k));
        return;
    case P_MPW: std::snprintf(out, n, "%.0f %%", (double)(3.0f + 94.0f * k)); return;
    case P_TUNE: std::snprintf(out, n, "%+.0f ct", (double)v * 0.4); return;
    case P_GLIDE: if (v == 0) std::snprintf(out, n, "Off"); else secs(glideSeconds(k)); return;
    case P_ATTACK: secs(attackSeconds(k)); return;
    case P_DECAY: case P_ADECAY: secs(decaySeconds(k)); return;
    case P_ETIME: secs(echoSeconds(k)); return;
    case P_CUT: hz(cutoffHz(k)); return;
    case P_BEND: std::snprintf(out, n, "+-%d", v); return;
    case P_O2PITCH: {
        if (all && all[P_O2OCT] == 0) { hz(2.0f * std::exp2((float)v * 0.008f)); return; }   /* (SUB: its speed, at middle C) */
        const float s = pitchSemis(v);
        if (std::fabs(s) < 1.0f) std::snprintf(out, n, "%+.0f ct", (double)(s * 100));
        else std::snprintf(out, n, "%+.2f st", (double)s);
        return;
    }
    default: break;
    }
    if (d.kind == K_CHOICE || d.kind == K_ONOFF) std::snprintf(out, n, "%s", d.choice[v]);
    else if (d.kind == K_NUM) std::snprintf(out, n, "%d", v);
    else std::snprintf(out, n, "%.1f", (double)v * 0.01);             /* (0..10, as printed round the knobs) */
}
std::string tipName(int p)
{
    std::string s = p >= 0 && p < NPARAM ? PARAMS[p].name : "";
    for (auto &c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}
void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
}
} // namespace pap
