#pragma once
// The map generator (docs/map-generator.md; spec docs/superpowers/specs/2026-12-18-map-generator-design.md).
// A recipe (size, tileset, seed, options) -> a map built only from the tile numbers of the player's own tileset.
// Pure: no SDL, no OS calls, no floating point, no game RNG, no threads of its own. The same recipe and the same
// attribute table give the same map on every machine (golden hashes in game_test).

#include "formats/map.hpp"
#include "formats/tileatr.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace d2k::mapgen {

// Raised by any change that can alter an output (6.2): a recipe or map code of another version is refused, a saved map
// keeps working (it is cells, never "recipe plus changes").
inline constexpr std::uint16_t kGeneratorVersion = 2;  // 2: more rock (joined masses), long cliff lines, ridges first, spice off the mirror axes

enum class Tileset : std::uint8_t { Bgbs, Base, Bat, Ice, Tree, Wast, Xmas, kCount };
enum class Layout : std::uint8_t { Free, MirrorLeftRight, MirrorTopBottom, HalfTurn, MirrorBoth, QuarterTurn, EightWay, kCount };
enum class Layer : std::uint8_t { Terrain, Spice, Blooms, Worms, Starts, Decorations, Props, kCount };

// The tileset file and attribute table of a Tileset ("BLOXBGBS", "TILEATR3").
const char* tilesetFile(Tileset);
const char* tilesetAttributes(Tileset);
bool tilesetByName(std::string_view, Tileset&);  // "BGBS", "BLOXBGBS", "bgbs" ...

struct Options {  // 0..100 unless noted (spec 6.12)
    std::uint8_t rock = 50, cliffs = 50, dunes = 50, rough = 50, featureSize = 50;
    std::uint8_t spice = 50, thickSpice = 50, spiceFields = 50, homeSpice = 50, blooms = 50, worms = 50;
    std::uint8_t players = 4;  // 0 (no starts) or 2..8
    Layout layout = Layout::Free;
    std::uint8_t startRoom = 50, startArea = 100;
    std::uint8_t baseKit = 0;  // the lobby rule's default for this map: 0 none, 1 Outpost, 2 Base (SkirmishSetup::readyBases)
    std::uint8_t decorations = 50, props = 0;
    bool originalGame = false;  // hold the recipe to what the original game can load (<= 128, BLOXBGBS, 28 blooms)
    bool operator==(const Options&) const = default;
};

struct Recipe {
    std::uint16_t version = kGeneratorVersion, width = 128, height = 128;
    Tileset tileset = Tileset::Bgbs;
    std::uint32_t seed = 0;
    Options options;
    std::array<std::uint16_t, std::size_t(Layer::kCount)> reroll{};  // "re-roll spice" adds 1 to one entry
    bool operator==(const Recipe&) const = default;
};

// The map code: "OD2K-" + base 32 (Crockford) of the recipe with defaults left out, plus a check character.
std::string mapCode(const Recipe&);
bool fromMapCode(std::string_view, Recipe&, std::string* why);
// "size=200x160,seed=7,players=6,layout=mirror-lr,rock=70,..." (the command line form); also accepts a map code.
bool parseRecipe(std::string_view, Recipe&, std::string* why);
std::string describeRecipe(const Recipe&);  // the key=value form, every key

// The option rows for the editor's generic fields (editor spec 6.16). Labels are English tr() keys.
enum class OptionKind : std::uint8_t { Slider, Choice, Number, Switch, Seed, Size };
struct OptionRow {
    const char* id;     // "rock", the key of parseRecipe
    const char* group;  // "Map", "Terrain", "Resources", "Players", "Looks"
    OptionKind kind;
    int min, max, step, def;
    const char* label;  // English, the tr() key
    const char* hint;
    std::span<const char* const> choices;  // Choice rows
};
std::span<const OptionRow> optionRows();
int optionValue(const Recipe&, std::string_view id);              // -1: no such row
bool setOptionValue(Recipe&, std::string_view id, int value);     // clamps; false: no such row

