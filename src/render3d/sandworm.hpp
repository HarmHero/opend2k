#pragma once
// Epic sandworm. A render-only breach over the real, instantaneous game::WormMeal.
// World pixels, y up, everything relative to the sand at the point of the strike.
// The body, rider, falling sand and lightning use the same moving coordinate frame.

#include "game/world.hpp"
#include "render3d/math3d.hpp"

#include <cstdint>
#include <vector>

namespace d2k::render3d::sandworm {

constexpr float kDuration = 3.85f;
// The lower jaw takes the load here. Fragments, power loss and flash share this clock.
constexpr float kImpact = 1.075f;
struct Strike {
    game::WormMeal meal;
    Vec3 dir;  // the horizontal direction of the bend, fixed at birth even as the camera moves
    float age = 0;
    std::uint32_t seed = 0;
    bool visibleVictim = false;
    float nearSide = 1;  // side of the first surface discharge, chosen once
    bool retreating = false;  // accelerate a dive when the next meal is already waiting
};

class Sequence {
public:
    void update(const game::World& w, int viewer, bool enabled, bool shroud, Vec3 screenRight, float dt);
    bool surfaced(int side, int index) const;
    bool replaces(const game::Explosion& e) const;
    bool replaces(const game::Unit& u, std::uint32_t tick) const;
    const std::vector<Strike>& active() const { return strikes_; }

private:
    std::vector<Strike> strikes_;
    std::uint32_t lastTick_ = 0;
    int viewer_ = -1;
};

// Moving frame on the spine. axis points towards the lip. side x crown = axis.
struct Section {
    Vec3 p, axis, side, crown;
};

struct Pose {
    Vec3 dir;
    float age, bend, shoulder, gape, lift, crush, swallow, grip;
    bool caught;
    float twist = 0;
    Section section(float s) const;  // arc length s back from the lip
    Vec3 carry(Vec3 from, float halfHeight) const;  // starts at the actual unit, also next to the mouth
    Vec3 prey(float halfHeight) const;  // centre of the swallowed model
    // Also used for the vehicle's lights, including when its old slot is gone.
    Mat4 hull(Vec3 centre, float mid, float yaw, float scale, bool infantry) const;
    float lampPower(const game::Unit& victim) const;
};

Pose pose(const Strike& strike, float seconds);

}  // namespace d2k::render3d::sandworm
