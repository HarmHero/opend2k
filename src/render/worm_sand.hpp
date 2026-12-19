#pragma once
// A travelling worm displaces a small patch of sand. Both views sample this
// same height field, including the contacts of the blue electrical sparks.

#include <array>
#include <cstdint>
#include <vector>

namespace d2k::game {
class World;
}

namespace d2k::render::wormsign {

// Record crossings by distance. Each bank keeps the direction it was pushed,
// even when the head has already gone round the corner.
struct Track {
    float x = 0, y = 0, heading = 0;
    void advance(float px, float py, float angle, float dt);

private:
    friend struct Sand;
    struct Crossing {
        float x, y, nx, ny, age, phase;
    };
    std::array<Crossing, 24> banks{};
    int count = 0;
    bool valid = false;
    float distance = 0, phase = 0;
};

struct Sand {
    // Side projection of a vertical world pixel in the overhead 2D view.
    static constexpr float kLift2D = 0.46f;
    int x0 = 0, y0 = 0, width = 0, rows = 0, step = 2;
    std::vector<float> heights;
    void build(const game::World& w, bool shroud, const Track& trail, float lift, float time, std::uint32_t seed, int spacing);
    void settle(const game::World& w, bool shroud, float dt);
    float height(float x, float y) const;
    float at(int i, int j) const { return heights[std::size_t(j * width + i)]; }

private:
    float headX = 0, headY = 0, settling = 0;
};

}  // namespace d2k::render::wormsign
