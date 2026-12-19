#include "editor/kit.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <set>

namespace d2k::editor {

namespace {
// The piece table of tools/mission/tile_rules.py (PIECES): "key=w.h.x.y[;w.h.x.y...]" per direction key, rectangles
// in the 20-tile-wide sheet, the same for every BLOX tileset. Keys: 3 / C / E / D = the low (sand) side is up / down
// / left / right; 1 5 Z B = outer corners; W R S F = inner corners; 2 4 X V Q A T G = the diagonal steps; the rest
// are ends and joints (D2kEditor's keyboard layout, MIT).
constexpr const char* kPieceTable[4] = {
    "2=2.3.16.22 3=2.2.07.26;2.2.09.26;2.2.00.28;1.2.17.33 4=2.3.14.22 Q=3.2.00.26 "
    "E=2.2.04.22;2.2.06.22;2.2.08.22;2.1.18.34 A=3.2.00.24 T=3.2.11.23 "
    "D=2.2.05.24;2.2.07.24;2.2.09.24;2.1.18.33 G=3.2.11.25 X=2.3.02.20 "
    "C=2.2.04.20;2.2.06.20;2.2.08.20;1.2.16.33 V=2.3.10.20 1=2.2.16.18 5=2.2.18.18 Z=2.2.16.20 "
    "B=2.2.18.20 W=2.2.04.28 R=2.2.06.28 S=2.2.10.28 F=2.2.08.28 6=2.2.05.26 7=2.2.18.24 "
    "8=2.2.18.22 9=2.2.02.28 Y=2.2.00.22 U=2.2.12.00 J=2.2.14.00 H=2.2.03.24 O=2.1.12.22 "
    "I=2.2.14.02 K=2.2.15.04 L=2.2.03.26 N=2.2.00.20 M=2.2.14.25 <=2.2.16.25 >=2.2.12.20",
    "2=2.3.06.10 3=2.2.07.04;2.2.00.08;2.2.02.08;1.2.15.33 4=2.3.04.10 Q=3.2.08.12 "
    "E=2.2.18.04;2.2.18.06;2.2.06.08;2.1.12.34 A=3.2.08.10 T=3.2.11.12 "
    "D=2.2.11.04;2.2.13.04;2.2.08.08;2.1.09.34 G=3.2.11.10 X=2.3.00.10 "
    "C=2.2.02.06;2.2.14.06;2.2.16.06;1.2.14.33 V=2.3.02.10 1=2.2.05.04 5=2.2.09.04 Z=2.2.00.06 "
    "B=2.2.04.06 W=2.2.12.06 R=2.2.10.06 S=2.2.08.06 F=2.2.06.06 6=2.2.14.10 7=2.2.18.22 "
    "8=2.2.18.24 9=2.2.16.10 Y=2.2.14.08 U=2.2.14.00 J=2.2.12.00 H=2.2.16.08 O=2.1.18.14 "
    "I=2.2.15.04 K=2.2.14.02 L=2.2.14.12 N=2.2.10.08 M=2.2.16.25 <=2.2.14.25 >=2.2.12.08",
    "2=2.2.18.12 3=1.1.11.14;1.1.12.14;1.1.13.14;1.1.14.14;1.1.15.14 4=2.2.16.12 Q=2.2.06.13 "
    "E=1.1.14.16;1.1.15.16;1.1.16.16;1.1.17.16;1.1.14.15 A=2.2.04.13 T=2.2.00.13 "
    "D=1.1.11.16;1.1.12.16;1.1.13.16;1.1.15.15 G=2.2.02.13 X=2.2.18.08 "
    "C=1.1.06.16;1.1.07.16;1.1.17.15 V=2.2.18.10 1=1.1.08.14 5=1.1.16.14;1.1.13.15 Z=1.1.09.16 "
    "B=1.1.18.15 W=1.1.03.15 R=1.1.04.15 S=1.1.03.16 F=1.1.04.16",
    "2=2.2.16.0 3=1.1.1.3 4=2.2.18.0 Q=2.2.10.0 E=1.1.0.4 A=2.2.4.1 T=2.2.6.1 D=1.1.2.4 G=2.2.2.1 "
    "X=2.2.16.2 C=1.1.1.5 V=2.2.18.2 1=1.1.0.3 5=1.1.2.3 Z=1.1.0.5 B=1.1.2.5 W=1.1.0.1 R=1.1.1.1 "
    "S=1.1.0.2 F=1.1.1.2",
};
constexpr int kSheetW = 20;
constexpr std::uint16_t kSand[] = {48, 49, 50, 51, 52, 68, 69, 70, 71, 72};
constexpr std::uint16_t kRock[] = {552, 553, 554, 555, 556, 572, 573, 574, 575, 576, 592, 593, 594, 595, 596};
constexpr std::uint16_t kDunes[] = {63, 64, 65, 66, 81, 83, 84, 103, 104};
const char* const kGroupLabels[4] = {"Rock cliff", "Sand cliff", "Rock border", "Dune border"};
// The keys of the 1 x 1 border cases (borderPiece): sides, outer corners, inner corners.
constexpr char kBorderKeys[] = "3CED15ZBWRSF";

std::uint32_t mixHash(std::uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}
}  // namespace

TilesetKit::TilesetKit(const formats::TileAtr& attributes, int tileCount) : atr_(attributes) {
    tileCount_ = tileCount > 0 ? std::min(tileCount, int(formats::kTileAtrEntries)) : 800;
    // The piece table.
    for (int g = 0; g < 4; ++g) {
        PieceGroup pg{kGroupLabels[g], g + 1, {}};
        const std::string text = kPieceTable[g];
        std::size_t i = 0;
        while (i < text.size()) {
            std::size_t sp = text.find(' ', i);
            if (sp == std::string::npos) sp = text.size();
            const std::string item = text.substr(i, sp - i);
            i = sp + 1;
            if (item.size() < 3 || item[1] != '=') continue;
            const char key = item[0];
            std::size_t a = 2;
            int variant = 0;
            while (a < item.size()) {
                std::size_t b = item.find(';', a);
                if (b == std::string::npos) b = item.size();
                int w = 0, h = 0, x = 0, y = 0;
                if (std::sscanf(item.substr(a, b - a).c_str(), "%d.%d.%d.%d", &w, &h, &x, &y) == 4) {
                    Piece p;
                    p.group = g + 1;
                    p.key = key;
                    p.variant = variant++;
                    p.w = w;
                    p.h = h;
                    for (int r = 0; r < h; ++r)
                        for (int c = 0; c < w; ++c) p.tiles.push_back(std::uint16_t((y + r) * kSheetW + x + c));
                    pg.pieces.push_back(int(pieces_.size()));
                    pieces_.push_back(std::move(p));
                }
                a = b + 1;
            }
        }
        groups_.push_back(std::move(pg));
    }
    // The 1 x 1 border cases of groups 3 and 4.
    border3_.assign(sizeof kBorderKeys - 1, -1);
    border4_.assign(sizeof kBorderKeys - 1, -1);
    for (std::size_t k = 0; k + 1 < sizeof kBorderKeys; ++k)
        for (int pi = 0; pi < int(pieces_.size()); ++pi) {
            const Piece& p = pieces_[std::size_t(pi)];
            if (p.w != 1 || p.h != 1 || p.key != kBorderKeys[k]) continue;
            auto& v = p.group == 3 ? border3_ : p.group == 4 ? border4_ : border3_;
            if ((p.group == 3 || p.group == 4) && v[k] < 0) v[k] = pi;
        }
    // The plain sets: kept when the player's attributes agree with their roles (a mod may differ).
    auto fits = [&](std::span<const std::uint16_t> tiles, bool wantSand, bool wantBuild) {
        for (std::uint16_t t : tiles) {
            if (t >= tileCount_) return false;
            if (wantSand && !sand(t)) return false;
            if (wantBuild && !buildable(t)) return false;
            if (!drivable(t)) return false;
        }
        return true;
    };
    fromTable_ = fits(kSand, true, false) && fits(kRock, false, true) && fits(kDunes, false, false);
    cls_.assign(std::size_t(tileCount_), TerrainClass::Other);
    if (fromTable_) {
        paint_.push_back({"Sand", TerrainClass::Sand, {std::begin(kSand), std::end(kSand)}});
        paint_.push_back({"Rock", TerrainClass::Rock, {std::begin(kRock), std::end(kRock)}});
        paint_.push_back({"Dunes", TerrainClass::Dunes, {std::begin(kDunes), std::end(kDunes)}});
        for (std::uint16_t t : kSand) cls_[t] = TerrainClass::Sand;
        for (std::uint16_t t : kRock) cls_[t] = TerrainClass::Rock;
        for (std::uint16_t t : kDunes) cls_[t] = TerrainClass::Dunes;
        for (const Piece& p : pieces_)
            for (std::uint16_t t : p.tiles) {
                if (t >= tileCount_ || cls_[t] != TerrainClass::Other) continue;
                cls_[t] = p.group == 3 ? TerrainClass::RockBorder : p.group == 4 ? TerrainClass::DuneBorder : TerrainClass::Cliff;
            }
    } else {
        // Derived from the attributes alone (spec 6.3 "No description"): build-on = rock, the sand flag = sand.
        PaintGroup s{"Sand", TerrainClass::Sand, {}}, r{"Rock", TerrainClass::Rock, {}};
        for (int t = 0; t < tileCount_; ++t) {
            const std::uint32_t f = flags(std::uint16_t(t));
            if ((f & 0x10000u) && (f & 0x2000u) && !(f & 0x8000u)) {
                cls_[std::size_t(t)] = TerrainClass::Sand;
                if (s.tiles.size() < 10) s.tiles.push_back(std::uint16_t(t));
            } else if ((f & 0x8000u) && (f & 0x2000u)) {
                cls_[std::size_t(t)] = TerrainClass::Rock;
                if (r.tiles.size() < 15) r.tiles.push_back(std::uint16_t(t));
            }
        }
        if (!s.tiles.empty()) paint_.push_back(std::move(s));
        if (!r.tiles.empty()) paint_.push_back(std::move(r));
        border3_.assign(border3_.size(), -1);
        border4_.assign(border4_.size(), -1);
    }
}

TerrainClass TilesetKit::classOf(std::uint16_t tile) const {
    const unsigned t = tile & 0x0FFFu;
    return t < cls_.size() ? cls_[t] : TerrainClass::Other;
}

bool TilesetKit::isBorderOf(TerrainClass area, std::uint16_t tile) const {
    const TerrainClass c = classOf(tile);
    return (area == TerrainClass::Rock && c == TerrainClass::RockBorder) || (area == TerrainClass::Dunes && c == TerrainClass::DuneBorder);
}

int TilesetKit::paintGroupOf(TerrainClass c) const {
    for (std::size_t i = 0; i < paint_.size(); ++i)
        if (paint_[i].cls == c) return int(i);
    return -1;
}

std::uint16_t TilesetKit::pick(int g, int x, int y, std::uint32_t seed) const {
    if (g < 0 || g >= int(paint_.size()) || paint_[std::size_t(g)].tiles.empty()) return 0;
    const auto& tiles = paint_[std::size_t(g)].tiles;
    // A falling ladder: the first variant most often (as the plain tiles of the original maps), the rest evenly.
    const std::uint32_t h = mixHash(std::uint32_t(x) * 73856093u ^ std::uint32_t(y) * 19349663u ^ seed * 83492791u);
    if (h % 100 < 40) return tiles[0];
    return tiles[1 + (h >> 8) % std::max<std::size_t>(1, tiles.size() - 1)];
}

int TilesetKit::partner(int piece, bool mirrorX, bool mirrorY) const {
    if (piece < 0 || piece >= int(pieces_.size())) return -1;
    const Piece& p = pieces_[std::size_t(piece)];
    auto swap = [](char k, const char* a, const char* b) {
        for (int i = 0; a[i]; ++i) {
            if (k == a[i]) return b[i];
            if (k == b[i]) return a[i];
        }
        return k;
    };
    char k = p.key;
    if (mirrorX) k = swap(k, "E1ZWS24QA", "D5BRFXVTG");
    if (mirrorY) k = swap(k, "315WR2XQT", "CZBSF4VAG");
    if (k == p.key && (mirrorX || mirrorY) && std::strchr("3CED15ZBWRSF24XVQATG", k)) return -1;
    for (int i = 0; i < int(pieces_.size()); ++i)
        if (pieces_[std::size_t(i)].group == p.group && pieces_[std::size_t(i)].key == k && pieces_[std::size_t(i)].variant == 0) return i;
    return -1;
}

int TilesetKit::borderPiece(TerrainClass area, unsigned o) const {
    const auto& table = area == TerrainClass::Rock ? border3_ : border4_;
    enum { TL = 1, T = 2, TR = 4, L = 8, R = 16, BL = 32, B = 64, BR = 128 };
    const bool t = o & T, b = o & B, l = o & L, r = o & R;
    int key = -1;  // index into kBorderKeys
    if (!t && !b && !l && !r) {
        const unsigned d = o & (TL | TR | BL | BR);
        if (d == 0) return -1;
        if (d == BR) key = 8;        // W: inner corner, the sand diagonally bottom-right
        else if (d == BL) key = 9;   // R
        else if (d == TR) key = 10;  // S
        else if (d == TL) key = 11;  // F
        else return -2;
    } else if ((t && b) || (l && r)) {
        return -2;
    } else if (t && l) {
        if (o & BR) return -2;
        key = 4;  // 1: outer corner top-left
    } else if (t && r) {
        if (o & BL) return -2;
        key = 5;  // 5
    } else if (b && l) {
        if (o & TR) return -2;
        key = 6;  // Z
    } else if (b && r) {
        if (o & TL) return -2;
        key = 7;  // B
    } else if (t) {
        if (o & (BL | BR)) return -2;
        key = 0;  // 3
    } else if (b) {
        if (o & (TL | TR)) return -2;
        key = 1;  // C
    } else if (l) {
        if (o & (TR | BR)) return -2;
        key = 2;  // E
    } else {
        if (o & (TL | BL)) return -2;
        key = 3;  // D
    }
    const int p = table.empty() ? -1 : table[std::size_t(key)];
    return p >= 0 ? p : -2;
}

// ---- composing ----------------------------------------------------------------------------------------------

namespace {
bool inArea(const TilesetKit& kit, TerrainClass area, std::uint16_t tile) {
    const TerrainClass c = kit.classOf(tile);
    if (c == area || kit.isBorderOf(area, tile)) return true;
    // Cliffs and other pieces count as inside a rock area (no border is put against them).
    return area == TerrainClass::Rock && (c == TerrainClass::Cliff || c == TerrainClass::Other);
}
unsigned outsideMask(const ComposeTarget& t, const TilesetKit& kit, TerrainClass area, int x, int y) {
    static const int d[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    unsigned m = 0;
    for (int i = 0; i < 8; ++i) {
        const int nx = std::clamp(x + d[i][0], 0, t.width() - 1), ny = std::clamp(y + d[i][1], 0, t.height() - 1);
        if (!inArea(kit, area, t.tile(nx, ny))) m |= 1u << i;
    }
    return m;
}
}  // namespace

int recomposeBorders(ComposeTarget& t, const TilesetKit& kit, CellRect r, std::uint32_t seed) {
    r = r.clip(t.width(), t.height());
    int changed = 0;
    for (TerrainClass area : {TerrainClass::Rock, TerrainClass::Dunes}) {
        const int g = kit.paintGroupOf(area), sandGroup = kit.paintGroupOf(TerrainClass::Sand);
        if (g < 0 || sandGroup < 0) continue;
        // A few passes: a cell that cannot carry a 1 x 1 border leaves the area, which changes its neighbours.
        for (int pass = 0; pass < 6; ++pass) {
            bool again = false;
            for (int y = r.y; y < r.y + r.h; ++y)
                for (int x = r.x; x < r.x + r.w; ++x) {
                    const std::uint16_t cur = t.tile(x, y);
                    const TerrainClass c = kit.classOf(cur);
                    if (c != area && !kit.isBorderOf(area, cur)) continue;
                    const int p = kit.borderPiece(area, outsideMask(t, kit, area, x, y));
                    std::uint16_t want = cur;
                    if (p == -1) {
                        if (c != area) want = kit.pick(g, x, y, seed);
                    } else if (p == -2) {
                        want = kit.pick(sandGroup, x, y, seed);
                        again = true;
                    } else {
                        const Piece& pc = kit.pieces()[std::size_t(p)];
                        if (!(kit.isBorderOf(area, cur) && kit.pieces()[std::size_t(p)].tiles[0] == (cur & 0x0FFF))) want = pc.tiles[0];
                    }
                    if ((want & 0x0FFF) != (cur & 0x0FFF)) {
                        t.setTile(x, y, std::uint16_t((cur & 0xF000) | want));
                        ++changed;
                    }
                }
            if (!again) break;
        }
    }
    return changed;
}

int paintClass(ComposeTarget& t, const TilesetKit& kit, std::span<const std::pair<int, int>> cells, TerrainClass cls,
               std::uint32_t seed, bool overwrite) {
    const int g = kit.paintGroupOf(cls);
    if (g < 0) return 0;
    int changed = 0;
    CellRect box;
    for (const auto& [x, y] : cells) {
        if (x < 0 || y < 0 || x >= t.width() || y >= t.height()) continue;
        const std::uint16_t cur = t.tile(x, y);
        const TerrainClass c = kit.classOf(cur);
        if (!overwrite && (c == TerrainClass::Cliff || c == TerrainClass::Other)) continue;
        if (c == cls) continue;
        t.setTile(x, y, std::uint16_t((cur & 0xF000) | kit.pick(g, x, y, seed)));
        box = box.unite({x, y, 1, 1});
        ++changed;
    }
    if (!box.empty()) changed += recomposeBorders(t, kit, {box.x - 2, box.y - 2, box.w + 4, box.h + 4}, seed);
    return changed;
}

}  // namespace d2k::editor
