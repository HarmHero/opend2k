#pragma once

#include <span>

namespace d2k::render3d {

// A render-only replacement for one template shared by several houses.
// A missing pack file or base model leaves the existing choice intact.
struct HouseUnitModel {
    int house, type = -1, model = -1;
    bool tried = false;

    bool matches(int unit, int side, std::span<const int> owners) const {
        return unit == type && type >= 0 && side >= 0 && side < int(owners.size()) && owners[side] == house;
    }

    int select(int unit, int side, std::span<const int> owners, int base) const {
        return base >= 0 && model >= 0 && matches(unit, side, owners) ? model : base;
    }
};

}  // namespace d2k::render3d
