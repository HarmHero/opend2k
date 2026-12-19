#pragma once
// Map editor: decoration props as objects (docs/decoration-props.md, docs/map-editor.md "Decorations"). A
// decoration is the block of original tiles a tileset paints a wreck / bones / a ruin with (render/decor_props.hpp);
// the editor shows each block as ONE object that can be placed, moved, turned (the next variant of the same prop in
// this tileset: the original tiles cannot turn) and removed. The document keeps only the tiles, so saving in the
// original format writes exactly the original tiles (and the game finds the prop again when it loads the map).
// Removing a decoration paints the clean ground of its cells (sand or rock, as its own ground).

#include "editor/document.hpp"
#include "render/decor_props.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace d2k::editor {

class EditCommand;

// The decorations of the document (every block found in its tiles; render::decor::detect).
std::vector<render::decor::Instance> decorations(const MapDocument& d);
// The decoration covering cell (x, y) (index into decorations()), -1 none.
int decorationAt(const std::vector<render::decor::Instance>& all, int x, int y);
// The props this document's tileset has (palette order = the table's).
std::vector<std::string> decorationPalette(const MapDocument& d);

// Edits, recorded in c. Place: the prop's first member of the tileset with its block's top-left at (x, y) (cells
// outside the map are skipped); false when the tileset has no such prop.
bool placeDecoration(MapDocument& d, EditCommand& c, std::string_view prop, int x, int y);
bool removeDecorationAt(MapDocument& d, EditCommand& c, int x, int y);
bool moveDecorationAt(MapDocument& d, EditCommand& c, int x, int y, int dx, int dy);
// The next member of the same prop in the tileset (a variant / another rotation), same top-left.
bool turnDecorationAt(MapDocument& d, EditCommand& c, int x, int y);

}  // namespace d2k::editor
