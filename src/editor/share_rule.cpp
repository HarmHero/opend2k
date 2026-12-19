#include "editor/share_rule.hpp"

#include "formats/content_manifest.hpp"
#include "formats/io.hpp"
#include "formats/mission_ini.hpp"

#include <filesystem>

namespace d2k::editor {

CopyCheck compareWithOriginal(const formats::MapFile& map, const formats::MapFile& original) {
    CopyCheck c;
    c.neededPercent = 100 - kNearCopyUnchangedPercent;
    if (map.width != original.width || map.height != original.height || map.cells.size() != original.cells.size()) return c;
    c.sameSize = true;
    c.cells = long(map.cells.size());
    for (std::size_t i = 0; i < map.cells.size(); ++i)
        c.unchanged += map.cells[i].tile == original.cells[i].tile && map.cells[i].special == original.cells[i].special;
    c.refused = c.cells > 0 && c.unchanged * 100 > c.cells * kNearCopyUnchangedPercent;
    c.changedPercent = c.cells > 0 ? int((c.cells - c.unchanged) * 100 / c.cells) : 0;
    return c;
}

CopyCheck checkAgainstOriginals(const formats::MapFile& map, const std::string& dataDir, std::string* original) {
    CopyCheck best;
    best.neededPercent = 100 - kNearCopyUnchangedPercent;
    std::error_code ec;
    for (const std::string& dir : {formats::dataSubdir(dataDir, "maps"), formats::missionsDir(dataDir)}) {
        if (dir.empty() || !std::filesystem::is_directory(dir, ec)) continue;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
            const std::string name = e.path().filename().string();
            std::string ext = e.path().extension().string();
            for (char& c : ext) c = char(std::toupper((unsigned char)c));
            if (ext != ".MAP" || !formats::isOriginalGameFileName(name)) continue;
            try {
                const auto bytes = formats::readFile(e.path().string());
                if (bytes.size() < 4 || (bytes[0] | bytes[1] << 8) != map.width || (bytes[2] | bytes[3] << 8) != map.height) continue;
                const CopyCheck c = compareWithOriginal(map, formats::parseMap(bytes));
                if (c.sameSize && (!best.sameSize || c.unchanged > best.unchanged)) {
                    best = c;
                    if (original) *original = name;
                }
            } catch (...) {
            }
        }
    }
    return best;
}

const char* nearCopyMessagePattern() { return "You changed %d%% of this map; change at least %d%% to share it."; }

}  // namespace d2k::editor