struct Limits {
    int deviceCap = 1024;    // longest side this device may make
    int maxSide = 1024;      // what the generator makes now (the large-maps enabled size)
    bool experimental = false, originalRules = true, byteRules = true;
    int bloomLimit = 28;     // 0 = none (large rule set)
    int maxPlayers = 8;
    bool canBeOriginal = true;  // may be written for the original game (<= 128)
};
Limits limitsFor(int width, int height, int deviceCap);
Recipe nearestValid(const Recipe&, const Limits&, std::vector<std::string>* changed);
// Styles: 0 Classic, 1 Open desert, 2 Broken land, 3 Highlands, 4 Spice rich.
Options styleOptions(int style);
inline constexpr int kStyleCount = 5;

// What the generator was asked and what it made (6.10). Plain data for the UI.
struct SiteReport {
    int x = 0, y = 0;            // the site centre
    std::vector<std::array<int, 2>> flags;
    int buildable = 0;           // buildable cells joined to the first flag
    bool block6 = false;         // a buildable 6 x 6 inside
    int spice30 = 0, spice60 = 0;  // spice units (thin 1, thick 2) within 30 / 60 vehicle steps
    int nearestSpice = -1;       // vehicle steps to the nearest spice cell
    int toNearestSite = -1;      // vehicle steps to the nearest other site
    bool deploy = true;          // every flag's 5 x 5 buildable
};
struct Report {
    int width = 0, height = 0;
    std::string ruleSet;          // "original", "byte", "experimental"
    int buildablePct10 = 0, blockedPct10 = 0, dunePct10 = 0, spicePct10 = 0, thickPct10 = 0;  // per mille of the cells
    int landforms = 0, cliffRuns = 0, cliffRunsDropped = 0, ridges = 0, decorations = 0;
    int blooms = 0, wormSpots = 0, flags = 0;
    std::vector<SiteReport> sites;
    bool oneLand = true;          // every flag reaches every other by vehicle with straight steps
    int pocketCells = 0;          // drivable cells cut off from the main area
    int maxDetourPct = 0;         // longest detour between neighbouring sites, percent of the city-block distance
    int badJoins = 0;             // neighbouring tile pairs outside the description (0 by construction)
    bool worksInOriginal = false;
    std::vector<std::string> repairs, problems, notes;
    std::uint64_t hash = 0;       // of tiles and specials (the golden-hash value)
    int micros = 0;               // time taken (filled by the caller that measures it; 0 inside the pure function)
};

// A generated map: the classic grid (tile 0..799 and special per cell, the .MAP form, also above 128 for the
// large-map path of dev up to 1024), the recipe and the report. The editor takes it as is.
struct GeneratedMap {
    Recipe recipe;
    formats::MapFile map;
    Report report;
    int players = 0;
};

using JobRunner = std::function<void(int jobs, const std::function<void(int job)>&)>;  // may run jobs in any order

// The whole build. `attributes` = the player's TILEATRn.BIN of the recipe's tileset (passability and buildability are
// always read from it). `jobs` may be empty (then everything runs on the calling thread).
GeneratedMap generate(const Recipe&, const formats::TileAtr& attributes, const JobRunner& jobs = {});

// The checks of 6.10 for any classic grid (the editor's "Check map", --mapgen-check).
Report check(const formats::MapFile&, const formats::TileAtr& attributes, Tileset tileset = Tileset::Bgbs);

// FNV-1a 64 over width, height, tiles and specials.
std::uint64_t mapHash(const formats::MapFile&);

// The keys a generated map carries next to it (the map's .ini, [OpenD2K] section; editor spec 6.9).
std::string sidecarIni(const GeneratedMap&);

// The generator's picture of ground kinds (one byte per texel, at most maxTexels on the longer side), for previews.
enum class Kind : std::uint8_t { Sand, Dunes, Rock, Rim, Cliff, Rough, ThinSpice, ThickSpice, Bloom, Worm, Start };
std::vector<std::uint8_t> overview(const GeneratedMap&, const formats::TileAtr&, int maxTexels, int& outW, int& outH);

}  // namespace d2k::mapgen
