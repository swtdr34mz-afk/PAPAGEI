/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Presets.h"
#include "EnvReach.h"
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace pap
{
namespace
{
struct Set { int p, v; };
Program make(const char *name, std::initializer_list<Set> sets)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    return p;
}
std::vector<Program> build()
{
    std::vector<Program> v;
    v.push_back(make("Init Patch", {}));
    /* the bass: a saw and a square a few cents apart, the square's sub an octave under them. All three pushed into the filter,
       which is nearly shut and thrown open by a short envelope - further when hit harder. OUTPUT II lets the saw past the
       filter, driven and quiet: the growl one still hears on small speakers */
    v.push_back(make("SIG Schwarzwald", {
        {P_O1OCT, 2}, {P_O1MIX, 1000}, {P_O2OCT, 3}, {P_O2PITCH, 48}, {P_O2WAVE, 1}, {P_O2MIX, 640}, {P_MIX1, 1000}, {P_MIX2, 820},
        {P_CUT, 390}, {P_RES, 390}, {P_FENV, 580}, {P_FKEY, 1}, {P_FVEL, 1}, {P_ATTACK, 40}, {P_DECAY, 430}, {P_ADECAY, 240}, {P_AVEL, 350},
        {P_O2LVL, 480}, {P_O2SRC, O2_AUDIO}, {P_GLIDE, 130}, {P_LEGATO, 1}, {P_VOL, 780}}));
    /* the pad of a mono: a long line. Two saws lean on each other, the triangle breathes in the pitch and slower than one hears
       in the filter, noise barely there like air in front of a mouthpiece; attack and decay in seconds, a dark echo, the hall */
    v.push_back(make("SIG Morgenrot", {
        {P_MFREQ, 510}, {P_OMOD, 72}, {P_O1OCT, 2}, {P_O1MIX, 760}, {P_O2OCT, 3}, {P_O2PITCH, -56}, {P_O2MIX, 690}, {P_O2WAVE, 0}, {P_MIX1, 780}, {P_MIX2, 800}, {P_MIX3, 90},
        {P_CUT, 445}, {P_RES, 260}, {P_FENV, 270}, {P_FMOD, 150}, {P_FKEY, 1}, {P_KIND, 1}, {P_ATTACK, 730}, {P_DECAY, 760}, {P_ADECAY, 750}, {P_AVEL, 200}, {P_GLIDE, 420}, {P_LEGATO, 1},
        {P_EMIX, 260}, {P_ETIME, 700}, {P_EREP, 440}, {P_HMIX, 330}, {P_HSIZE, 640}, {P_VOL, 800}}));
    /* the lead that shows what the source switches are for: the second oscillator synced to the first and swept by the
       envelope; the audio oscillator itself, at its own rate, on the filter gives the edge a grain */
    v.push_back(make("SIG Papageno", {
        {P_MFREQ, 545}, {P_O1OCT, 2}, {P_O1MIX, 1000}, {P_O2OCT, 3}, {P_O2PITCH, 340}, {P_SYNC, 1}, {P_O2ENV, 1}, {P_O2MIX, 1000}, {P_MIX1, 420}, {P_MIX2, 900},
        {P_CUT, 565}, {P_RES, 300}, {P_FENV, 190}, {P_FKEY, 1}, {P_FATT, 250}, {P_FSRC, FS_AUDIO}, {P_ATTACK, 120}, {P_DECAY, 580}, {P_ADECAY, 380}, {P_GLIDE, 250},
        {P_EMIX, 210}, {P_ETIME, 610}, {P_EREP, 330}, {P_HMIX, 130}, {P_HSIZE, 380}, {P_VOL, 800}}));
    for (auto &p : v)   /* (made with the envelope's shorter reach: the same sound on the longer one) */
        for (int i : {(int)P_FENV}) p.p[i] = (int16_t)swtd_reach_upgrade(&ENV_REACH, (float)p.p[i]);
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace pap
