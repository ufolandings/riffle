#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Riffle palette, matched to the BassGen main skin.
namespace rcol
{
constexpr uint32_t window = 0xff121219, bar = 0xff17171f, panel = 0xff15151d, panelBorder = 0xff262633,
                   control = 0xff1f1f2a, controlBorder = 0xff33334a, track = 0xff2a2a3a, text = 0xffe8e8f0,
                   textDim = 0xffc4c8d8, label = 0xff9aa0b4, accent = 0xffff4fa3, accentText = 0xff14040c,
                   shuffle = accent, shuffleText = accentText, lock = 0xffffb547, fxA = 0xff5ad1ff,
                   fxB = 0xffb6ff5a, error = 0xffff6b6b, chip = 0xff23233a, chipText = 0xffc9ccff;
}

// Distinct bright colours for slices, cycled (BassGen's four accents first).
constexpr int kSlicePaletteSize = 12;
inline uint32_t sliceColourARGB (int index, int /*count*/)
{
    static constexpr uint32_t palette[kSlicePaletteSize] = {
        0xffff4fa3, 0xff5ad1ff, 0xffb6ff5a, 0xffffb547, 0xffa98bff, 0xffff7a59,
        0xff3ee8c4, 0xffffe45a, 0xffe36bff, 0xff6b8cff, 0xffff9fcf, 0xff8ff0a4 };
    const int i = index < 0 ? 0 : index % kSlicePaletteSize;
    return palette[i];
}
