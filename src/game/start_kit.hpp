#pragma once
// Ready bases (docs/map-generator.md "Ready bases"; spec 2026-12-18-map-generator-design.md 6.7, the owner's answer to
// question 5 and the "Full base" addition of 2026-12-18): a skirmish setup rule, not original. Every start (human and
// computer) begins with a base laid out from its start position instead of the MCV; the lobby's starting units still
// arrive. The levels are tables (kStartKits) so they can be tuned without touching the placer.
// The start kit travels separately from the army count (start_kit_io.hpp).

#include <cstdint>
#include <span>

namespace d2k::game {

enum class KitRole : std::uint8_t {
    Building,  // a building near the start
    Power,     // wind traps: as many as the kit's buildings need (at least `count`)
    Defence,   // a turret towards the approaches (the nearest other start, the map centre)
    Wall,      // walls beside the turrets
};

struct KitEntry {
    const char* group;  // building group name in Templates.bin ("construction_yard", "wind_trap", ...)
    KitRole role;
    std::uint8_t count;
};

struct KitLevel {
    const char* name;  // English label (tr() key)
    std::span<const KitEntry> entries;
};

// 0 MCV + army, 1 Outpost, 2 Base, 3 Full base.
inline constexpr int kStartKitLevels = 4;
const KitLevel& startKit(int level);

}  // namespace d2k::game
