/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* PAPAGEI's own parts, pixel by pixel under one lamp (up and to the left): the black knob with its turned metal cap, the
 * lamps in their chrome rings, the bird in folded steel, the panel's fine black coat with
 * the lamp in it. */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace parts
{
inline juce::Colour GLOW{0xff2cf5c0};                    /* (everything that shines, all of it in the same colour at the same time) */
/* the colour at a time: mint, magenta and amber in turn, each held for a while and then drifting into the next through the
 * hues between them (never through grey). One round is GLOW_ROUND seconds */
constexpr double GLOW_ROUND = 18.0;
juce::Colour glowAt(double seconds);
const juce::Colour PRINT(0xffe4e7e8);

/* a knob as an image, (d * 1.6) square, its middle in the middle; the ribs, the pointer and the wear turn with the
 * angle, the light on the metal stays where the lamp is. metal: the cap's colour */
juce::Image knob(float d, juce::Colour metal, float angle, juce::uint32 seed, float scale);
/* a lamp in its ring; the glow ends 3.2 r from its middle */
void lamp(juce::Graphics &g, juce::Point<float> c, float r, float on);
/* the emblem: a macaw on its perch, folded from sheet steel, 108 x 376, its origin at the top left. steel: the plates;
 * light: what shines in it - the eye and the seams, on 0..1 */
void headSteel(juce::Graphics &g, juce::AffineTransform t);
void headLight(juce::Graphics &g, juce::AffineTransform t, float on);
extern const juce::Point<float> EYE;
/* the panel's coat: a fine grain that glints under the lamp */
juce::Image coat(int w, int h, float scale, juce::Colour base, float lampX, float lampY, float lampR, juce::uint32 seed);
} // namespace parts
