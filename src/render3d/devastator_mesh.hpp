#pragma once
#include "formats/model3d.hpp"
#include "render/devastator.hpp"

namespace d2k::render3d {
using ScrapMeshes = std::array<formats::MeshPart, render::devastator::kParts>;

// Once on upload, split only the Devastator at the planes between the section
// centres. A long tread triangle can cross three cells. Keeping the UVs on each
// cut keeps the unit's own paint and wear, including in an alternate model pack.
inline void fracture(const formats::MeshPart& src, ScrapMeshes& pieces) {
    namespace dv = render::devastator;
    using V = formats::MeshVertex;
    const auto position = [](const V& v) { return dv::Point{v.pos[0], v.pos[2], v.pos[1]}; };
    const auto mix = [](const V& a, const V& b, float t) {
        V v = a;
        auto lerp = [t](float x, float y) { return x + (y - x) * t; };
        for (int j = 0; j < 3; ++j) {
            v.pos[j] = lerp(a.pos[j], b.pos[j]);
            v.nrm[j] = lerp(a.nrm[j], b.nrm[j]);
        }
        for (int j = 0; j < 2; ++j) v.uv[j] = lerp(a.uv[j], b.uv[j]);
        for (int j = 0; j < 4; ++j) v.rgba[j] = lerp(a.rgba[j], b.rgba[j]);
        v.house = lerp(a.house, b.house);
        v.gloss = lerp(a.gloss, b.gloss);
        v.metal = lerp(a.metal, b.metal);
        return v;
    };
    dv::Point pivots[dv::kParts];
    for (int i = 0; i < dv::kParts; ++i) pivots[i] = {dv::kSections[i].x, dv::kSections[i].y, dv::kHeight[i]};
    auto nearest = [&](const V& v) {
        int cell = 0;
        float best = 1e30f;
        const auto p = position(v);
        for (int j = 0; j < dv::kParts; ++j) {
            const float dx = p.x - pivots[j].x, dy = p.y - pivots[j].y, dh = p.h - pivots[j].h;
            const float d = dx * dx + dy * dy + dh * dh;
            if (d < best) best = d, cell = j;
        }
        return cell;
    };
    for (std::size_t k = 0; k + 2 < src.tris.size(); k += 3) {
        const auto* v = src.tris.data() + k;
        const int part = nearest(v[0]);
        if (nearest(v[1]) == part && nearest(v[2]) == part) {
            auto& out = pieces[part].tris;
            out.insert(out.end(), v, v + 3);
            continue;
        }
        for (int i = 0; i < dv::kParts; ++i) {
            dv::Polygon<V> poly;
            poly.count = 3;
            std::copy_n(v, 3, poly.points.begin());
            for (int j = 0; j < dv::kParts && poly.count >= 3; ++j)
                if (i != j) dv::clip(poly, pivots[i], pivots[j], position, mix);
            for (int j = 2; j < poly.count; ++j) {
                auto& out = pieces[i].tris;
                out.push_back(poly.points[0]);
                out.push_back(poly.points[j - 1]);
                out.push_back(poly.points[j]);
            }
        }
    }
}

// Curl sheet metal away from the fracture. Evaluate the same continuous fold
// for every copy of a position, including opposite sides of a UV seam. The
// height gradient tilts the normals so the crease catches the moving light.
inline void crumple(ScrapMeshes& pieces) {
    namespace dv = render::devastator;
    for (int i = 0; i < dv::kParts; ++i) {
        const auto& pivot = dv::kSections[i];
        const float ax = std::cos(i * 2.4f), az = std::sin(i * 2.4f);
        for (auto& v : pieces[i].tris) {
            const float x = v.pos[0] - pivot.x, z = v.pos[2] - pivot.y;
            const float u = ax * x + az * z, w = ax * z - az * x;
            const float fold = 0.46f * u + 0.17f * w;
            const float crease = 1.1f * w - 0.31f * u;
            const float curl = 1.65f * std::sin(fold) + 0.48f * std::sin(crease);
            const float taper = 0.86f + 0.12f * std::sin(crease + 0.4f * u);
            v.pos[0] = pivot.x + x * taper - 0.65f * az * curl;
            v.pos[2] = pivot.y + z * taper + 0.65f * ax * curl;
            v.pos[1] += curl;
            const float du = 0.759f * std::cos(fold) - 0.149f * std::cos(crease);
            const float dw = 0.281f * std::cos(fold) + 0.528f * std::cos(crease);
            v.nrm[0] -= v.nrm[1] * (ax * du - az * dw);
            v.nrm[2] -= v.nrm[1] * (az * du + ax * dw);
            const float length = std::hypot(v.nrm[0], v.nrm[1], v.nrm[2]);
            if (length > 0) for (float& n : v.nrm) n /= length;
        }
    }
}
}  // namespace d2k::render3d
