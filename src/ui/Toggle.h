/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
/* a real miniature toggle: modelled and lit as a solid beforehand (tools/toggle), here only brought to size */
#pragma once
#include <juce_graphics/juce_graphics.h>
namespace toggle
{
/* one switch with its shadow, 52 x 52 points at px pixels. way: up, down, left, right; variant 0..3 */
juce::Image cell(int way, int variant, int px);
}
