#pragma once
#include "render/wormsign.hpp"
#include "render3d/sandworm.hpp"

namespace d2k::render3d::sandworm {

// Density and lighting for three sand billows and a fall of grains, RGBA8.
constexpr int kCloudSide = 128, kCloudCount = 4;
std::vector<std::uint32_t> makePlume();

// Sand, fire and electrical discharges from the same clock as the body.
// Positions are relative to the strike. Even dust keeps its depth in the 3D scene.
struct Grain {
    enum Kind { Dust, Mist, Puff, Sand, Stream, Ember, Flame, Glow } kind;
    Vec3 p, rgb;
    float size, alpha, angle;
    Vec3 velocity;
};
struct Light {
    Vec3 p, colour;
    float reach;
};
struct Spray {
    std::vector<Grain> grains;
    std::vector<Light> lights;
    std::vector<render::wormsign::Channel> arcs;
    void sample(const Strike& strike, float t, bool infantry, bool detail);
};

}  // namespace d2k::render3d::sandworm
