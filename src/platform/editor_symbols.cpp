#include "platform/editor_symbols.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace d2k::platform {
namespace {
// Draw a 24-unit icon in one geometry batch. A one-pixel transparent
// fringe keeps diagonals smooth at intermediate desktop UI scales.
class Pen {
    using Point = SDL_FPoint;
    SDL_FColor ink_;
    float u_, x_, y_;
    std::vector<SDL_Vertex> mesh_;

    Point point(Point p) const { return {x_ + p.x * u_, y_ + p.y * u_}; }
    void add(Point p, float alpha = 1) {
        auto c = ink_;
        c.a *= alpha;
        mesh_.push_back({p, c, {0, 0}});
    }
    void band(Point a, Point b, Point c, Point d, float in, float out) {
        add(a, in);
        add(b, in);
        add(c, out);
        add(b, in);
        add(c, out);
        add(d, out);
    }
    void segment(Point a, Point b, float weight) {
        const float dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
        if (len < .01f) return;
        const float r = std::max(.28f, weight * u_ * .5f - .42f);
        const auto side = [&](Point p, float d) { return Point{p.x + dy * d / len, p.y - dx * d / len}; };
        band(side(a, r), side(b, r), side(a, -r), side(b, -r), 1, 1);
        for (const float sign : {-1.f, 1.f}) {
            const float edge = sign * r, fade = sign * (r + .92f);
            band(side(a, edge), side(b, edge), side(a, fade), side(b, fade), 1, 0);
        }
    }

public:
    Pen(const SDL_FRect& r, Colour c) : ink_{c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f} {
        u_ = std::min(r.w, r.h) / 24;
        x_ = r.x + (r.w - u_ * 24) / 2;
        y_ = r.y + (r.h - u_ * 24) / 2;
        mesh_.reserve(768);
    }
    void draw(SDL_Renderer* renderer) {
        if (!mesh_.empty()) SDL_RenderGeometry(renderer, nullptr, mesh_.data(), int(mesh_.size()), nullptr, 0);
    }
    void path(std::initializer_list<Point> points, float weight = 1.8f) {
        if (points.size() < 2) return;
        auto p = point(*points.begin());
        for (auto i = points.begin() + 1; i != points.end(); ++i) {
            const auto next = point(*i);
            segment(p, next, weight);
            p = next;
        }
    }
    void box(float x, float y, float w, float h, float weight = 1.8f) {
        path({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, {x, y}}, weight);
    }
    void dot(float x, float y, float radius) {
        const auto mid = point({x, y});
        const float r = u_ * radius;
        Point prev{mid.x + r, mid.y};
        for (int i = 1; i <= 16; ++i) {
            const auto angle = i * .39269908f;
            Point next{mid.x + std::cos(angle) * r, mid.y + std::sin(angle) * r};
            add(mid);
            add(prev);
            add(next);
            prev = next;
        }
    }
};
}  // namespace

