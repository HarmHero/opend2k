#pragma once

#include "render3d/math3d.hpp"

#include <algorithm>
#include <initializer_list>

namespace d2k::render3d {

enum class ModelVisibility { Outside, Shadow, Camera };

// Model-space vertical interval and horizontal radius. A rotating upper part
// can reach the same distance in any direction. The body matrix includes the
// terrain tilt, placement and any scaling during construction.
struct ModelBounds {
    float radius, bottom, top;

    bool intersects(const Mat4& clip, float width = 1) const {
        // Reject only if *all* corners lie outside a common side plane.
        // Work in homogeneous coordinates so a centre behind the eye is safe.
        for (int row = 0; row < 2; ++row) {
            for (float sign : {-1.f, 1.f}) {
                const auto p = [&](int col) {
                    return (row == 0 ? width : 1.f) * clip.at(3, col) + sign * clip.at(row, col);
                };
                const float y = p(1);
                if (p(3) + radius * (std::abs(p(0)) + std::abs(p(2))) + y * (y < 0 ? bottom : top) < 0) return false;
            }
        }
        return true;
    }

    // Without a shadow map, model_shadow_vs flattens glTF meshes onto the
    // local plane. Its max(above, 0) gives two affine projections. Testing the
    // box under both also covers meshes that straddle the ground.
    bool projects(const Mat4& body, const Mat4& view, const float* plane, Vec3 sun, float width = 1) const {
        const Vec3 n{plane[0], plane[1], plane[2]};
        const auto projected = [&](Vec3 dir) {
            Mat4 flat = body;
            for (int c = 0; c < 4; ++c) {
                const Vec3 v{body.at(0, c), body.at(1, c), body.at(2, c)};
                const float above = dot(n, v) - (c == 3 ? plane[3] : 0);
                const Vec3 q = v - dir * above + n * (c == 3 ? .35f : 0.f);
                flat.at(0, c) = q.x;
                flat.at(1, c) = q.y;
                flat.at(2, c) = q.z;
            }
            return intersects(view * flat, width);
        };
        const float k = dot(n, sun);
        return projected(n + (sun - n * k) * (1.f / std::max(k, .2f))) || projected(n);
    }

    ModelVisibility visibility(const Mat4& body, const Mat4& view, const Mat4* sun, float width = 1) const {
        if (intersects(view * body, width)) return ModelVisibility::Camera;
        // A caster and its shadow share x and y in the orthographic sun map.
        if (sun && intersects(*sun * body)) return ModelVisibility::Shadow;
        return ModelVisibility::Outside;
    }
};

}  // namespace d2k::render3d
