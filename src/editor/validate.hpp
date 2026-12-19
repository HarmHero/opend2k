#pragma once
// Validation (spec 6.12): pure functions over a document; each result is an Issue {severity, English pattern,
// arguments, place}. A map with errors saves as a draft (Playable=No: not listed in Skirmish or the lobby, owner
// 2026-12-18) and cannot be tested.
//
// The shared playability rows (deploy, one land, room) follow the generator spec's definitions (6.10); they live
// here until `mapgen::check` exists (branch generator-007), which then takes them over - there are never two versions.

#include "editor/codec.hpp"
#include "editor/document.hpp"
#include "editor/kit.hpp"
#include "editor/ui_model.hpp"

#include <vector>

namespace d2k::editor {

struct ValidationInput {
    const MapDocument* doc = nullptr;
    const TilesetKit* kit = nullptr;
    const SpecialTable* specials = nullptr;
    const formats::Templates* templates = nullptr;  // building footprints (optional)
    int maxSide = kClassicMax;  // what this build saves / plays (the size policy)
};

struct ValidationResult {
    std::vector<Issue> issues;
    int errors = 0, warnings = 0;
    bool playable() const { return errors == 0; }
};

// `full` = the slower whole-map checks too (flood fills); cheap checks only otherwise.
ValidationResult validate(const ValidationInput& in, bool full = true);

// The shared rows on their own (tests).
constexpr int kMinRoomCells = 150;       // buildable cells joined to a start (the smallest original map has 159)
constexpr int kRoomBlock = 6;            // a buildable 6 x 6 block inside that room
int roomAt(const MapDocument& d, const TilesetKit& kit, int x, int y, bool* hasBlock = nullptr);
bool canDeployAt(const MapDocument& d, const TilesetKit& kit, int x, int y);
// Whether every start lies in one area vehicles can cross (4-neighbour steps over drivable cells).
bool startsConnected(const MapDocument& d, const TilesetKit& kit);

}  // namespace d2k::editor
