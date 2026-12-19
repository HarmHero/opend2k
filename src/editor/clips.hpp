#pragma once
// Copied parts of a map (owner 2026-12-19): the clipboard history (every copy / cut, most recent first) and the named
// stamps kept in the user maps folder across sessions and maps (`<userMapsDir>/.stamps/<id>.d2kstamp`). Pure: the
// platform reads and writes the files through the write gate; this file only turns a fragment into bytes and back,
// and turns / mirrors a fragment.

#include "editor/document.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace d2k::editor {

// A copied region (spec 6.7): cells with a mask, the objects relative to its corner, its tileset.
struct Fragment {
    int w = 0, h = 0;
    std::vector<CellData> cells;
    std::vector<std::uint8_t> mask;
    std::vector<MapObject> objects;  // x, y relative
    std::string tileset;
    // Set by turn / mirror: the tiles are no longer the original art in place, so a paste paints the ground classes
    // (the composer picks the variants and the borders again); cliffs and other pieces are left out.
    bool byClass = false;
    bool empty() const { return w <= 0 || h <= 0; }
};

struct Clip {
    std::uint32_t id = 0;
    Fragment f;
    std::string name;   // a stamp's name (data, typed by the player)
    bool stamp = false; // kept in the user maps folder
};

constexpr int kClipHistory = 20;

// The stamp file: "D2KSTAMP" 1, then the name, the tileset, w, h, cells (tile u16, spice u8, mask u8), objects.
std::vector<std::uint8_t> encodeStamp(const Clip& c);
std::optional<Clip> decodeStamp(const std::vector<std::uint8_t>& bytes);  // nullopt: not a stamp / damaged

// Turned a quarter turn clockwise / mirrored left-right. `footprint` gives a building's size (w, h) so its anchor
// stays the top-left of its image. Ground tiles keep their class (Fragment::byClass is set).
using FootprintFn = std::pair<int, int> (*)(const void* ctx, const MapObject& o);
Fragment turnFragment(const Fragment& f, FootprintFn fp, const void* ctx);
Fragment mirrorFragment(const Fragment& f, FootprintFn fp, const void* ctx);

// A document with a new size (owner 2026-12-19, "Resize"): `anchor` 0..8 = where the old map stays (row-major: top-left,
// top, top-right, left, centre, right, bottom-left, bottom, bottom-right). Cells outside are cropped, new cells get
// `fill` (sand); objects whose anchor falls outside are dropped. Everything else (mission, texts, provenance) is kept.
MapDocument resizedDocument(const MapDocument& d, int width, int height, int anchor, CellData fill, int* droppedObjects = nullptr);

}  // namespace d2k::editor
