#pragma once
// Local input to a host. Never write folder names into a lobby or save.
#include "formats/content_manifest.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace d2k::platform {
struct HostMap {
    std::string file, folder;
    bool mission = false;
    std::uint64_t checkedMapHash = 0;

    // If the package changed since the catalog ran its sharing check,
    // a new catalog scan must clear the replacement before it can be offered.
    bool matches(const formats::ContentManifest& manifest) const {
        return manifest.complete && std::any_of(manifest.files.begin(), manifest.files.end(), [&](const auto& f) {
                   return f.name == "map" && f.present && f.origin == formats::ContentOrigin::Community && f.hash == checkedMapHash;
               });
    }
};
}  // namespace d2k::platform
