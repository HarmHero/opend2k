#pragma once

// Optional rule. Percentages are relative to the template, never compounded.
// The simulation and the rank readout both use this table.
#include <algorithm>
#include <cstdint>
#include <limits>

namespace d2k::game::veterancy {

inline constexpr int kRanks = 3;
inline constexpr int kCostsPerRank = 3;

struct Bonuses {
    int range = 0;
    int speed = 0;
    int damage = 0;
    int armour = 0;    // reduction in damage received
    int recovery = 0;  // reduction in the interval between attacks
};

// X3M's house identities (Discord). Initial balance for playtesting.
constexpr Bonuses bonuses(int house, int rank) {
    const int r = std::clamp(rank, 0, kRanks);
    switch (house) {
    case 0: return {5 * r, 2 * r, 0, 2 * r, 0};      // Atreides
    case 1: return {0, 0, 6 * r, 4 * r, 0};          // Harkonnen
    case 2: return {2 * r, 5 * r, 0, 0, 3 * r};      // Ordos
    case 3: return {0, 0, 4 * r, 3 * r, 2 * r};      // Emperor
    case 4: return {3 * r, 4 * r, 3 * r, 0, 0};      // Fremen
    case 5: return {0, 4 * r, 0, 2 * r, 3 * r};      // Smugglers
    case 6: return {0, 2 * r, 4 * r, 0, 3 * r};      // Mercenaries
    default: return {};
    }
}

// Keep positive intervals and damage positive. All arithmetic has a fixed
// rounding rule on every peer, including when a mod uses a large base value.
constexpr std::uint32_t adjust(std::uint32_t base, int percent) {
    if (!base || !percent) return base;
    const auto value = (std::uint64_t(base) * (100 + percent) + 50) / 100;
    return std::uint32_t(std::clamp<std::uint64_t>(value, 1, std::numeric_limits<std::uint32_t>::max()));
}

// The last representable search leg in the target spiral is 255.
// A bonus must never extend a search past that leg, even in a mod.
constexpr std::uint32_t reach(std::uint32_t base, int percent) {
    constexpr std::uint32_t maxReach = (255 - 1) * 16 - 1;
    return percent ? std::min(adjust(base, percent), maxReach) : base;
}

}  // namespace d2k::game::veterancy
