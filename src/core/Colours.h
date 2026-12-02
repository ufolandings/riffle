#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Riffle palette (see design doc "Visual style").
namespace rcol
{
constexpr uint32_t window = 0xff111216, panel = 0xff1a1c22, panelBorder = 0xff2a2d35, control = 0xff22252d,
                   controlBorder = 0xff343843, text = 0xffd8d9de, label = 0xff8a8d96, accent = 0xff9fe1cb,
                   shuffle = 0xff1d9e75, shuffleText = 0xff04342c, lock = 0xfffac775, fxA = 0xffed93b1,
                   fxB = 0xff85b7eb, error = 0xfff09595;
}

// Colour for slice `index` of `count`: hue 330° → 160°, saturation 65 %, lightness 68 %.
inline uint32_t sliceColourARGB (int index, int count)
{
    const float t = count > 1 ? std::clamp ((float) index / (float) (count - 1), 0.0f, 1.0f) : 0.0f;
    const float h = 330.0f - t * 170.0f, s = 0.65f, l = 0.68f;
    const float c = (1 - std::abs (2 * l - 1)) * s, x = c * (1 - std::abs (std::fmod (h / 60.0f, 2.0f) - 1)), m = l - c / 2;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
    auto to8 = [m] (float v) { return (uint32_t) std::lround (std::clamp (v + m, 0.0f, 1.0f) * 255.0f); };
    return 0xff000000u | (to8 (r) << 16) | (to8 (g) << 8) | to8 (b);
}
