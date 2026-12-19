#pragma once

#include <cmath>

struct SDL_Texture;

namespace d2k::render {

// Each model has a premultiplied colour tile on the left and a ground
// shadow on the right. All positions are in world pixels until compositing.
struct ModelSheet {
    struct Cell { int x, y; };
    SDL_Texture* texture = nullptr;
    int grid = 0, pitch = 0, edge = 0;
    float cellSpan = 44, pivot = .60f, castHeight = 8;
    float sine = .65605903f, cosine = .75470958f;
    float castX = .585f, castY = .151f;
    float offsetX(int cells = 1) const { return float(cells) * castHeight * castX; }
    float offsetY(int cells = 1) const { return float(cells) * castHeight * castY; }
    float groundZ(float y) const { return y / sine; }
    float bearing(float yaw) const { return std::atan2(sine * std::sin(yaw), std::cos(yaw)); }
    Cell source(int i, bool shadow) const {
        return {i % grid * pitch + (shadow ? edge : 0), i / grid * pitch};
    }
};

}  // namespace d2k::render
