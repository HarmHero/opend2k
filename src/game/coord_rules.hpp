#pragma once
// Rule-aware coordinate narrowing (docs/large-maps.md). The original keeps tile coordinates in bytes and pixels in
// 16 bits; every such narrowing of a coordinate goes through these helpers, chosen per world by the map size:
//   Original (longer side <= 128): today's expression, bit for bit.
//   Byte     (<= 255): the original byte logic, except that a coordinate read signed (int8) or one that may lie off
//            the map (a flyer 4 tiles outside, an entry point) keeps its value: tile 200 is not -56, -4 is not 252.
//   Wide     (<= 1024) / Wide64 (above): integer coordinates, no wrap (stage B / C).

#include <cstdint>

namespace d2k::game {

enum class CoordMode : std::uint8_t { Original, Byte, Wide, Wide64 };  // longer side <= 128, <= 255, <= 1024, above

constexpr CoordMode coordModeFor(int w, int h) {
    const int m = w > h ? w : h;
    return m <= 128 ? CoordMode::Original : m <= 255 ? CoordMode::Byte : m <= 1024 ? CoordMode::Wide : CoordMode::Wide64;
}

struct CoordRules {
    CoordMode mode = CoordMode::Original;
    constexpr bool large() const { return mode >= CoordMode::Wide; }    // the Experimental rules
    constexpr bool wide64() const { return mode == CoordMode::Wide64; }
    // A tile the original keeps in a byte: v & 0xff; v when large().
    constexpr int t8(int v) const { return large() ? v : (v & 0xff); }
    // A pixel the original keeps in 16 bits: v & 0xffff; v when large().
    constexpr int p16(int v) const { return large() ? v : (v & 0xffff); }
    // A signed-byte read: int8(v) in Original only, else v.
    constexpr int s8(int v) const { return mode == CoordMode::Original ? static_cast<std::int8_t>(v) : v; }
    // A coordinate that may be off the map (flyers, entry points): v & 0xff in Original only, else v.
    constexpr int off8(int v) const { return mode == CoordMode::Original ? (v & 0xff) : v; }
};

}  // namespace d2k::game
