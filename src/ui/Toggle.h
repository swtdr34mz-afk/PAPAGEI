/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI; from HERRIN) */
/* a real miniature toggle: chrome nut, washer, threaded bushing, the bat with its round tip */
#pragma once
#include <juce_graphics/juce_graphics.h>
namespace toggle
{
void toggleMount(juce::Graphics &g, juce::Point<float> c, float nut, juce::uint32 variant);
void toggleBat(juce::Graphics &g, juce::Point<float> c, juce::Point<float> tilt, float length, juce::uint32 variant);
}
