#pragma once
// Translated texts of the map size policy (game/map_policy.hpp; docs/large-maps.md).

#include "formats/map.hpp"
#include "game/map_policy.hpp"

#include <string>

namespace d2k::platform {

inline game::MapLimits mapLimits(bool threeD) {
    game::MapLimits limits;
    limits.preset3d = threeD;
    return limits;
}
inline int supportedMapSide(bool threeD) {
    return game::playableMaxAt(mapLimits(threeD), game::kEnabledMapMax);
}

inline game::MapClass mapClass(const formats::MapInfo& info) {
    return game::mapClassOf(info.width, info.height);
}
std::string mapDimensions(int w, int h);
std::string mapIssue(const formats::MapInfo& info, bool threeD);
std::string mapLimitHint(bool threeD);

// Why this map cannot be played here, in the UI language ("" for MapRefusal::None).
std::string mapRefusalText(game::MapRefusal why, int w, int h, const game::MapLimits& l);
// "" for Original and Byte maps, the translated "Experimental" above 255.
const char* mapClassLabel(game::MapClass c);

}  // namespace d2k::platform
