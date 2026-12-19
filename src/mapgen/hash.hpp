#pragma once
// Deterministic integer helpers of the map generator (spec 6.2): every random choice is a hash of the seed, a stream
// name and coordinates, so nothing depends on order or threads. No floating point.

#include <cstdint>

namespace d2k::mapgen {

inline std::uint64_t splitmix(std::uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// Streams: what a hash is for (re-rolling one layer changes only its streams).
enum Stream : std::uint32_t {
    sPlan = 1, sSites, sLandform, sShape, sCliff, sTiles, sVariant, sSpice, sBlooms, sWorms, sDecor, sRidge, sDunes, sFlags,
    sProps,  // decoration props (docs/decoration-props.md)
};

inline std::uint64_t mix(std::uint64_t seed, std::uint32_t stream, std::int64_t a = 0, std::int64_t b = 0, std::int64_t c = 0) {
    std::uint64_t h = splitmix(seed ^ (std::uint64_t(stream) << 40));
    h = splitmix(h ^ std::uint64_t(a));
    h = splitmix(h ^ (std::uint64_t(b) * 0x9E3779B1ull));
    return splitmix(h ^ (std::uint64_t(c) * 0x85EBCA77ull));
}

// A small local sequence seeded from a hash.
struct Rng {
    std::uint64_t s;
    explicit Rng(std::uint64_t seed) : s(seed) {}
    std::uint32_t next() {
        s = splitmix(s);
        return std::uint32_t(s >> 32);
    }
    int below(int n) { return n <= 1 ? 0 : int(next() % std::uint32_t(n)); }
    int between(int lo, int hi) { return lo + below(hi - lo + 1); }  // inclusive
    bool chance(int per256) { return int(next() & 255) < per256; }
};

inline std::int64_t isqrt64(std::int64_t v) {
    if (v <= 0) return 0;
    std::uint64_t x = std::uint64_t(v), r = 0, bit = 1ull << 62;
    while (bit > x) bit >>= 2;
    while (bit) {
        if (x >= r + bit) {
            x -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return std::int64_t(r);
}

// Angle of (dx, dy) in 1/4096 turns, 0 = +x, counter-clockwise in a y-down grid means clockwise on screen. Integer
// CORDIC-free: octant + a rational approximation (max error about 0.3 degrees), enough for picking arcs.
inline int iatan2(std::int64_t dy, std::int64_t dx) {
    if (dx == 0 && dy == 0) return 0;
    std::int64_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    // a = atan(min/max) in 1/4096 turns over [0, 512]: a ~ 512 * t * (1 + 0.2732 * (1 - t)) / 1.0 with t = min/max
    const bool swap = ay > ax;
    const std::int64_t mn = swap ? ax : ay, mx = swap ? ay : ax;
    const std::int64_t t = (mn << 16) / mx;  // 0..65536
    // atan(t) ~ pi/4 * t + 0.273 * t * (1 - t) (radians); in 1/4096 turn: 512 * t + 178 * t * (1 - t)
    std::int64_t a = (512 * t + ((178 * t * (65536 - t)) >> 16)) >> 16;
    if (swap) a = 1024 - a;
    if (dx < 0) a = 2048 - a;
    if (dy < 0) a = 4096 - a;
    return int(a & 4095);
}

// Value noise on a lattice of `period` cells (fixed point): at(x, y) with x, y in 1/256 cell, result -256..256.
struct Noise {
    std::uint64_t seed = 0;
    std::uint32_t stream = 0;
    int period = 8;  // cells
    Noise() = default;
    Noise(std::uint64_t s, std::uint32_t st, int p) : seed(s), stream(st), period(p < 1 ? 1 : p) {}
    int lattice(std::int64_t i, std::int64_t j) const { return int(mix(seed, stream, i, j, period) & 511) - 256; }
    static int smooth(int t) { return int((std::int64_t(t) * t * (768 - 2 * t)) >> 16); }  // t 0..256 -> 0..256
    int at(std::int64_t x, std::int64_t y) const {
        const std::int64_t p = std::int64_t(period) * 256;
        auto floordiv = [](std::int64_t a, std::int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
        const std::int64_t i = floordiv(x, p), j = floordiv(y, p);
        const int fx = smooth(int(((x - i * p) * 256) / p)), fy = smooth(int(((y - j * p) * 256) / p));
        const int a = lattice(i, j), b = lattice(i + 1, j), c = lattice(i, j + 1), d = lattice(i + 1, j + 1);
        const int top = a + (((b - a) * fx) >> 8), bot = c + (((d - c) * fx) >> 8);
        return top + (((bot - top) * fy) >> 8);
    }
};

}  // namespace d2k::mapgen
