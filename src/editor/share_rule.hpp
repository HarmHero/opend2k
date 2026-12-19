#pragma once
// "Is this still an original map?" (spec 6.15 rule 2; owner 2026-12-18, answer 3b as changed by the owner the same
// day): a .MAP of the same size as an original map is compared with it tile by tile (the cells' tile and special
// words). MORE than 95 % of the cells unchanged (strictly greater) = still the original: it is never offered for
// sharing or sent in a lobby. Up to 95 % unchanged (inclusive) = the player's own map. Exact copies are never sent
// either (the joiner uses its own file; formats/content_manifest). The test reads only the cells - never BasedOn= or
// any other text, so editing the .ini cannot get around it.
// This is a technical guard chosen by the owner, not a legal judgement.

#include "formats/map.hpp"

#include <string>

namespace d2k::editor {

// The share of cells that must CHANGE for a copy of an original map to count as the player's own: more than 95 %
// unchanged is refused.
constexpr int kNearCopyUnchangedPercent = 95;

struct CopyCheck {
    bool sameSize = false;
    long cells = 0, unchanged = 0;
    bool refused = false;   // unchanged * 100 > cells * kNearCopyUnchangedPercent
    int changedPercent = 0; // rounded down, for the message
    int neededPercent = 0;  // 100 - kNearCopyUnchangedPercent
};

// Compares `map` with `original` cell by cell (tile word and special). Different sizes: not a copy (refused false).
CopyCheck compareWithOriginal(const formats::MapFile& map, const formats::MapFile& original);
// The map against every original map of the same size in the player's data folder (maps/ and Missions/, original
// names only: formats::isOriginalGameFileName): the check with the highest unchanged share. `original` = its name.
CopyCheck checkAgainstOriginals(const formats::MapFile& map, const std::string& dataDir, std::string* original = nullptr);

// The player's message for a refused map ("You changed %d%% of this map; change at least %d%% to share it."), in
// English (a trf pattern + its numbers: the caller translates).
const char* nearCopyMessagePattern();

}  // namespace d2k::editor
