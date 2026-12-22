/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* PAPAGEI's parameters, module by module as they stand on the panel. Every value an integer: knobs 0..1000 (bipolar
 * -500..500, the middle 0), switches their positions, so a host automates them and a program keeps them. */
#pragma once
#include <cstdint>
#include <string>

namespace pap
{
/* the source switches, their positions in the panel's order */
enum OscSrc { OS_PULSE, OS_NOISE, OS_ENV, OS_AUDSUB };          /* oscillator controller */
enum Osc1Src { O1S_TRI, O1S_AUDSUB, O1S_ENV, O1S_NOISE };       /* audio oscillator */
enum VcfSrc { FS_PULSE, FS_AUDSUB, FS_AUDIO, FS_NOISE };        /* filter controller */
enum Trig { TR_GATE, TR_MOD, TR_AUDSUB, TR_OFF };               /* envelope generator */
enum VcaCtl { VC_SUSTAIN, VC_ENV, VC_PULSE, VC_TRI };           /* amplifier: what opens it */
enum VcaSig { VS_FILTER, VS_AUDIO, VS_AUDSUB, VS_NOISE };       /* amplifier: what goes through it */
enum Out2Src { O2_AUDIO, O2_AUDSUB, O2_NOISE, O2_VCA };
constexpr int NSRC = 4, NOCT = 5;

enum Param {
    /* MODULATION OSCILLATOR */
    P_MFREQ, P_MPW, P_MON, P_MSYNC,
    /* OSCILLATOR CONTROLLER */
    P_TUNE, P_GLIDE, P_OMOD, P_OATT, P_OSRC,
    /* AUDIO OSCILLATOR */
    P_O1OCT, P_O1MIX, P_O1ATT, P_O1SRC,
    /* AUDIO / SUBAUDIO OSCILLATOR */
    P_O2OCT, P_O2PITCH, P_O2MIX, P_SYNC, P_O2WAVE, P_O2ENV, P_O2KEY,
    /* AUDIO MIXER */
    P_MIX1, P_MIX2, P_MIX3, P_RING,
    /* VOLTAGE CONTROLLED FILTER, its controller */
    P_CUT, P_RES, P_FENV, P_FMOD, P_FKEY, P_FVEL, P_FATT, P_FSRC,
    /* ENVELOPE GENERATOR */
    P_ATTACK, P_KIND, P_DECAY, P_TRIG,
    /* VOLTAGE CONTROLLED AMPLIFIER */
    P_ADECAY, P_AVEL, P_VOL, P_ACTL, P_ASIG,
    /* ECHO, HALL */
    P_EMIX, P_ETIME, P_EREP, P_HMIX, P_HSIZE,
    /* PLAYING, OUTPUT II */
    P_BEND, P_HOLD, P_LEGATO, P_O2LVL, P_O2SRC,
    NPARAM
};

enum Kind : uint8_t { K_KNOB, K_BIPOLAR, K_CHOICE, K_ONOFF, K_NUM };

struct ParamDef {
    const char *id;            /* the host's id (stable: saved projects) */
    const char *name;          /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};
extern const ParamDef PARAMS[NPARAM];

float attackSeconds(float v01);
float decaySeconds(float v01);
float glideSeconds(float v01);
float modHz(float v01);
float modSyncDiv(int v, const char **name);            /* cycles a quarter note, MOD SYNC on */
float echoSeconds(float v01);
float cutoffHz(float v01);
float pitchSemis(int v);                               /* PITCH: fine round the middle, +-10 semitones at the ends */
/* the value as the display shows it; all (may be null): the program's other values (a synced rate, a range) */
void paramText(int p, int v, char *out, int n, const int16_t *all = nullptr);
std::string tipName(int p);

constexpr int NAME_LEN = 24;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
};
void programInit(Program &p);
} // namespace pap
