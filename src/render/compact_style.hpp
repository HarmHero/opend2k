#pragma once
// Shared drawing primitives for the desktop radar, command rows and production grid.
// The tinted glass does not change the opacity of glyphs, numbers or progress.
#include "render/ui_skin.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render::compact {

inline constexpr Colour kInk{23, 18, 15, 255};
inline constexpr Colour kIvory{255, 247, 224, 255};
inline constexpr Colour kAmber{255, 202, 111, 255};
inline constexpr Colour kReady{121, 240, 198, 255};
inline constexpr Colour kLine{250, 213, 153, 85};

inline Colour alpha(Colour c, Uint8 a) { return {c.r, c.g, c.b, a}; }

// Keep the stronger colour of the middle of the player ramp. A minimum
// brightness keeps dark player colours legible on the charcoal backing.
inline Colour accent(const UiSkin& skin) {
    const auto a = skin.accent(), b = skin.accentDark();
    auto channel = [](int light, int mid) { return (2 * light + mid) / 3; };
    const int r = channel(a.r, b.r), g = channel(a.g, b.g), blue = channel(a.b, b.b);
    const int lift = std::max(0, 226 - std::max({r, g, blue}));
    return {Uint8(r + lift), Uint8(g + lift), Uint8(blue + lift), 255};
}

inline void backing(UiSkin& skin, SDL_FRect r) {
    if (r.h <= 0) return;
    const auto opacity = skin.panelOpacity();
    // A shadow beside the column and one fine brass edge.
    const float d = std::max(1.0f, skin.px(1));
    skin.fill({r.x - 3 * d, r.y, 3 * d, r.h}, {0, 0, 0, Uint8(35 * opacity)});
    skin.fill({r.x - d, r.y, d, r.h}, {0, 0, 0, Uint8(72 * opacity)});
    skin.fill(r, alpha(kInk, Uint8(39 + 216 * opacity)));
    skin.fill({r.x, r.y, 1, r.h}, alpha(kAmber, 90));
}

inline void plate(UiSkin& skin, const SDL_FRect& r) {
    skin.fill(r, alpha(kInk, Uint8(135 + 120 * skin.panelOpacity())));
    skin.fill({r.x, r.y + r.h - 1, r.w, 1}, kLine);
}

// A quiet coordinate grid on the live map. It carries no world information.
// Subtle enough for the camera outline. Partner markers and pings go on top.
inline void radarGrid(UiSkin& skin, SDL_FRect r) {
    const float d = std::max(1.0f, skin.px(0.65f)), length = skin.px(6);
    const auto edge = alpha(kAmber, 175);
    for (int i = 0; i <= 4; ++i) {
        const float x = r.x + std::round((r.w - d) * i / 4);
        const float y = r.y + std::round((r.h - d) * i / 4);
        if (i == 0 || i == 4) {
            const float off = i == 0 ? -d : d;
            for (float dx : {r.x - d, r.x + r.w + d - length}) skin.fill({dx, y + off, length, d}, edge);
            for (float dy : {r.y - d, r.y + r.h + d - length}) skin.fill({x + off, dy, d, length}, edge);
        } else {
            const Colour line{255, 238, 204, 19};
            skin.fill({x, r.y, 1, r.h}, line);
            skin.fill({r.x, y, r.w, 1}, line);
        }
    }
}

inline float fit(UiSkin& skin, const std::string& msg, float scale, float width, bool bold = true) {
    for (; scale > 0.6f && skin.textW(msg, scale, bold) > width; scale -= 0.0625f) {}
    return scale;
}

inline void centre(UiSkin& skin, const SDL_FRect& rc, const std::string& msg, Colour ink, float scale) {
    scale = fit(skin, msg, scale, rc.w - 2);
    skin.label(msg, std::round(rc.x + (rc.w - skin.textW(msg, scale, true)) * 0.5f),
               std::round(rc.y + (rc.h - skin.textH(scale)) * 0.5f), ink, scale, true);
}

inline void button(UiSkin& skin, const SDL_FRect& rc, UiSkin::Icon icon, UiSkin::State state,
                   const std::string& label = {}, bool tab = false) {
    using S = UiSkin::State;
    const bool lit = state == S::Lit, disabled = state == S::Disabled, hot = state == S::Hot || state == S::Pressed;
    const Colour fg = disabled ? Colour{169, 155, 136, 255} : lit ? kAmber : hot ? Colour{255, 227, 155, 255} : kIvory;
    const float t = skin.panelOpacity();
    // Warm translucent plates. A thin top edge and one solid indicator under
    // the selected tab keep the hierarchy visible in monochrome too.
    skin.fill(rc, alpha(kInk, Uint8((tab ? 87 : 72) + 145 * t)));
    const float d = std::max(1.0f, skin.px(0.5f));
    if (lit || hot) skin.fill(rc, alpha(kAmber, state == S::Pressed ? 96 : lit ? 48 : 32));
    if (lit && !tab) skin.outline(rc, kAmber, d);
    else if (hot) skin.outline(rc, alpha(kAmber, 188), d);
    else if (!disabled) skin.fill({rc.x, rc.y, rc.w, 1}, lit ? kAmber : kLine);
    if (lit && tab) {
        const float h = std::max(2.0f, skin.px(1.4f));
        skin.fill({rc.x, rc.y + rc.h - h, rc.w, h}, kAmber);
    }

    const float dy = state == S::Pressed ? std::max(1.0f, skin.px(0.65f)) : 0;
    SDL_FRect text = rc;
    text.y += dy;
    const bool haveLabel = !label.empty();
    const float scale = skin.ts();
    const float side = std::round(std::min(rc.h, rc.w) * (haveLabel ? 0.68f : tab ? 0.76f : 0.71f));
    // Keep a long translation readable before spending room on its pictogram.
    if (icon != UiSkin::Icon::None && (!haveLabel || skin.textW(label, scale * 0.9f, true) < rc.w - side - skin.px(4))) {
        const float left = haveLabel ? rc.x + skin.px(2) : rc.x + std::round((rc.w - side) / 2);
        const SDL_FRect mark{left, std::round(rc.y + (rc.h - side) / 2 + dy), side, side};
        skin.glyph(mark, icon, fg, true);
        if (icon == UiSkin::Icon::Sell) centre(skin, mark, "$", fg, side * 0.056f);
        if (haveLabel) {
            text.x = left + side + skin.px(1);
            text.w = rc.x + rc.w - text.x - skin.px(1);
        }
    }
    if (haveLabel) centre(skin, text, label, fg, scale);
}

}  // namespace d2k::render::compact
