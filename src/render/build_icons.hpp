#pragma once
// Which sidebar build icons the original shows greyed (Display__DrawNormalSideBarMenu 0x426e80;
// re/notes/ui.md "Strips"). Shared by the Original sidebar (ClassicSidebar) and the Enhanced one.

#include "game/world.hpp"
#include "render/art_pack.hpp"
#include "render/side_colour.hpp"

#include <string_view>
#include <vector>

namespace d2k::render {

// Enhanced production portraits. House picks the model, player colour
// tints its paint. Keep the existing house row on a missing pack frame.
struct BuildPortrait {
    int frame, colour;
};

template <class HasFrame>
inline BuildPortrait buildPortrait(int frame, int house, int colour, bool building, int behaviour, HasFrame hasFrame,
                                   std::string_view unitName = {}) {
    if (frame < 0) return {frame, house};
    if (house == ArtPack::kEmperorHouse && (building || behaviour == game::behaviour::kSardaukarDrop ||
                                              unitName == "HARKONNEN COMBAT TANK")) {
        const int variant = ArtPack::houseVariantFrame(frame);
        if (hasFrame(variant)) return {variant, colour};
    }
    return {frame, hasFrame(frame) ? colour : house};
}

inline BuildPortrait buildPortrait(const ArtPack* pack, const game::World& w, int side, int frame, bool building,
                                    int behaviour) {
    const auto& t = *w.rules().templates;
    const int unit = frame - t.firstUnitIconFrame;
    const std::string_view name = !building && unit >= 0 && unit < t.bin.unitCount ? t.bin.unitNames[unit] : "";
    return buildPortrait(frame, w.sides()[side].house, sideColour(w, side), building, behaviour,
                         [pack](int f) { return pack && pack->hasFrame(f); }, name);
}

// Palace weapons and the air strike (behaviours 4/9/10/12; the Sardaukar drop, not original) are built automatically.
inline bool specialBuildUnit(int behaviour) { return game::isPalacePower(behaviour); }

// In Original queue mode only the building in production stays bright.
inline bool buildingIconGreyed(const game::QueueState& q, int type, bool extended = false) {
    return !extended && q.active && q.type != type;
}

// Units: "busy" = some unit queue holds a unit with the same prereq1 building group and a
// non-special behaviour, or the unit itself is special. Busy and not queued itself = greyed;
// `mine` = its own queue slot (nullptr if not queued).
inline bool unitIconBusy(const game::World& w, const std::vector<game::QueueState>& queues, int type,
                         const game::QueueState** mine = nullptr, int factory = game::kNoIndex) {
    const auto& T = w.rules().templates->bin;
    const auto& ut = T.units[type];
    bool busy = specialBuildUnit(ut.specialBehavior);
    if (mine) *mine = nullptr;
    for (const auto& qs : queues) {
        if (qs.factory != factory) continue;
        const auto& qt = T.units[qs.type];
        if (qt.prereq1BuildingGroup == ut.prereq1BuildingGroup && !specialBuildUnit(qt.specialBehavior)) busy = true;
        if (qs.type == type && mine) *mine = &qs;
    }
    return busy;
}

}  // namespace d2k::render
