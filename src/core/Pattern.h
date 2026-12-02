#pragma once
#include "Types.h"
#include <vector>

enum class StepDiv { Eighth = 2, Sixteenth = 4, ThirtySecond = 8 }; // steps per beat

class Pattern
{
public:
    Pattern() { setLength (16); }
    void setLength (int steps);   // 8, 16, 32; keeps existing steps, new ones are rests
    int length() const { return (int) steps.size(); }
    Step& at (int i) { return steps[(size_t) i]; }
    const Step& at (int i) const { return steps[(size_t) i]; }
    bool valid (int i) const { return i >= 0 && i < length(); }

    void swap (int a, int b);
    void place (int step, int64_t slicePos); // keeps lock and edit
    void clear (int step);                   // makes it a rest; keeps lock and edit
    void toggleLock (int step);
    void resetAll();

    // Index of the slice containing pos, or -1 for a rest. Positions past the end map to the last slice.
    static int sliceIndexFor (int64_t pos, const std::vector<Slice>&);

    std::vector<Step> steps;
    bool operator== (const Pattern&) const = default;

private:
    std::vector<Step> spare; // steps beyond the current length, kept so shrinking then growing restores them
};
