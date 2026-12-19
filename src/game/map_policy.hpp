#pragma once
// Map size policy (docs/large-maps.md; spec 2026-12-18-huge-map-storage-design.md section 15): size classes, what this
// build and this machine play, and why a map is refused. Pure, no SDL.

#include <cstdint>

#ifndef D2K_MAP_CAP
#define D2K_MAP_CAP 16000
#endif

namespace d2k::game {

inline constexpr int kOriginalMapMax = 128, kByteMapMax = 255, kFlatMapMax = 1024, k3dMapMax = 255;
inline constexpr int kVeryLargeAbove = 4096, kProductMapMax = 16000, kHardMapMax = 16384;
inline constexpr int kEnabledMapMax = 1024;           // raised when a size class passes its gate (plan Tasks 6, 16, ...)
inline constexpr bool kVeryLargeNeedsSwitch = true;   // decided on release day
inline constexpr int kBuildMapCap = D2K_MAP_CAP;      // 16000 unless CMake defines 1024 (phones, tablets, TVs)

enum class MapClass : std::uint8_t { Original, Byte, Experimental };  // longer side <= 128, <= 255, above

constexpr MapClass mapClassOf(int w, int h) {
    const int m = w > h ? w : h;
    return m <= kOriginalMapMax ? MapClass::Original : m <= kByteMapMax ? MapClass::Byte : MapClass::Experimental;
}

enum class MapRefusal : std::uint8_t {
    None, Invalid, TooLargeForVersion, TooLargeForDevice, TooLargeFor3d, NeedsVeryLargeSwitch
};

struct MapLimits {
    int deviceCap = kBuildMapCap;
    bool preset3d = false;
    bool veryLargeMaps = false;
};

// The first reason in the enum's order.
constexpr MapRefusal mapRefusalAt(int w, int h, const MapLimits& l, int enabledMax) {
    const int m = w > h ? w : h;
    if (w <= 0 || h <= 0 || m > kProductMapMax) return MapRefusal::Invalid;
    if (m > enabledMax) return MapRefusal::TooLargeForVersion;
    if (m > l.deviceCap) return MapRefusal::TooLargeForDevice;
    if (l.preset3d && m > k3dMapMax) return MapRefusal::TooLargeFor3d;
    if (kVeryLargeNeedsSwitch && m > kVeryLargeAbove && !l.veryLargeMaps) return MapRefusal::NeedsVeryLargeSwitch;
    return MapRefusal::None;
}
constexpr MapRefusal mapRefusal(int w, int h, const MapLimits& l) { return mapRefusalAt(w, h, l, kEnabledMapMax); }

// The longest side this machine plays now.
constexpr int playableMaxAt(const MapLimits& l, int enabledMax) {
    int m = enabledMax < l.deviceCap ? enabledMax : l.deviceCap;
    if (l.preset3d && m > k3dMapMax) m = k3dMapMax;
    if (kVeryLargeNeedsSwitch && !l.veryLargeMaps && m > kVeryLargeAbove) m = kVeryLargeAbove;
    return m;
}

}  // namespace d2k::game
