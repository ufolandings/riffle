#pragma once
#include "Pattern.h"
#include "SliceFeatures.h"
#include <optional>

class Shuffler
{
public:
    // Rewrites every unlocked step. Locked steps keep slice, lock and edits.
    void shuffle (Pattern&, const std::vector<Slice>&, const std::vector<SliceFeatures>&, uint32_t seed);
    bool undo (Pattern&); // one level; false if there is nothing to undo
    void forgetUndo() { previous.reset(); }

private:
    std::optional<std::vector<Step>> previous;
};