void editorSymbol(Ui& ui, const SDL_FRect& box, editor::Symbol symbol, Colour ink, bool saveCopy) {
    using namespace editor;
    Pen p(box, ink);
    switch (symbol) {
    case kSymPaint:
        p.path({{8, 14}, {17, 3}, {20, 3}, {20, 6}, {10, 16}});
        p.path({{7, 13}, {11, 17}, {8, 21}, {2, 21}, {4, 19}, {5, 15}, {7, 13}});
        break;
    case kSymSpice:
        p.path({{2, 18}, {7, 12}, {12, 15}, {16, 9}, {22, 18}, {2, 18}});
        p.dot(6, 7, 1.8f);
        p.dot(11, 10, 1.25f);
        p.dot(14, 4, 1.5f);
        p.dot(20, 6, 1);
        break;
    case kSymPieces:
        p.path({{3, 4},   {10, 4},  {10, 7},  {13, 8},  {15, 6},  {15, 4},  {20, 4}, {20, 10}, {17, 10}, {16, 13},
                {18, 15}, {20, 15}, {20, 20}, {14, 20}, {14, 18}, {12, 16}, {9, 17}, {9, 20},  {3, 20},  {3, 4}});
        break;
    case kSymTiles:
        for (float x : {3.f, 13.f})
            for (float y : {3.f, 13.f}) p.box(x, y, 7, 7);
        break;
    case kSymFill:
        p.path({{3, 13}, {12, 4}, {20, 12}, {11, 21}, {3, 13}, {19, 13}});
        p.path({{5, 2}, {11, 8}});
        p.path({{21, 15}, {21, 20}}, 2.6f);
        p.dot(21, 20, 1.45f);
        break;
    case kSymEraser:
        p.path({{3, 15}, {15, 3}, {21, 9}, {10, 20}, {7, 20}, {3, 15}});
        p.path({{8, 10}, {14, 16}});
        p.path({{9, 20}, {22, 20}});
        break;
    case kSymEyedropper:
        p.path({{3, 21}, {5, 15}, {14, 6}, {18, 10}, {9, 19}, {3, 21}});
        p.path({{11, 4}, {20, 13}});
        p.path({{15, 8}, {20, 3}}, 4);
        break;
    case kSymSelect:
        p.path({{3, 8}, {3, 3}, {8, 3}});
        p.path({{15, 3}, {20, 3}, {20, 8}});
        p.path({{3, 15}, {3, 20}, {8, 20}});
        p.path({{11, 11}, {21, 15}, {17, 17}, {15, 21}, {11, 11}});
        p.path({{17, 17}, {21, 21}});
        break;
    case kSymStart:
        p.path({{5, 22}, {5, 3}, {19, 3}, {16, 8}, {19, 12}, {5, 12}}, 2);
        p.path({{2, 21}, {9, 21}});
        break;
    case kSymWorm:
        p.path({{2, 18}, {6, 15}, {9, 7}, {13, 4}, {18, 4}, {21, 8}, {19, 13}, {15, 15}, {11, 20}, {4, 20}});
        p.path({{8, 10}, {15, 15}});
        p.path({{6, 14}, {12, 18}});
        p.path({{13, 9}, {15, 7}, {17, 8}, {17, 10}, {15, 11}, {13, 9}});
        break;
    case kSymBloom:
        p.path({{12, 2},
                {14, 8},
                {20, 5},
                {17, 11},
                {22, 13},
                {16, 15},
                {18, 21},
                {12, 17},
                {6, 21},
                {8, 15},
                {2, 13},
                {7, 11},
                {4, 5},
                {10, 8},
                {12, 2}},
               1.6f);
        p.dot(12, 12, 2);
        break;
    case kSymUnit:
        p.path({{4, 13}, {20, 13}, {22, 16}, {20, 20}, {4, 20}, {2, 16}, {4, 13}});
        p.path({{6, 13}, {9, 7}, {15, 7}, {17, 13}});
        p.path({{15, 8}, {22, 5}}, 2.4f);
        for (float x : {7.f, 12.f, 17.f}) p.dot(x, 16.5f, 1.25f);
        break;
    case kSymBuilding:
        p.path({{3, 20}, {3, 9}, {9, 12}, {9, 7}, {15, 10}, {16, 3}, {20, 3}, {21, 20}, {3, 20}});
        p.path({{9, 20}, {9, 15}, {15, 15}, {15, 20}});
        break;
    case kSymUndo:
    case kSymRedo: {
        const bool right = symbol == kSymRedo;
        const auto t = [&](float x, float y) { return SDL_FPoint{right ? 24 - x : x, y}; };
        p.path({t(9, 4), t(3, 10), t(9, 16)}, 2.3f);
        p.path({t(3, 10), t(15, 10), t(19, 12), t(21, 16), t(21, 20)}, 2.3f);
        break;
    }
    case kSymSave:
        p.path({{3, 3}, {17, 3}, {21, 7}, {21, 21}, {3, 21}, {3, 3}});
        p.path({{8, 3}, {8, 9}, {16, 9}, {16, 3}});
        if (saveCopy) {
            p.path({{12, 12}, {12, 19}});
            p.path({{8, 15.5f}, {16, 15.5f}});
        } else p.path({{7, 21}, {7, 14}, {17, 14}, {17, 21}});
        break;
    case kSymTest:
        p.path({{6, 3}, {21, 12}, {6, 21}, {6, 3}}, 2.4f);
        break;
    case kSymValidate:
        p.path({{4, 4}, {20, 4}, {20, 20}, {4, 20}, {4, 4}});
        p.path({{7, 12}, {11, 16}, {18, 8}}, 2.25f);
        break;
    case kSymOpen:
        p.path({{2, 19}, {2, 5}, {9, 5}, {11, 8}, {19, 8}, {19, 11}});
        p.path({{2, 19}, {6, 11}, {22, 11}, {18, 19}, {2, 19}});
        break;
    case kSymNew:
        p.path({{5, 2}, {15, 2}, {20, 7}, {20, 22}, {5, 22}, {5, 2}});
        p.path({{14, 2}, {14, 8}, {20, 8}});
        p.path({{8, 14}, {17, 14}});
        p.path({{12.5f, 10}, {12.5f, 18}});
        break;
    case kSymGenerate:
        p.box(3, 3, 18, 18);
        p.dot(7, 7, 1.6f);
        p.dot(17, 7, 1.6f);
        p.dot(12, 12, 1.6f);
        p.dot(7, 17, 1.6f);
        p.dot(17, 17, 1.6f);
        break;
    case kSymAssistant:  // a speech bubble (the AI assistant link, docs/editor-mcp.md)
        p.path({{4, 5}, {20, 5}, {20, 16}, {11, 16}, {6, 20}, {7, 16}, {4, 16}, {4, 5}});
        p.dot(8.5f, 10.5f, 1.3f);
        p.dot(12, 10.5f, 1.3f);
        p.dot(15.5f, 10.5f, 1.3f);
        break;
    case kSymNone:  // close
        p.path({{5, 5}, {19, 19}}, 2.2f);
        p.path({{5, 19}, {19, 5}}, 2.2f);
        break;
    case kSymCount:
        return;
    }
    p.draw(ui.renderer());
}
}  // namespace d2k::platform
