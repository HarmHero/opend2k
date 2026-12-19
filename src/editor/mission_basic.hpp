#pragma once
// The basic mission of 0.0.7 (spec 6.14; owner 2026-12-18 answer 1: skirmish / multiplayer maps first, a basic
// mission so units and buildings per side do something): per side the house, tech level, credits and "computer
// player on / off" (a default computer player block: the engine's own InitAI defaults, World::aiDefaults); teams
// (equal team = allies); the player's side; one rule "destroy every enemy / lose when you have nothing left" written
// as vanilla events and conditions (Base Destroyed, Units Destroyed, Mission Win, Mission Fail), so it plays in the
// original game too. An opened mission with a script of its own keeps it byte for byte: only the template we wrote
// ([OpenD2K] Script=Basic) is rewritten.

#include "editor/document.hpp"

#include <array>
#include <cstdint>

namespace d2k::editor {

struct BasicSide {
    int house = 0;          // 0 Atreides .. 7 Sandworm (bin/COLOURS order)
    int tech = 1;
    std::uint32_t credits = 0;
    bool computer = false;  // the computer player block enabled
    int team = 0;           // 0 = alone; equal non-zero teams are allies
};
struct BasicMission {
    int playerSide = 0;
    std::array<BasicSide, 8> sides{};
    bool ownScript = false;  // the mission has a script that is not our template (kept, not editable)
    int events = 0, conditions = 0;
    bool extendedScript = false;
};

std::uint8_t missionSidesInUse(const MapDocument& doc);
BasicMission readBasicMission(const MapDocument& d);
// The document's meta with the mission written into it (houses, tech, credits, allegiance from the teams, computer
// player blocks, the rule template unless the mission has its own script, SideId=). `sidesInUse` = sides that have
// objects (only they get the win / lose conditions).
DocumentMeta writeBasicMission(const MapDocument& d, const BasicMission& m, std::uint8_t sidesInUse);
// The default computer player block of a side (the engine's InitAI defaults).
std::array<std::uint8_t, 7608> defaultAiBlock(int side);

}  // namespace d2k::editor
