#include "Pattern.h"
#include <algorithm>

void Pattern::setLength (int n)
{
    n = std::clamp (n, 1, 64);
    std::vector<Step> all = steps;
    all.insert (all.end(), spare.begin(), spare.end());
    if ((int) all.size() < n) all.resize ((size_t) n);
    steps.assign (all.begin(), all.begin() + n);
    spare.assign (all.begin() + n, all.end());
}

void Pattern::swap (int a, int b)
{
    if (valid (a) && valid (b)) std::swap (steps[(size_t) a], steps[(size_t) b]);
}

void Pattern::place (int step, int64_t slicePos)
{
    if (valid (step)) steps[(size_t) step].pos = slicePos;
}

void Pattern::clear (int step)
{
    if (valid (step)) steps[(size_t) step].pos = -1;
}

void Pattern::toggleLock (int step)
{
    if (valid (step)) steps[(size_t) step].locked = ! steps[(size_t) step].locked;
}

void Pattern::resetAll()
{
    for (auto& s : steps) s = Step {};
    spare.clear();
}

int Pattern::sliceIndexFor (int64_t pos, const std::vector<Slice>& slices)
{
    if (pos < 0 || slices.empty()) return -1;
    auto it = std::upper_bound (slices.begin(), slices.end(), pos, [] (int64_t p, const Slice& s) { return p < s.start; });
    if (it == slices.begin()) return 0;
    return (int) std::distance (slices.begin(), it) - 1;
}
