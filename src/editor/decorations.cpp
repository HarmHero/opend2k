#include "editor/decorations.hpp"

#include "editor/history.hpp"

#include <algorithm>

namespace d2k::editor {

namespace dc = render::decor;

namespace {

dc::TileFn tilesOf(const MapDocument& d) {
    return [&d](int x, int y) { return int(d.cell(x, y).tile & 0x0FFF); };
}

void writeTile(MapDocument& d, EditCommand& c, int x, int y, int tile) {
    if (!d.inside(x, y)) return;
    CellData cd = d.cell(x, y);
    cd.tile = std::uint16_t((cd.tile & 0xF000) | (tile & 0x0FFF));
    c.setCell(d, x, y, cd);
}

// The instance's cells back to clean ground (its own ground class per cell).
void clearInstance(MapDocument& d, EditCommand& c, const dc::Instance& in) {
    const dc::Member& m = in.def();
    for (int k = 0; k < m.w * m.h; ++k) {
        if (!(in.cells >> k & 1u)) continue;
        const int x = in.x + k % m.w, y = in.y + k / m.w;
        writeTile(d, c, x, y, m.ground[k] == 'r' ? dc::cleanRockTile(x * 7 + y * 3) : dc::cleanSandTile(x * 7 + y * 3));
    }
}

void writeMember(MapDocument& d, EditCommand& c, int member, int x, int y) {
    for (const auto& t : dc::tilesFor(member, x, y, d.width(), d.height())) writeTile(d, c, t.x, t.y, t.tile);
}

}  // namespace

std::vector<dc::Instance> decorations(const MapDocument& d) {
    if (d.width() <= 0) return {};
    return dc::detect(d.tileset(), d.width(), d.height(), tilesOf(d));
}

int decorationAt(const std::vector<dc::Instance>& all, int x, int y) {
    for (int i = 0; i < int(all.size()); ++i) {
        const dc::Instance& in = all[std::size_t(i)];
        const dc::Member& m = in.def();
        const int k = (y - in.y) * m.w + (x - in.x);
        if (x >= in.x && y >= in.y && x < in.x + m.w && y < in.y + m.h && (in.cells >> k & 1u)) return i;
    }
    return -1;
}

std::vector<std::string> decorationPalette(const MapDocument& d) {
    std::vector<std::string> out;
    for (int mi : dc::membersOf(d.tileset())) {
        const std::string id = dc::members()[std::size_t(mi)].prop;
        if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    }
    return out;
}

bool placeDecoration(MapDocument& d, EditCommand& c, std::string_view prop, int x, int y) {
    const int mi = dc::memberFor(d.tileset(), prop);
    if (mi < 0) return false;
    writeMember(d, c, mi, x, y);
    return true;
}

bool removeDecorationAt(MapDocument& d, EditCommand& c, int x, int y) {
    const auto all = decorations(d);
    const int i = decorationAt(all, x, y);
    if (i < 0) return false;
    clearInstance(d, c, all[std::size_t(i)]);
    return true;
}

bool moveDecorationAt(MapDocument& d, EditCommand& c, int x, int y, int dx, int dy) {
    const auto all = decorations(d);
    const int i = decorationAt(all, x, y);
    if (i < 0) return false;
    const dc::Instance in = all[std::size_t(i)];
    clearInstance(d, c, in);
    writeMember(d, c, in.member, in.x + dx, in.y + dy);  // (moved whole: a partly painted block is completed)
    return true;
}

bool turnDecorationAt(MapDocument& d, EditCommand& c, int x, int y) {
    const auto all = decorations(d);
    const int i = decorationAt(all, x, y);
    if (i < 0) return false;
    const dc::Instance in = all[std::size_t(i)];
    const std::vector<int> ms = dc::membersOf(d.tileset());
    std::vector<int> same;
    for (int mi : ms)
        if (std::string_view(dc::members()[std::size_t(mi)].prop) == in.def().prop) same.push_back(mi);
    if (same.size() < 2) return false;
    const auto at = std::find(same.begin(), same.end(), in.member);
    const int next = same[std::size_t((at - same.begin() + 1) % std::ptrdiff_t(same.size()))];
    clearInstance(d, c, in);
    writeMember(d, c, next, in.x, in.y);
    return true;
}

}  // namespace d2k::editor
