#pragma once
// Enhanced / 3D (not original): an own unit's control-group number (Unit::groupId 1..10, key 0 =
// group 10 shown as "0") as a small dark badge with a light digit in the UI font, drawn left of the
// unit's health bar (Settings::groupNumbers; MapRenderer::drawHealthBars, Renderer3D::drawOverlays).

#include "render/compact_style.hpp"
#include "render/ttf_font.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace d2k::render {

// A pickup arrow leaving a small pad. If chevrons already use the right
// margin, sit just above the bar to stay clear of the next unit's number.
inline void drawAirliftBadge(SDL_Renderer* r, float right, float midY, float z, bool ranked) {
    const float x = std::round(right + (ranked ? -6 : 8) * z);
    const float y = std::round(midY - (ranked ? 9 * z : 0));
    constexpr SDL_FColor edge{.04f, .07f, .09f, 1}, ice{.78f, .97f, 1, 1}, cyan{.29f, .84f, 1, 1};
    std::array<SDL_Vertex, 30> vertices;
    int n = 0;
    auto point = [&](float dx, float dy, SDL_FColor colour) {
        vertices[n++] = {{x + dx * z, y + dy * z}, colour, {}};
    };
    auto arrow = [&](float half, float top, float bottom, SDL_FColor colour) {
        point(0, top, colour);
        point(half, bottom, colour);
        point(-half, bottom, colour);
    };
    auto strip = [&](float half, float top, float bottom, SDL_FColor colour) {
        point(-half, top, colour); point(half, top, colour); point(half, bottom, colour);
        point(-half, top, colour); point(half, bottom, colour); point(-half, bottom, colour);
    };
    arrow(6, -7, 1, edge);
    strip(2.5f, 0, 4, edge);
    strip(5, 3, 6, edge);
    arrow(4, -5.5f, 0, ice);
    strip(1.25f, -.5f, 2.5f, ice);
    strip(4, 4, 5, cyan);
    SDL_RenderGeometry(r, nullptr, vertices.data(), n, nullptr, 0);
}

// The menu uses this same pin for the primary producer. Site numbers are
// reserved for identifying particular factories, regardless of primary.
inline void drawPrimaryBadge(UiSkin* skin, float right, float midY, float z) {
    if (!skin) return;
    const float h = std::round(12.f * z);
    const SDL_FRect box{std::round(right - h), std::round(midY - h / 2), h, h};
    skin->fill(box, compact::alpha(compact::kInk, 216));
    skin->outline(box, compact::alpha(compact::kAmber, 135));
    skin->glyph(box, UiSkin::Icon::Pin, compact::kAmber, true);
}

// right / midY: the badge's right edge and vertical centre in screen pixels; z: the overlay scale
// (1, 1.5 or 2 - the health bars' sqrt(zoom) step).
inline void drawGroupBadge(SDL_Renderer* r, TtfFont* font, int group, float right, float midY, float z) {
    if (!font || group < 1 || group > 10) return;
    const char digit[2] = {char('0' + group % 10), 0};
    const float px = std::round(11 * z);
    const float tw = font->width(digit, px);
    const float h = std::round(px + 1), w = std::round(std::max(h * 0.8f, tw + 4 * z));
    const SDL_FRect box{std::round(right - w), std::round(midY - h / 2), w, h};
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 175);
    SDL_RenderFillRect(r, &box);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 90);
    SDL_RenderRect(r, &box);
    font->draw(digit, std::round(box.x + (w - tw) / 2), box.y + std::round((h - font->lineHeight(px)) / 2), px,
               Colour{255, 236, 170, 255});
}

}  // namespace d2k::render
