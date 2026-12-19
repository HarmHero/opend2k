#pragma once
// Decoration props (docs/decoration-props.md; ROADMAP "map decoration props", owner 2026-11-30, TAK02): the objects
// the original tilesets paint into the terrain (wrecks, bones, ruins, ...) found per map from their tile numbers
// and drawn as our own props in Enhanced / 3D: a clean ground tile under each one (sand or rock, as the tile's own
// ground), our 3D model in Graphics: 3D, a sprite rendered from that model in Enhanced 2D. Original keeps the
// tiles. Render only: the World's cells (tile numbers, TILEATR flags: blocked / passable) are never touched, so
// the simulation is unchanged. A prop without a model in any art pack keeps the original painted tiles.
//
// Pure (no SDL): the table (decor_table.inc: tile numbers, prop ids, ground per cell), the detection, the clean
// ground remap and the editor / generator helpers. Tested by game_test.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace d2k::render::decor {

constexpr int kMaxCells = 24;  // the largest footprint (w * h) in the table

// One way a prop appears in a tileset: its tiles in a w x h block (row-major, -1 = a cell not part of it).
struct Member {
    const char* prop;     // prop id = the model's name: models/props/<prop>.glb
    const char* tileset;  // BLOXBASE, BLOXBAT, ...
    int w, h;
    std::int16_t tiles[kMaxCells];
    const char* ground;   // per cell: 's' sand, 'r' rock ('-' not part of it)
    int yaw;              // degrees clockwise from above
    float scale;
};

// Every member of the table, and the ones of a tileset (name with or without .R16, any case).
const std::vector<Member>& members();
std::vector<int> membersOf(std::string_view tileset);
// The distinct prop ids, table order.
std::vector<std::string> propIds();
// The plain sand / rock tiles every stock tileset paints with (D2kEditor paint groups): the clean ground.
int cleanSandTile(int variant);
int cleanRockTile(int variant);

// A prop placed on a map: member `member` with its block's top-left cell at (x, y) (it may stick out of the map
// when the map has only part of the block). cells: bit (dy * w + dx) set = that cell holds the member's tile.
struct Instance {
    int member = -1;
    int x = 0, y = 0;
    std::uint32_t cells = 0;
    int matched() const;  // cells set
    // The footprint centre in world pixels (32 per cell), the rotation (radians, clockwise from above) and scale.
    float centreX() const;
    float centreY() const;
    float yawRad() const;
    float scale() const;
    const Member& def() const;
};

// Tile number of cell (x, y) of a map (masked with 0x0FFF by the caller as the game does).
using TileFn = std::function<int(int x, int y)>;

// Every decoration on a w x h map of `tileset`: each cell holding a member's tile votes for the block position its
// tile implies; one instance per voted (member, position), so every decoration cell belongs to exactly one
// instance (a partly painted block still gets its prop). Row-major order of the first cell: deterministic.
std::vector<Instance> detect(std::string_view tileset, int w, int h, const TileFn& tileAt);

// The render-side layer of one map (Session / editor): the instances whose prop has a model, the clean ground
// remap for the tile atlas and the per-cell prop mask (the terrain keeps its boulders / clutter off them).
class Layer {
public:
    // hasModel(prop id): the art packs have models/props/<id>.glb (nullptr = every prop counts as present: tests).
    void build(std::string_view tileset, int w, int h, const TileFn& tileAt,
               const std::function<bool(const std::string&)>& hasModel);
    void clear();
    bool empty() const { return active_.empty(); }
    int width() const { return w_; }
    int height() const { return h_; }
    const std::vector<Instance>& instances() const { return active_; }  // with a model
    const std::vector<Instance>& all() const { return all_; }           // every decoration found
    // Tile atlas remap (tile count entries): -1 keep, else the clean tile whose pixels replace this tile's.
    // Only tiles of props that have a model are remapped (the others keep their painted art).
    const std::vector<int>& tileRemap() const { return remap_; }
    std::vector<int> tileRemap(int tileCount) const;
    // Cell (x, y) is under a drawn prop: the terrain puts no boulders, faces or clutter there.
    bool propCell(int x, int y) const;
    const std::vector<std::uint8_t>& propMask() const { return mask_; }
    // A drawn instance still stands: at least one of its cells keeps its tile (a mission's ChangeMapTile may
    // repaint the ground).
    bool standing(const Instance& in, const TileFn& tileAt) const;

private:
    int w_ = 0, h_ = 0;
    std::vector<Instance> all_, active_;
    std::vector<int> remap_;
    std::vector<std::uint8_t> mask_;
};

// Editor / generator: the tiles a member writes (the original format), cell by cell: (x, y, tile) for each of
// its cells inside a w x h map, ground cells of the block not part of it skipped.
struct TileWrite {
    int x, y, tile;
};
std::vector<TileWrite> tilesFor(int member, int x, int y, int mapW, int mapH);
// The member of `prop` in `tileset` (the first: the full block), -1 when this tileset has no such prop.
int memberFor(std::string_view tileset, std::string_view prop);

}  // namespace d2k::render::decor
