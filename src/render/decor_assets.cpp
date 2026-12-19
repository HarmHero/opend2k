#include "render/decor_assets.hpp"

#include "render/art_pack.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace d2k::render::decor {

std::vector<std::string> propDirs(const std::string& firstPack) {
    std::vector<std::string> out;
    std::error_code ec;
    auto add = [&](const fs::path& p) {
        if (!fs::is_directory(p, ec)) return;
        const std::string s = p.lexically_normal().string();
        if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    };
    if (const char* e = std::getenv("D2K_PROPS_DIR"); e && *e) add(fs::path(e));
    if (!firstPack.empty()) add(fs::path(firstPack) / "models" / "props");
    std::vector<fs::path> packs;
    for (const auto& d : ArtPack::searchDirs())
        for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory(ec) && fs::is_directory(it->path() / "models" / "props", ec)) packs.push_back(it->path());
    std::sort(packs.begin(), packs.end(), [](const fs::path& a, const fs::path& b) {
        const bool pa = a.filename().string().find("placeholder") != std::string::npos;
        const bool pb = b.filename().string().find("placeholder") != std::string::npos;
        return pa != pb ? pb : a.filename() < b.filename();
    });
    for (const auto& p : packs) add(p / "models" / "props");
    return out;
}

static std::string find(const std::string& id, const char* ext, const std::string& firstPack) {
    std::error_code ec;
    for (const auto& d : propDirs(firstPack))
        if (const fs::path f = fs::path(d) / (id + ext); fs::is_regular_file(f, ec)) return f.string();
    return {};
}

std::string propModelPath(const std::string& id, const std::string& firstPack) { return find(id, ".glb", firstPack); }
std::string propSpritePath(const std::string& id, const std::string& firstPack) { return find(id, ".png", firstPack); }

}  // namespace d2k::render::decor
