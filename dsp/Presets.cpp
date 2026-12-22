/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Presets.h"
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
    /* the bass: a saw against a square with its sub, a few cents apart; the filter closed, a short envelope that velocity
       opens further. OUTPUT II lets a little of the sub past the filter, driven: the weight stays when the filter shuts */
    v.push_back(make("SIG Schwarzwald", {
        {P_O1OCT, 1}, {P_O1MIX, 880}, {P_O2OCT, 2}, {P_O2PITCH, 42}, {P_O2WAVE, 1}, {P_O2MIX, 420}, {P_MIX1, 800}, {P_MIX2, 700},
        {P_CUT, 300}, {P_RES, 330}, {P_FENV, 440}, {P_FKEY, 1}, {P_FVEL, 1}, {P_ATTACK, 60}, {P_DECAY, 440}, {P_ADECAY, 250}, {P_AVEL, 350},
        {P_O2LVL, 330}, {P_O2SRC, O2_AUDSUB}, {P_GLIDE, 130}, {P_LEGATO, 1}, {P_VOL, 760}}));
    /* the pad of a mono: a long line. Both oscillators breathe against each other, the mod osc's triangle in the pitch and
       slower than one hears in the filter; attack and decay in seconds, a dark echo and the hall behind it */
    v.push_back(make("SIG Morgenrot", {
        {P_MFREQ, 510}, {P_OMOD, 75}, {P_O1OCT, 2}, {P_O1MIX, 640}, {P_O2OCT, 3}, {P_O2PITCH, -52}, {P_O2MIX, 640}, {P_O2WAVE, 0}, {P_MIX1, 720}, {P_MIX2, 740},
        {P_CUT, 420}, {P_RES, 210}, {P_FENV, 250}, {P_FMOD, 160}, {P_FKEY, 1}, {P_KIND, 1}, {P_ATTACK, 740}, {P_DECAY, 760}, {P_ADECAY, 750}, {P_AVEL, 200}, {P_GLIDE, 420}, {P_LEGATO, 1},
        {P_EMIX, 260}, {P_ETIME, 700}, {P_EREP, 440}, {P_HMIX, 330}, {P_HSIZE, 640}, {P_VOL, 760}}));
    /* the lead that shows what the source switches are for: the second oscillator synced to the first and swept by the
       envelope; the audio oscillator itself, at its own rate, on the filter gives the edge a grain */
    v.push_back(make("SIG Papageno", {
        {P_MFREQ, 545}, {P_O1OCT, 2}, {P_O1MIX, 1000}, {P_O2OCT, 3}, {P_O2PITCH, 340}, {P_SYNC, 1}, {P_O2ENV, 1}, {P_O2MIX, 1000}, {P_MIX1, 330}, {P_MIX2, 800},
        {P_CUT, 560}, {P_RES, 260}, {P_FENV, 170}, {P_FKEY, 1}, {P_FATT, 260}, {P_FSRC, FS_AUDIO}, {P_ATTACK, 120}, {P_DECAY, 560}, {P_ADECAY, 380}, {P_GLIDE, 250},
        {P_EMIX, 210}, {P_ETIME, 610}, {P_EREP, 330}, {P_HMIX, 130}, {P_HSIZE, 380}, {P_VOL, 740}}));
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
