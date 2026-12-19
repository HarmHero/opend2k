#pragma once
// Named anchor points of 3D models for the Modern effects (docs/3d-models.md "Anchors"): in
// Graphics: 3D with models, effects that leave a part of an object (the refinery's flue tops,
// later barrel tips) take the model's anchor positions instead of the offsets measured on the 2D
// art. Enhanced also uses the exact pose of vehicles drawn on its model sheet.
// Flat frames keep their pack placement. Render-only.

#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace d2k::game {
class World;
}

namespace d2k::render {

struct EffectAnchor {
    float x = 0, y = 0;  // ground point (world px, the particles' x / y)
    float z = 0;         // height above the terrain at (x, y) (the particles' z)
    float size = 1;      // the anchor's size factor (node scale / models.ini), 1 = normal
    // The anchor's forward axis (the model's -z through the object's pose this frame: facing, terrain tilt, the
    // vehicle motion's pitch / roll; the turret's turn for an anchor on the turret) as a unit vector (ground x / y,
    // up); all 0 = not known (2D: the facing gives it). Headlight beams leave the lamps along it.
    float fx = 0, fy = 0, fz = 0;
};

// A single animated vehicle attachment, valid for the duration of a flash.
struct FlashSource {
    std::int16_t unit = -1;
    std::uint8_t side = 0, type = 0;
    // Zero markers selects the existing single fx_muzzle point. Otherwise the
    // model opts in with an oriented fx_flash_N for each point, in the same order.
    std::uint8_t slot = 0, markers = 0;
};

inline bool hasFlashAxis(const EffectAnchor& a) {
    return a.fx * a.fx + a.fz * a.fz + a.fy * a.fy > 0.25f;
}

inline bool pairedFlashMarkers(const std::vector<EffectAnchor>& points) {
    return points.size() == 2 && hasFlashAxis(points[0]) && hasFlashAxis(points[1]);
}

inline const EffectAnchor* vehicleFlashPoint(const std::vector<EffectAnchor>& points, const FlashSource& src) {
    const std::size_t count = src.markers ? src.markers : 1;
    if (points.size() != count || src.slot >= count) return nullptr;
    const auto& a = points[src.slot];
    return hasFlashAxis(a) ? &a : nullptr;
}

// Enhanced draws y - z. Project the posed bore in that same plane and
// keep the flash's *base* on the muzzle as the gun moves under it.
inline bool followProjectedFlash(float& x, float& y, float& z, float& angle, const EffectAnchor& a, float offset) {
    const float dx = a.x - x, dy = a.y - y, dz = a.z - z;
    const float sy = a.fy - a.fz, len = std::hypot(a.fx, sy);
    if (!(dx * dx + dy * dy + dz * dz < 24 * 24 && len > .001f)) return false;
    x = a.x + a.fx * offset / len;
    y = a.y + sy * offset / len;
    z = a.z;
    angle = std::atan2(sy, a.fx);
    return true;
}

class EffectAnchors {
public:
    virtual ~EffectAnchors() = default;
    // Keep an underground wake from racing away from the animal while its
    // head and body are still above ground. Only a 3D view can supply one.
    virtual bool wormSurfaced(int /*side*/, int /*unit*/) const { return false; }
    virtual bool liveVehicle(int /*side*/, int /*unit*/) const { return false; }
    // The anchors whose name starts with `prefix` (in name order) of the model drawn for building
    // `building` / unit `unit` of `side`; false when it has no model or no such anchor.
    virtual bool buildingAnchors(const game::World& w, int side, int building, std::string_view prefix,
                                 std::vector<EffectAnchor>& out) const = 0;
    virtual bool unitAnchors(const game::World& w, int side, int unit, std::string_view prefix,
                             std::vector<EffectAnchor>& out) const = 0;
    // The top surface of the model drawn for building `building` near ground point (gx, gy) (world
    // px): (gx, gy) moves to the nearest point within a few px where the model stands tall (its roof,
    // a tank, a chimney - not the low apron), z = that surface's height above the terrain there.
    // Effects that sit ON a building (fires) use it; false = no model (2D, sprite cards).
    virtual bool buildingSurface(const game::World& /*w*/, int /*side*/, int /*building*/, float& /*gx*/, float& /*gy*/,
                                 float& /*z*/) const {
        return false;
    }
    // models.ini switches of a redesigned building type (docs/3d-models.md "models.ini"):
    // `overlay = off` - the original animation overlay (painted for the 1998 art) is not drawn over
    // the redesigned art; `glow = blink` - its emissive surfaces blink in the rhythm of that overlay
    // (render::buildingGlow). False for a type drawn with the original art.
    virtual bool buildingOverlayOff(int /*buildingType*/) const { return false; }
    // (an int: 0 steady, 1 blink, 2 `glow = pulse` - a smooth swell once per overlay cycle)
    virtual int buildingGlowBlink(int /*buildingType*/) const { return 0; }
    // `overlay = keep`: the pack's own overlay frames stay drawn next to the fx_weld flashes (the repair pad).
    virtual bool buildingOverlayKeep(int /*buildingType*/) const { return false; }
};

}  // namespace d2k::render
