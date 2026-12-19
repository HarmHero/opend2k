#pragma once

// The flash belongs to the displayed model during its very short life. The smoke and
// the projectile are free to travel from the original point. No simulation input.
#include "render/effect_anchors.hpp"
#include "render3d/math3d.hpp"

namespace d2k::render3d {

inline bool followVehicleFlash(Vec3& pos, Vec3& axis, const render::EffectAnchor& anchor, float ground) {
    // Effect anchors are (east, south, height above ground). The renderer is Y-up.
    const Vec3 at{anchor.x, ground + anchor.z, anchor.y}, forward{anchor.fx, anchor.fz, anchor.fy};
    const Vec3 delta = at - pos;
    // Do not move an old flash across a tile when a slot is reused or a unit is transported.
    if (!(dot(delta, delta) < 24 * 24 && dot(forward, forward) > 0.25f)) return false;
    pos = at;
    axis = normalize(forward);
    return true;
}

}  // namespace d2k::render3d
