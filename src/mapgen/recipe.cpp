// Recipes, map codes, option rows, limits (spec 6.11 - 6.13).

#include "mapgen/mapgen.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace d2k::mapgen {

namespace {

const char* const kLayoutNames[] = {"free", "mirror-lr", "mirror-tb", "half-turn", "mirror-both", "quarter-turn", "eight-way"};
const char* const kTilesetNames[] = {"BLOXBGBS", "BLOXBASE", "BLOXBAT", "BLOXICE", "BLOXTREE", "BLOXWAST", "BLOXXMAS"};
const char* const kKitNames[] = {"MCV + army", "Outpost", "Base", "Full base"};
const char* const kLayoutLabels[] = {"Free", "Mirror left-right", "Mirror top-bottom", "Half turn", "Mirror both ways", "Quarter turn", "Eight-way"};

// The rows (6.12); the order is also the order of the map code's option indices (append only).
const OptionRow kRows[] = {
    {"size", "Map", OptionKind::Size, 32, 1024, 1, 128, "Size", "Cells per side", {}},
    {"tileset", "Map", OptionKind::Choice, 0, 6, 1, 0, "Tileset", "The look of the ground", kTilesetNames},
    {"seed", "Map", OptionKind::Seed, 0, 0x7fffffff, 1, 0, "Seed", "The same seed gives the same map", {}},
    {"rock", "Terrain", OptionKind::Slider, 0, 100, 1, 50, "Rock", "Buildable plateaus", {}},
    {"cliffs", "Terrain", OptionKind::Slider, 0, 100, 1, 50, "Cliffs", "Cliff lines along plateaus and ridges in the sand", {}},
    {"dunes", "Terrain", OptionKind::Slider, 0, 100, 1, 50, "Dunes", "Slow ground", {}},
    {"rough", "Terrain", OptionKind::Slider, 0, 100, 1, 50, "Rough ground", "Outcrops, rubble and cliff-ringed mesas (mountains)", {}},
    {"feature", "Terrain", OptionKind::Slider, 0, 100, 1, 50, "Feature size", "Many small landforms / few large ones", {}},
    {"spice", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Spice", "Spice cells on the map", {}},
    {"thick", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Thick spice", "Share of the spice that is thick", {}},
    {"fields", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Spice fields", "Many small fields / few large ones", {}},
    {"home-spice", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Home spice", "Spice near every start", {}},
    {"blooms", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Spice blooms", "Blooms per area", {}},
    {"worms", "Resources", OptionKind::Slider, 0, 100, 1, 50, "Worm spots", "Sandworm starts", {}},
    {"players", "Players", OptionKind::Number, 0, 8, 1, 4, "Players", "Start positions (0: none)", {}},
    {"layout", "Players", OptionKind::Choice, 0, 6, 1, 0, "Layout", "Mirrored and turned maps are fair by construction", kLayoutLabels},
    {"start-room", "Players", OptionKind::Slider, 0, 100, 1, 50, "Start room", "Buildable cells at every start", {}},
    {"start-area", "Players", OptionKind::Slider, 0, 100, 1, 100, "Start area", "Maps above 1024: how far apart the starts are", {}},
    {"bases", "Players", OptionKind::Choice, 0, 3, 1, 0, "Ready bases", "What every player starts with", kKitNames},
    {"decorations", "Looks", OptionKind::Slider, 0, 100, 1, 50, "Decorations", "Craters, rubble and wrecks", {}},
    {"props", "Looks", OptionKind::Slider, 0, 100, 1, 0, "Decoration props", "Wrecks, bones and ruins (our props in Enhanced / 3D): 0 none, 50 a few, 100 many", {}},
    {"original", "Map", OptionKind::Switch, 0, 1, 1, 0, "Works in the original game", "Maps up to 128 x 128 on BLOXBGBS", {}},
};

std::uint8_t* sliderOf(Options& o, std::string_view id) {
    if (id == "rock") return &o.rock;
    if (id == "cliffs") return &o.cliffs;
    if (id == "dunes") return &o.dunes;
    if (id == "rough") return &o.rough;
    if (id == "feature") return &o.featureSize;
    if (id == "spice") return &o.spice;
    if (id == "thick") return &o.thickSpice;
    if (id == "fields") return &o.spiceFields;
    if (id == "home-spice") return &o.homeSpice;
    if (id == "blooms") return &o.blooms;
    if (id == "worms") return &o.worms;
    if (id == "players") return &o.players;
    if (id == "start-room") return &o.startRoom;
    if (id == "start-area") return &o.startArea;
    if (id == "bases") return &o.baseKit;
    if (id == "decorations") return &o.decorations;
    if (id == "props") return &o.props;
    return nullptr;
}

constexpr char kB32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // Crockford

int b32Value(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 32);
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    const char* p = std::strchr(kB32, c);
    return p && c ? int(p - kB32) : -1;
}

std::uint32_t fnv32(const std::vector<std::uint8_t>& b) {
    std::uint32_t h = 2166136261u;
    for (std::uint8_t v : b) h = (h ^ v) * 16777619u;
    return h;
}

void putVar(std::vector<std::uint8_t>& b, std::uint32_t v) {
    while (v >= 0x80) {
        b.push_back(std::uint8_t(v | 0x80));
        v >>= 7;
    }
    b.push_back(std::uint8_t(v));
}

bool getVar(const std::vector<std::uint8_t>& b, std::size_t& i, std::uint32_t& v) {
    v = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (i >= b.size()) return false;
        const std::uint8_t c = b[i++];
        v |= std::uint32_t(c & 0x7f) << shift;
        if (!(c & 0x80)) return true;
    }
    return false;
}

}  // namespace

std::span<const OptionRow> optionRows() { return kRows; }

int optionValue(const Recipe& r, std::string_view id) {
    if (id == "size") return std::max(r.width, r.height);
    if (id == "tileset") return int(r.tileset);
    if (id == "seed") return int(r.seed & 0x7fffffff);
    if (id == "layout") return int(r.options.layout);
    if (id == "original") return r.options.originalGame ? 1 : 0;
    Options o = r.options;
    if (const std::uint8_t* v = sliderOf(o, id)) return *v;
    return -1;
}

bool setOptionValue(Recipe& r, std::string_view id, int v) {
    for (const OptionRow& row : kRows) {
        if (id != row.id) continue;
        v = std::clamp(v, row.min, row.max);
        if (id == "size") r.width = r.height = std::uint16_t(v);
        else if (id == "tileset") r.tileset = Tileset(v);
        else if (id == "seed") r.seed = std::uint32_t(v);
        else if (id == "layout") r.options.layout = Layout(v);
        else if (id == "original") r.options.originalGame = v != 0;
        else if (std::uint8_t* s = sliderOf(r.options, id)) *s = std::uint8_t(v);
        return true;
    }
    return false;
}

std::string mapCode(const Recipe& r) {
    std::vector<std::uint8_t> b;
    putVar(b, r.version);
    putVar(b, r.width);
    putVar(b, r.height);
    putVar(b, std::uint32_t(r.tileset));
    putVar(b, r.seed);
    // options that differ from the defaults: (row index, value)
    const Recipe def;
    for (std::size_t i = 0; i < std::size(kRows); ++i) {
        const std::string_view id = kRows[i].id;
        if (id == "size" || id == "tileset" || id == "seed") continue;
        const int v = optionValue(r, id);
        if (v != optionValue(def, id)) {
            putVar(b, std::uint32_t(i));
            putVar(b, std::uint32_t(v));
        }
    }
    for (std::size_t l = 0; l < r.reroll.size(); ++l)
        if (r.reroll[l]) {
            putVar(b, std::uint32_t(100 + l));
            putVar(b, r.reroll[l]);
        }
    std::string s = "OD2K-";
    std::uint32_t acc = 0;
    int bits = 0;
    for (std::uint8_t v : b) {
        acc = (acc << 8) | v;
        bits += 8;
        while (bits >= 5) {
            s += kB32[(acc >> (bits - 5)) & 31];
            bits -= 5;
        }
    }
    if (bits) s += kB32[(acc << (5 - bits)) & 31];
    s += kB32[fnv32(b) & 31];
    return s;
}

bool fromMapCode(std::string_view code, Recipe& out, std::string* why) {
    auto fail = [&](const char* w) {
        if (why) *why = w;
        return false;
    };
    std::string s;
    for (char c : code)
        if (c != ' ' && c != '\n' && c != '\r' && c != '\t') s += c;
    if (s.size() < 6 || (s.rfind("OD2K-", 0) != 0 && s.rfind("od2k-", 0) != 0)) return fail("not a map code (it starts with OD2K-)");
    s = s.substr(5);
    std::vector<int> vals;
    for (char c : s) {
        if (c == '-') continue;
        const int v = b32Value(c);
        if (v < 0) return fail("the map code has a character that does not belong in it");
        vals.push_back(v);
    }
    if (vals.size() < 2) return fail("the map code is too short");
    const int check = vals.back();
    vals.pop_back();
    std::vector<std::uint8_t> b;
    std::uint32_t acc = 0;
    int bits = 0;
    for (int v : vals) {
        acc = (acc << 5) | std::uint32_t(v);
        bits += 5;
        if (bits >= 8) {
            b.push_back(std::uint8_t((acc >> (bits - 8)) & 0xff));
            bits -= 8;
        }
    }
    if (int(fnv32(b) & 31) != check) return fail("the map code is mistyped (its check character does not match)");
    std::size_t i = 0;
    std::uint32_t version, w, h, ts, seed;
    if (!getVar(b, i, version) || !getVar(b, i, w) || !getVar(b, i, h) || !getVar(b, i, ts) || !getVar(b, i, seed))
        return fail("the map code is too short");
    if (version != kGeneratorVersion) return fail("the map code was made by another version of the generator");
    Recipe r;
    r.width = std::uint16_t(w);
    r.height = std::uint16_t(h);
    if (ts >= std::uint32_t(Tileset::kCount)) return fail("unknown tileset in the map code");
    r.tileset = Tileset(ts);
    r.seed = seed;
    while (i < b.size()) {
        std::uint32_t k, v;
        if (!getVar(b, i, k) || !getVar(b, i, v)) return fail("the map code is damaged");
        if (k >= 100 && k < 100 + r.reroll.size()) r.reroll[k - 100] = std::uint16_t(v);
        else if (k < std::size(kRows)) setOptionValue(r, kRows[k].id, int(v));
        else return fail("the map code has an option this version does not know");
    }
    out = r;
    return true;
}

bool parseRecipe(std::string_view text, Recipe& out, std::string* why) {
    std::string s(text);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n')) s.pop_back();
    if (s.rfind("OD2K-", 0) == 0 || s.rfind("od2k-", 0) == 0) return fromMapCode(s, out, why);
    Recipe r = out;
    std::size_t p = 0;
    while (p < s.size()) {
        std::size_t e = s.find_first_of(", ", p);
        if (e == std::string::npos) e = s.size();
        const std::string kv = s.substr(p, e - p);
        p = e + 1;
        if (kv.empty()) continue;
        const std::size_t eq = kv.find('=');
        if (eq == std::string::npos) {
            if (why) *why = "expected key=value: " + kv;
            return false;
        }
        const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
        if (k == "size") {
            int a = 0, b = 0;
            if (std::sscanf(v.c_str(), "%dx%d", &a, &b) == 2) r.width = std::uint16_t(a), r.height = std::uint16_t(b);
            else if (std::sscanf(v.c_str(), "%d", &a) == 1) r.width = r.height = std::uint16_t(a);
        } else if (k == "tileset") {
            if (!tilesetByName(v, r.tileset)) {
                if (why) *why = "unknown tileset " + v;
                return false;
            }
        } else if (k == "seed") {
            r.seed = std::uint32_t(std::strtoul(v.c_str(), nullptr, 10));
        } else if (k == "layout") {
            bool found = false;
            for (int i = 0; i < 7; ++i)
                if (v == kLayoutNames[i]) r.options.layout = Layout(i), found = true;
            if (!found) {
                if (why) *why = "unknown layout " + v;
                return false;
            }
        } else if (k == "style") {  // sets the terrain and resource sliders; keys after it still apply
            const Options st = styleOptions(std::clamp(std::atoi(v.c_str()), 0, kStyleCount - 1));
            Options& o = r.options;
            o.rock = st.rock, o.cliffs = st.cliffs, o.dunes = st.dunes, o.rough = st.rough, o.featureSize = st.featureSize;
            o.spice = st.spice, o.thickSpice = st.thickSpice, o.spiceFields = st.spiceFields, o.homeSpice = st.homeSpice, o.blooms = st.blooms;
        } else if (k == "bases") {
            if (v == "none" || v == "mcv") r.options.baseKit = 0;
            else if (v == "outpost") r.options.baseKit = 1;
            else if (v == "base") r.options.baseKit = 2;
            else if (v == "full") r.options.baseKit = 3;
            else r.options.baseKit = std::uint8_t(std::clamp(std::atoi(v.c_str()), 0, 3));
        } else if (!setOptionValue(r, k, std::atoi(v.c_str()))) {
            if (why) *why = "unknown key " + k;
            return false;
        }
    }
    out = r;
    return true;
}

std::string describeRecipe(const Recipe& r) {
    std::string s = "size=" + std::to_string(r.width) + "x" + std::to_string(r.height) + ",tileset=" + tilesetFile(r.tileset) +
                    ",seed=" + std::to_string(r.seed) + ",layout=" + kLayoutNames[std::size_t(r.options.layout) % 7];
    for (const OptionRow& row : kRows) {
        const std::string_view id = row.id;
        if (id == "size" || id == "tileset" || id == "seed" || id == "layout") continue;
        s += "," + std::string(id) + "=" + std::to_string(optionValue(r, id));
    }
    return s;
}

Limits limitsFor(int w, int h, int deviceCap) {
    Limits l;
    const int side = std::max(w, h);
    l.deviceCap = deviceCap;
    l.maxSide = std::min(1024, deviceCap);
    l.originalRules = side <= 128;
    l.byteRules = side <= 255;
    l.experimental = side > 255;
    l.bloomLimit = side <= 255 ? 28 : 0;
    l.canBeOriginal = side <= 128;
    // about 1000 cells per player (2 players from about 45 x 45)
    l.maxPlayers = int(std::clamp<std::int64_t>(std::int64_t(w) * h / 1000, 0, 8));
    return l;
}

Recipe nearestValid(const Recipe& in, const Limits& l, std::vector<std::string>* changed) {
    Recipe r = in;
    auto note = [&](const std::string& s) {
        if (changed) changed->push_back(s);
    };
    r.version = kGeneratorVersion;
    const int lo = 32, hi = l.maxSide;
    const int w = std::clamp<int>(r.width, lo, hi), h = std::clamp<int>(r.height, lo, hi);
    if (w != r.width || h != r.height) note("size " + std::to_string(r.width) + "x" + std::to_string(r.height) + " -> " + std::to_string(w) + "x" + std::to_string(h));
    r.width = std::uint16_t(w);
    r.height = std::uint16_t(h);
    if (std::size_t(r.tileset) >= std::size_t(Tileset::kCount)) r.tileset = Tileset::Bgbs;
    if (std::size_t(r.options.layout) >= std::size_t(Layout::kCount)) r.options.layout = Layout::Free;
    Options& o = r.options;
    for (std::uint8_t* v : {&o.rock, &o.cliffs, &o.dunes, &o.rough, &o.featureSize, &o.spice, &o.thickSpice, &o.spiceFields, &o.homeSpice,
                            &o.blooms, &o.worms, &o.startRoom, &o.startArea, &o.decorations, &o.props})
        *v = std::min<std::uint8_t>(*v, 100);
    if (o.baseKit > 3) o.baseKit = 3;
    if ((o.layout == Layout::QuarterTurn || o.layout == Layout::EightWay) && r.width != r.height) {
        note("quarter turn and eight-way need a square map: layout -> mirror both ways");
        o.layout = Layout::MirrorBoth;
    }
    const int maxP = std::max(0, limitsFor(r.width, r.height, l.deviceCap).maxPlayers);
    if (o.players == 1) o.players = 2;
    if (o.players > 8) o.players = 8;
    if (o.players > maxP) {
        note("players " + std::to_string(o.players) + " -> " + std::to_string(maxP < 2 ? 0 : maxP) + " (about 1000 cells per player)");
        o.players = std::uint8_t(maxP < 2 ? 0 : maxP);
    }
    // a symmetric layout needs a multiple of its order
    int order = 1;
    switch (o.layout) {
        case Layout::MirrorLeftRight:
        case Layout::MirrorTopBottom:
        case Layout::HalfTurn: order = 2; break;
        case Layout::MirrorBoth:
        case Layout::QuarterTurn: order = 4; break;
        case Layout::EightWay: order = 8; break;
        default: break;
    }
    if (o.players && o.players % order) {
        int p = o.players / order * order;
        if (p < 2) p = std::min(maxP, order);
        if (p < order) {
            note("layout needs " + std::to_string(order) + " players: layout -> free");
            o.layout = Layout::Free;
        } else {
            note("players " + std::to_string(o.players) + " -> " + std::to_string(p) + " (the layout needs a multiple of " + std::to_string(order) + ")");
            o.players = std::uint8_t(p);
        }
    }
    if (o.originalGame) {
        if (std::max(r.width, r.height) > 128) {
            note("works in the original game: only up to 128 -> off");
            o.originalGame = false;
        } else {
            if (r.tileset != Tileset::Bgbs) note("works in the original game: tileset -> BLOXBGBS"), r.tileset = Tileset::Bgbs;
            if (o.baseKit) note("works in the original game: no ready bases"), o.baseKit = 0;
        }
    }
    return r;
}

Options styleOptions(int style) {
    Options o;
    switch (style) {
        case 1:  // Open desert
            o.rock = 30, o.cliffs = 30, o.dunes = 75, o.rough = 30, o.featureSize = 40, o.spice = 60;
            break;
        case 2:  // Broken land
            o.rock = 50, o.cliffs = 80, o.dunes = 30, o.rough = 80, o.featureSize = 25;
            break;
        case 3:  // Highlands
            o.rock = 85, o.cliffs = 65, o.dunes = 20, o.rough = 55, o.featureSize = 80;
            break;
        case 4:  // Spice rich
            o.spice = 90, o.thickSpice = 70, o.homeSpice = 80, o.blooms = 80, o.spiceFields = 70;
            break;
        default: break;
    }
    return o;
}

std::string sidecarIni(const GeneratedMap& g) {
    std::string s = "[OpenD2K]\n";
    s += "Generator=" + mapCode(g.recipe) + "\n";
    s += "GeneratorRecipe=" + describeRecipe(g.recipe) + "\n";
    s += "Players=" + std::to_string(g.players) + "\n";
    s += "Tileset=" + std::string(tilesetFile(g.recipe.tileset)) + "\n";
    s += "TileAttributes=" + std::string(tilesetAttributes(g.recipe.tileset)) + "\n";
    if (g.recipe.options.baseKit) s += "ReadyBases=" + std::to_string(g.recipe.options.baseKit) + "\n";
    s += "WorksInOriginal=" + std::string(g.report.worksInOriginal ? "1" : "0") + "\n";
    return s;
}

}  // namespace d2k::mapgen
