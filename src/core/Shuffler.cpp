#include "Shuffler.h"
#include <random>
#include <algorithm>

void Shuffler::shuffle (Pattern& p, const std::vector<Slice>& slices, const std::vector<SliceFeatures>& feats, uint32_t seed)
{
    if (slices.empty()) return;
    previous = p.steps;
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const size_t n = slices.size();

    float maxCentroid = 1e-6f, maxLen = 1e-6f;
    for (auto& f : feats) { maxCentroid = std::max (maxCentroid, f.centroidHz); maxLen = std::max (maxLen, f.lengthSec); }

    std::vector<float> downW (n, 1.0f), offW (n, 1.0f);
    for (size_t i = 0; i < n && i < feats.size(); ++i)
    {
        const auto& f = feats[i];
        downW[i] = 0.2f + f.rms * f.lowRatio * 3.0f;
        offW[i] = 0.2f + (f.centroidHz / maxCentroid) * (1.0f - f.lengthSec / maxLen) * 2.0f;
    }

    for (int i = 0; i < p.length(); ++i)
    {
        auto& step = p.at (i);
        if (step.locked) continue;
        step.edit = StepEdit {};
        if (i == 0) { step.pos = slices[0].start; continue; }

        const bool down = (i % 4 == 0);
        if (uni (rng) < (down ? 0.08f : 0.18f)) { step.pos = -1; continue; }

        auto weights = down ? downW : offW;
        // No slice more than three times in a row.
        if (i >= 3)
        {
            const int64_t a = p.at (i - 1).pos;
            if (a >= 0 && p.at (i - 2).pos == a && p.at (i - 3).pos == a)
            {
                const int idx = Pattern::sliceIndexFor (a, slices);
                if (n > 1 && idx >= 0) weights[(size_t) idx] = 0.0f;
            }
        }
        std::discrete_distribution<size_t> pick (weights.begin(), weights.end());
        step.pos = slices[pick (rng)].start;
    }
}

bool Shuffler::undo (Pattern& p)
{
    if (! previous) return false;
    p.steps = *previous;
    previous.reset();
    return true;
}
