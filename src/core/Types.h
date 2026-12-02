#pragma once
#include <cstdint>

enum class SliceMode { Transient, Grid, Fixed };
enum class GridDiv { Quarter = 4, Eighth = 8, Sixteenth = 16, ThirtySecond = 32 };
enum class PitchMode { KeepLength, Classic };

struct Slice
{
    int64_t start = 0, end = 0; // samples in loop, [start, end)
    int64_t length() const { return end - start; }
    bool operator== (const Slice&) const = default;
};

struct StepEdit
{
    int pitch = 0;     // semitones
    int ratchet = 1;   // 1..4
    float fadeIn = 0, fadeOut = 0; // fraction of hit length
    bool reverse = false;
    float gain = 1, sendA = 0, sendB = 0;
    bool operator== (const StepEdit&) const = default;
};

struct Step
{
    int64_t pos = -1;  // sample position in loop; < 0 = rest
    bool locked = false;
    StepEdit edit;
    bool isRest() const { return pos < 0; }
    bool operator== (const Step&) const = default;
};
