/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PAPAGEI) */
#include "Toggle.h"
#include "Look.h"
namespace toggle
{
juce::Image cell(int way, int variant, int px)
{
    constexpr int C = 208;                                                 /* (a cell of the sheet) */
    juce::Image sheet = rvui::toggleSheet();
    juce::Image out(juce::Image::ARGB, px, px, true, juce::SoftwareImageType());
    if (!sheet.isValid()) return out;
    const juce::Image::BitmapData in(sheet, way * C, variant * C, C, C, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData to(out, juce::Image::BitmapData::writeOnly);
    const float k = (float)C / (float)px;
    /* each pixel the mean of all it covers (the sheet is four times the size: a plain resize would flicker) */
    for (int y = 0; y < px; y++)
        for (int x = 0; x < px; x++) {
            const float x0 = (float)x * k, x1 = x0 + k, y0 = (float)y * k, y1 = y0 + k;
            float s[4] = {}, all = 0.0f;
            for (int j = (int)y0; j < juce::jmin(C, (int)std::ceil(y1)); j++)
                for (int i = (int)x0; i < juce::jmin(C, (int)std::ceil(x1)); i++) {
                    const float w = (juce::jmin(x1, (float)i + 1.0f) - juce::jmax(x0, (float)i)) * (juce::jmin(y1, (float)j + 1.0f) - juce::jmax(y0, (float)j));
                    if (w <= 0.0f) continue;
                    const auto &p = *reinterpret_cast<const juce::PixelARGB *>(in.getPixelPointer(i, j));   /* (premultiplied: the edges stay clean) */
                    s[0] += w * p.getAlpha(); s[1] += w * p.getRed(); s[2] += w * p.getGreen(); s[3] += w * p.getBlue();
                    all += w;
                }
            const float n = 1.0f / juce::jmax(1e-6f, all);
            auto b = [&](int c) { return (juce::uint8)juce::jlimit(0, 255, juce::roundToInt(s[c] * n)); };
            reinterpret_cast<juce::PixelARGB *>(to.getPixelPointer(x, y))->setARGB(b(0), b(1), b(2), b(3));
        }
    return out;
}
} // namespace toggle
