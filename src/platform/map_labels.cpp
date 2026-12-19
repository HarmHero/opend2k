#include "platform/map_labels.hpp"

#include "render/ui_text.hpp"

namespace d2k::platform {

std::string mapDimensions(int w, int h) {
    return std::to_string(w) + " × " + std::to_string(h);
}

std::string mapLimitHint(bool threeD) {
    const int limit = supportedMapSide(threeD);
    return render::trf(threeD && limit == game::k3dMapMax ? "3D limit %d x %d" : "Map limit %d x %d", limit, limit);
}

std::string mapIssue(const formats::MapInfo& info, bool threeD) {
    if (!info.complete) return render::tr("This map file is incomplete.");
    const auto limits = mapLimits(threeD);
    return mapRefusalText(game::mapRefusal(info.width, info.height, limits), info.width, info.height, limits);
}

std::string mapRefusalText(game::MapRefusal why, int w, int h, const game::MapLimits& l) {
    using game::MapRefusal;
    switch (why) {
    case MapRefusal::None:
        return {};
    case MapRefusal::Invalid:
    case MapRefusal::TooLargeForVersion: {
        const int m = game::kEnabledMapMax;
        return render::trf("This map is %d x %d. This version plays maps up to %d x %d.", w, h, m, m);
    }
    case MapRefusal::TooLargeForDevice:
        return render::trf("This device plays maps up to %d x %d.", l.deviceCap, l.deviceCap);
    case MapRefusal::TooLargeFor3d:
        return render::trf("3D graphics play maps up to %d x %d. Choose Original or Enhanced graphics for this map.",
                           game::k3dMapMax, game::k3dMapMax);
    case MapRefusal::NeedsVeryLargeSwitch:
        return render::trf("Turn on Very large maps in Options to play maps larger than %d x %d.", game::kVeryLargeAbove,
                           game::kVeryLargeAbove);
    }
    return {};
}

const char* mapClassLabel(game::MapClass c) {
    return c == game::MapClass::Experimental ? render::tr("Experimental") : "";
}

}  // namespace d2k::platform
