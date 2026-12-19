#include "mapgen/description.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>

namespace d2k::mapgen {

namespace {

#include "mapgen/tileset_data.inc"

// The plain sets (identical in all seven attribute tables; tools/mission/tile_rules.py). Weights: our own falling
// ladders (the originals use their variants unevenly, spec 4.1), not counts.
constexpr std::uint16_t kSand[] = {48, 49, 50, 51, 52, 68, 69, 70, 71, 72};
constexpr std::uint8_t kSandW[] = {12, 9, 7, 5, 4, 8, 6, 4, 2, 1};
constexpr std::uint16_t kRock[] = {552, 553, 554, 555, 556, 572, 573, 574, 575, 576, 592, 593, 594, 595, 596};
constexpr std::uint8_t kRockW[] = {10, 8, 6, 5, 3, 9, 7, 5, 3, 2, 6, 4, 3, 2, 1};
constexpr std::uint16_t kDune[] = {63, 64, 65, 66, 81, 83, 84, 103, 104};
constexpr std::uint8_t kDuneW[] = {8, 6, 5, 3, 7, 5, 4, 3, 2};
constexpr char kBorderKeys[] = "3CED15ZBWRSF";

int keyIndex(char k) {
    const char* p = std::strchr(kBorderKeys, k);
    return p && k ? int(p - kBorderKeys) : -1;
}

bool inTable(std::span<const std::uint32_t> t, std::uint32_t v) { return std::binary_search(t.begin(), t.end(), v); }

}  // namespace

TilesetDescription::TilesetDescription(Tileset ts) {
    pieces_.reserve(std::size(kPieces));
    for (std::size_t i = 0; i < std::size(kPieces); ++i) {
        const PieceRow& r = kPieces[i];
        Piece p;
        p.index = int(i);
        p.group = r.group;
        p.key = r.key;
        p.var = r.var;
        p.w = r.w;
        p.h = r.h;
        p.weight = r.weight;
        p.ports = r.ports;
        p.joint = r.joint;
        p.end = r.end;
        std::memcpy(p.tiles, r.tiles, sizeof p.tiles);
        // tile_rules.py order: for each column the cell above and below, then for each row the cell left and right
        std::size_t k = 0;
        const std::size_t n = std::strlen(r.around);
        for (int x = 0; x < p.w; ++x) {
            p.around.push_back({x, -1, k < n ? r.around[k] : '?'});
            ++k;
            p.around.push_back({x, p.h, k < n ? r.around[k] : '?'});
            ++k;
        }
        for (int y = 0; y < p.h; ++y) {
            p.around.push_back({-1, y, k < n ? r.around[k] : '?'});
            ++k;
            p.around.push_back({p.w, y, k < n ? r.around[k] : '?'});
            ++k;
        }
        pieces_.push_back(std::move(p));
    }
    for (const NextRow& n : kNext) pieces_[n.from].next.push_back({n.to, n.dx, n.dy, n.edge, n.weight});
    borders_.assign(2 * 12, {});
    for (const Piece& p : pieces_) {
        for (int j = 0; j < p.h; ++j)
            for (int i = 0; i < p.w; ++i) {
                const std::uint16_t t = p.tile(i, j);
                if (t < 800) {
                    vocab_[t] = 1;
                    if (!group_[t]) group_[t] = std::uint8_t(p.group);
                }
            }
        if ((p.group == kRockEdge || p.group == kDuneEdge) && p.w == 1 && p.h == 1) {
            const int k = keyIndex(p.key);
            if (k >= 0) borders_[std::size_t((p.group - kRockEdge) * 12 + k)].push_back(&p);
        }
    }
    for (std::uint16_t t : kSand) vocab_[t] = 1, cls_[t] = 1;
    for (std::uint16_t t : kRock) vocab_[t] = 1, cls_[t] = 2;
    for (std::uint16_t t : kDune) vocab_[t] = 1, cls_[t] = 3;
    for (const DecorRow& d : kDecor) {
        if (d.tileset != std::uint8_t(ts)) continue;
        Decoration o;
        o.ground = d.ground;
        o.w = d.w;
        o.h = d.h;
        o.weight = d.weight;
        std::memcpy(o.tiles, d.tiles, sizeof o.tiles);
        decor_.push_back(o);
    }
}

const TilesetDescription& TilesetDescription::get(Tileset ts) {
    static std::once_flag once[std::size_t(Tileset::kCount)];
    static const TilesetDescription* made[std::size_t(Tileset::kCount)] = {};
    const std::size_t i = std::size_t(ts) < std::size_t(Tileset::kCount) ? std::size_t(ts) : 0;
    std::call_once(once[i], [&] { made[i] = new TilesetDescription(Tileset(i)); });
    return *made[i];
}

std::span<const std::uint16_t> TilesetDescription::plainSand() const { return kSand; }
std::span<const std::uint16_t> TilesetDescription::plainRock() const { return kRock; }
std::span<const std::uint16_t> TilesetDescription::plainDunes() const { return kDune; }
std::span<const std::uint8_t> TilesetDescription::plainSandWeights() const { return kSandW; }
std::span<const std::uint8_t> TilesetDescription::plainRockWeights() const { return kRockW; }
std::span<const std::uint8_t> TilesetDescription::plainDuneWeights() const { return kDuneW; }

const std::vector<const Piece*>& TilesetDescription::borders(int group, char key) const {
    static const std::vector<const Piece*> none;
    const int k = keyIndex(key);
    if ((group != kRockEdge && group != kDuneEdge) || k < 0) return none;
    return borders_[std::size_t((group - kRockEdge) * 12 + k)];
}

const Piece* TilesetDescription::diagonal(int group, char key) const {
    for (const Piece& p : pieces_)
        if (p.group == group && p.key == key && p.w == 2 && p.h == 2) return &p;
    return nullptr;
}

std::uint16_t TilesetDescription::fold(std::uint16_t t) const {
    if (t < 800 && cls_[t] == 1) return kFoldSand;
    if (t < 800 && cls_[t] == 2) return kFoldRock;
    return t;
}

bool TilesetDescription::okH(std::uint16_t a, std::uint16_t b) const {
    if (!inVocabulary(a) || !inVocabulary(b)) return true;
    return inTable(kPairsH, (std::uint32_t(fold(a)) << 16) | fold(b));
}

bool TilesetDescription::okV(std::uint16_t a, std::uint16_t b) const {
    if (!inVocabulary(a) || !inVocabulary(b)) return true;
    return inTable(kPairsV, (std::uint32_t(fold(a)) << 16) | fold(b));
}

const char* tilesetFile(Tileset t) {
    static const char* const n[] = {"BLOXBGBS", "BLOXBASE", "BLOXBAT", "BLOXICE", "BLOXTREE", "BLOXWAST", "BLOXXMAS"};
    return n[std::size_t(t) < 7 ? std::size_t(t) : 0];
}

const char* tilesetAttributes(Tileset t) {
    static const char* const n[] = {"TILEATR3", "TILEATR2", "TILEATR6", "TILEATR5", "TILEATR1", "TILEATR4", "TILEATR7"};
    return n[std::size_t(t) < 7 ? std::size_t(t) : 0];
}

bool tilesetByName(std::string_view s, Tileset& out) {
    std::string u;
    for (char c : s) u += char(c >= 'a' && c <= 'z' ? c - 32 : c);
    if (u.rfind("BLOX", 0) == 0) u = u.substr(4);
    static const char* const n[] = {"BGBS", "BASE", "BAT", "ICE", "TREE", "WAST", "XMAS"};
    for (int i = 0; i < 7; ++i)
        if (u == n[i]) {
            out = Tileset(i);
            return true;
        }
    return false;
}

}  // namespace d2k::mapgen
