// The map generator pipeline (docs/map-generator.md; spec 2026-12-18-map-generator-design.md section 6):
// recipe -> plan (sites, lanes, landforms) -> landforms (outline, cliffs, masks, tiles) -> spice, blooms, worm spots,
// decorations -> starts -> checks and repairs -> the classic grid. Integers only; every choice is a hash (hash.hpp).

#include "mapgen/cliffs.hpp"
#include "mapgen/compose.hpp"
#include "mapgen/description.hpp"
#include "mapgen/hash.hpp"
#include "mapgen/mapgen.hpp"
#include "render/decor_props.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>

namespace d2k::mapgen {

namespace {

using namespace detail;

struct StageClock {  // D2K_MAPGEN_DEBUG: time per stage on stderr (never part of the output)
    bool on = std::getenv("D2K_MAPGEN_DEBUG") != nullptr;
    std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now();
    void lap(const char* what) {
        if (!on) return;
        const auto n = std::chrono::steady_clock::now();
        std::fprintf(stderr, "stage %-12s %8.1f ms\n", what, std::chrono::duration<double, std::milli>(n - t).count());
        t = n;
    }
};

constexpr std::uint16_t kSpThin = 1, kSpThick = 2, kSpWorm = 20, kSpStart = 23, kSpBloom = 45;
constexpr std::uint32_t kDrive = 0x2000, kBuild = 0x8000;

int lerp3(int v, int a, int b, int c) {  // v 0..100 -> a at 0, b at 50, c at 100
    v = std::clamp(v, 0, 100);
    return v <= 50 ? a + (b - a) * v / 50 : b + (c - b) * (v - 50) / 50;
}

// ---- symmetry (6.8): the dihedral ops on the map rectangle, coordinates in 1/256 cell

struct Op {
    bool swap = false, fx = false, fy = false;
};

struct Frame {
    std::int64_t W = 0, H = 0;  // 1/256 cell
    std::vector<Op> ops;        // ops[0] = identity
    P256 apply(const Op& o, P256 p) const {
        std::int64_t x = p.x, y = p.y;
        if (o.swap) std::swap(x, y);
        if (o.fx) x = W - x;
        if (o.fy) y = H - y;
        return {std::int32_t(x), std::int32_t(y)};
    }
    P256 inverse(const Op& o, P256 p) const {
        std::int64_t x = p.x, y = p.y;
        if (o.fx) x = W - x;
        if (o.fy) y = H - y;
        if (o.swap) std::swap(x, y);
        return {std::int32_t(x), std::int32_t(y)};
    }
};

std::vector<Op> opsOf(Layout l) {
    switch (l) {
        case Layout::MirrorLeftRight: return {{}, {false, true, false}};
        case Layout::MirrorTopBottom: return {{}, {false, false, true}};
        case Layout::HalfTurn: return {{}, {false, true, true}};
        case Layout::MirrorBoth: return {{}, {false, true, false}, {false, false, true}, {false, true, true}};
        case Layout::QuarterTurn: return {{}, {true, true, false}, {false, true, true}, {true, false, true}};
        case Layout::EightWay:
            return {{}, {false, true, false}, {false, false, true}, {false, true, true}, {true, false, false}, {true, true, false},
                    {true, false, true}, {true, true, true}};
        default: return {{}};
    }
}

std::int64_t dist256(P256 a, P256 b) {
    const std::int64_t dx = a.x - b.x, dy = a.y - b.y;
    return isqrt64(dx * dx + dy * dy);
}

std::int64_t segDist256(P256 p, P256 a, P256 b) {
    const std::int64_t vx = b.x - a.x, vy = b.y - a.y, wx = p.x - a.x, wy = p.y - a.y;
    const std::int64_t len2 = vx * vx + vy * vy;
    std::int64_t t = len2 ? ((wx * vx + wy * vy) << 10) / len2 : 0;
    t = std::clamp<std::int64_t>(t, 0, 1024);
    const std::int64_t px = a.x + (vx * t >> 10), py = a.y + (vy * t >> 10);
    return dist256(p, {std::int32_t(px), std::int32_t(py)});
}

// cos / sin of 16 directions, 256 = 1
constexpr int kCos16[16] = {256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237};
int cos16(int a) { return kCos16[a & 15]; }
int sin16(int a) { return kCos16[(a + 12) & 15]; }

// ---- the plan

enum LKind : std::uint8_t { kHome, kPlateau, kMesa, kRidgeLine, kOutcrops, kDuneField };

struct Lobe {
    std::int32_t ox, oy, rx, ry;  // 1/256 cell, in the landform's own frame
    int rot;                      // 0..15
};

struct Landform {
    LKind kind = kPlateau;
    int base = 0;       // index of the generated (base) landform this is an image of
    int op = 0;         // symmetry op
    int site = -1;
    P256 c;             // centre, base frame (map coordinates of the base copy)
    int r = 8;          // cells
    std::uint64_t seed = 0;
    std::vector<Lobe> lobes;
    std::vector<std::array<int, 2>> cliffArcs;  // angle ranges in 1/4096 turn, base frame
    int lobeAmp = 0, fringe = 0, bays = 0;      // 1/256 cell
    bool noCliffs = false;
    std::vector<P256> ridge;                     // ridges: the line, base frame
    std::vector<std::int32_t> sdCache;           // shapeSd per cell of the box (filled by buildTerrain)
    int bx0 = 0, by0 = 0, bx1 = -1, by1 = -1;   // box on the map (cells)
};

struct Site {
    P256 c;
    int homeR = 10;
    int flags = 1;
    int op = 0, base = 0;
    std::vector<std::array<int, 2>> flagCells;
};

struct Field {  // a spice field
    std::vector<P256> line;
    int halfW = 512;      // 1/256 cell
    int coreFrom = 0, coreTo = 0;  // part of the line (per mille of its length) with a thick core
    int coreW = 0;        // 1/256 cell
    std::uint64_t seed = 0;
};

struct Plan {
    Recipe rc;
    int W = 0, H = 0;
    std::uint64_t seed = 0;
    Frame fr;
    std::vector<Site> sites;
    std::vector<std::array<P256, 2>> lanes;
    std::vector<Landform> lands;
    int groupSizes[8]{};
};

int plateauFill(int r) { return r * r * 201 / 64; }  // ~ pi r^2

struct Ctx {
    const TilesetDescription* d = nullptr;
    const formats::TileAtr* atr = nullptr;
    Plan plan;
    Grid g;
    Report rep;
    std::vector<std::uint8_t> sdMax;  // home plateau / plateau interior distance, cells clamped 0..255 (0 = outside)
    std::vector<std::uint8_t> owner;  // landform index + 1 (255 = more), for repairs
};

std::uint64_t layerSeed(const Recipe& r, Layer l) { return splitmix(std::uint64_t(r.seed) * 0x100000001B3ull + std::uint64_t(r.reroll[std::size_t(l)]) * 7919 + std::uint64_t(l)); }

void groupSizesFor(int players, bool classic, int* out) {
    for (int i = 0; i < 8; ++i) out[i] = 0;
    if (players <= 0) return;
    if (!classic) {
        for (int i = 0; i < players; ++i) out[i] = 1;
        return;
    }
    static const int table[9][8] = {{0}, {8}, {4, 4}, {3, 3, 2}, {2, 2, 2, 2}, {2, 2, 2, 1, 1}, {2, 2, 1, 1, 1, 1}, {2, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1, 1, 1, 1, 1}};
    for (int i = 0; i < 8; ++i) out[i] = table[std::clamp(players, 0, 8)][i];
}

// Sites: the first by hash, each next one from hashed candidates the one farthest from those chosen (with images).
void planSites(Plan& p) {
    const Options& o = p.rc.options;
    const int n = o.players;
    if (n <= 0) return;
    const int G = int(p.fr.ops.size());
    const int baseCount = std::max(1, n / G);
    const bool classic = std::max(p.W, p.H) <= 128;
    groupSizesFor(n, classic, p.groupSizes);
    auto homeR = [&](int flags) { return 10 + o.startRoom * 6 / 100 + 2 * (flags - 1); };
    const std::uint64_t sd = layerSeed(p.rc, Layer::Starts);
    std::vector<P256> chosen;  // all images
    std::vector<int> chosenFlags;
    // The start area (maps above 1024; spec 6.7): sites near the middle, neighbours about 220 cells apart.
    int ax0 = 0, ay0 = 0, ax1 = p.W, ay1 = p.H;
    if (std::max(p.W, p.H) > 1024 && o.startArea < 100) {
        const int span = 220 * (n <= 4 ? 2 : 3) + (std::max(p.W, p.H) - 660) * o.startArea / 100;
        ax0 = std::max(0, p.W / 2 - span / 2), ax1 = std::min(p.W, p.W / 2 + span / 2);
        ay0 = std::max(0, p.H / 2 - span / 2), ay1 = std::min(p.H, p.H / 2 + span / 2);
    }
    for (int s = 0; s < baseCount; ++s) {
        const int flags = p.groupSizes[std::size_t(s * G) < 8 ? std::size_t(s * G) : 0] > 0 ? p.groupSizes[std::size_t(s * G)] : 1;
        const int hr = homeR(flags);
        const int margin = std::max(6, hr * 6 / 10 + 2);
        P256 best{};
        std::int64_t bestScore = -1;
        for (int k = 0; k < 96; ++k) {
            const std::uint64_t h = mix(sd, sSites, s, k);
            const int cx = ax0 + margin + int(h % std::uint64_t(std::max(1, ax1 - ax0 - 2 * margin)));
            const int cy = ay0 + std::max(margin, 5) + int((h >> 24) % std::uint64_t(std::max(1, ay1 - ay0 - std::max(margin, 5) - margin)));
            const P256 c{cx * 256 + 128, cy * 256 + 128};
            // its own images must stand apart
            std::int64_t own = INT64_MAX;
            for (int oi = 1; oi < G; ++oi) own = std::min(own, dist256(c, p.fr.apply(p.fr.ops[std::size_t(oi)], c)));
            if (G > 1 && own < std::int64_t(2 * hr + 10) * 256) continue;
            std::int64_t near = INT64_MAX;
            for (const P256& q : chosen) near = std::min(near, dist256(c, q));
            const std::int64_t score = chosen.empty() ? std::int64_t(h >> 40) : std::min(near, G > 1 ? own : INT64_MAX);
            if (chosen.empty() && bestScore >= 0) continue;  // the first: the first valid candidate
            if (score > bestScore) {
                bestScore = score;
                best = c;
            }
        }
        if (bestScore < 0) break;
        for (int oi = 0; oi < G; ++oi) {
            Site st;
            st.c = p.fr.apply(p.fr.ops[std::size_t(oi)], best);
            st.op = oi;
            st.base = s;
            chosen.push_back(st.c);
            st.homeR = hr;
            st.flags = flags;
            p.sites.push_back(st);
        }
    }
    // Flags per site in site order (groups of the classic layout follow the list order).
    for (std::size_t i = 0; i < p.sites.size(); ++i) {
        p.sites[i].flags = i < 8 && p.groupSizes[i] > 0 ? p.groupSizes[i] : 1;
        p.sites[i].homeR = homeR(p.sites[i].flags);
    }
    // Lanes: each site to its two nearest neighbours.
    for (std::size_t i = 0; i < p.sites.size(); ++i) {
        std::vector<std::pair<std::int64_t, std::size_t>> by;
        for (std::size_t j = 0; j < p.sites.size(); ++j)
            if (j != i) by.push_back({dist256(p.sites[i].c, p.sites[j].c), j});
        std::sort(by.begin(), by.end());
        for (std::size_t k = 0; k < by.size() && k < 2; ++k)
            if (by[k].second > i || k >= 1) p.lanes.push_back({p.sites[i].c, p.sites[by[k].second].c});
    }
}

void makeShape(Landform& L, int featureSize) {
    Rng rng(L.seed);
    const int r = L.r * 256;
    L.lobes.clear();
    // A massif is a chain of lobes along a bent spine (whole masses, necks, bays), not an oval.
    const bool home = L.kind == kHome, small = L.kind == kOutcrops || L.kind == kMesa;
    const int nLobes = home ? 2 + rng.below(2) : small ? 1 + rng.below(2) : 2 + rng.below(3);
    const int rot = rng.below(16);
    const int elong = home ? rng.between(75, 95) : rng.between(45, 90);
    const int main = home ? r : r * rng.between(60, 80) / 100;
    L.lobes.push_back({0, 0, main, main * elong / 100, rot});
    int dir = rng.below(16);
    std::int32_t ox = 0, oy = 0;
    for (int i = 1; i < nLobes; ++i) {
        const bool other = (i & 1) == 0;  // the spine grows from both ends
        const int a = (other ? dir + 8 : dir) + rng.below(5) - 2;
        const int dd = r * (home ? rng.between(25, 45) : rng.between(55, 95)) / 100;
        const int lr = r * (home ? rng.between(55, 80) : rng.between(40, 70)) / 100;
        const std::int32_t bx = other ? 0 : ox, by = other ? 0 : oy;
        const std::int32_t nx = bx + dd * cos16(a) / 256, ny = by + dd * sin16(a) / 256;
        if (!other) ox = nx, oy = ny;
        L.lobes.push_back({nx, ny, lr, lr * rng.between(55, 100) / 100, rng.below(16)});
        dir += rng.below(5) - 2;
    }
    L.lobeAmp = r * (18 + featureSize / 10) / 100;
    L.fringe = 256 + rng.below(160);
    L.bays = L.kind == kHome ? 0 : rng.between(200, 700);
}

// Signed distance of the base-frame point q to the landform outline, 1/256 cell (> 0 inside).
int shapeSd(const Landform& L, std::int64_t qx, std::int64_t qy) {
    const Noise big(L.seed, sShape, std::max(6, L.r)), mid(L.seed ^ 1, sShape, std::max(3, L.r / 2));
    const Noise fine(L.seed ^ 2, sShape, 2), fine2(L.seed ^ 3, sShape, 4), ragged(L.seed ^ 4, sShape, 8), bay(L.seed ^ 5, sShape, 6);
    // warp (lobes: whole stretches of the outline move)
    const std::int64_t wx = qx + (std::int64_t(L.lobeAmp) * big.at(qx, qy) >> 8) + (std::int64_t(L.lobeAmp) * 2 / 5 * mid.at(qx, qy) >> 8);
    const std::int64_t wy = qy + (std::int64_t(L.lobeAmp) * big.at(qx + 77777, qy) >> 8) + (std::int64_t(L.lobeAmp) * 2 / 5 * mid.at(qx + 77777, qy) >> 8);
    std::int64_t v = INT64_MIN;
    for (const Lobe& lb : L.lobes) {
        const std::int64_t dx0 = wx - L.c.x - lb.ox, dy0 = wy - L.c.y - lb.oy;
        const std::int64_t dx = (dx0 * cos16(lb.rot) + dy0 * sin16(lb.rot)) / 256, dy = (-dx0 * sin16(lb.rot) + dy0 * cos16(lb.rot)) / 256;
        const std::int64_t a = dx * 256 / std::max(1, lb.rx), b = dy * 256 / std::max(1, lb.ry);
        const std::int64_t q = isqrt64(a * a + b * b);  // 256 = on the ellipse
        const std::int64_t s = (256 - q) * std::min(lb.rx, lb.ry) / 256;
        v = std::max(v, s);
    }
    if (v < -7 * 256) return int(std::max<std::int64_t>(v, -100000));
    // calm along the planned cliffs (a cliff line follows a smooth outline)
    int calm = 256;
    if (!L.cliffArcs.empty()) {
        const int ang = iatan2(qy - L.c.y, qx - L.c.x);
        for (const auto& arc : L.cliffArcs) {
            const int rel = (ang - arc[0]) & 4095, len = (arc[1] - arc[0]) & 4095;
            if (rel <= len) calm = 70;
        }
    }
    const int rag = L.fringe * (77 + std::max(0, 141 + ragged.at(qx, qy)) * 358 / 256) / 256;
    v += std::int64_t(calm) * rag / 256 * (192 * fine.at(qx, qy) / 256 + 115 * fine2.at(qx, qy) / 256) / 256;
    const int b = bay.at(qx, qy);
    if (b > 115 && v < 666) v -= std::int64_t(calm) * L.bays / 256 * (b - 115) * 9 / 256;
    return int(std::clamp<std::int64_t>(v, -100000, 100000));
}

// Map cell -> signed distance through the landform's symmetry op.
int cellSd(const Plan& p, const Landform& L, int x, int y) {
    const P256 q = p.fr.inverse(p.fr.ops[std::size_t(L.op)], {x * 256 + 128, y * 256 + 128});
    return shapeSd(L, q.x, q.y);
}

void planLandforms(Plan& p) {
    const Options& o = p.rc.options;
    const std::uint64_t sd = layerSeed(p.rc, Layer::Terrain);
    const int G = int(p.fr.ops.size());
    const std::int64_t area = std::int64_t(p.W) * p.H;
    const bool large = std::max(p.W, p.H) > 255;
    // budgets (cells or counts)
    std::int64_t rockBudget = area * lerp3(o.rock, 90, 300, 520) / 1000;
    std::int64_t duneBudget = area * lerp3(o.dunes, 0, 35, 160) / 1000;
    int ridgeBudget = int(area * lerp3(o.cliffs, 0, 30, 60) / 100000);
    int outcropBudget = int(area * lerp3(o.rough, 0, 24, 55) / 100000);
    const int mesaShare = lerp3(o.rough, 0, 45, 70);  // percent of plateaus that are mesas
    const int cliffPct = lerp3(o.cliffs, 0, 82, 96);
    const int fs = o.featureSize;
    const int rMin = (large ? 9 : 6) + fs * 6 / 100, rMax = (large ? 18 : 10) + fs * (large ? 32 : 16) / 100;
    // home plateaus first
    for (std::size_t i = 0; i < p.sites.size(); ++i) {
        const Site& s = p.sites[i];
        Landform L;
        L.kind = kHome;
        L.site = int(i);
        L.op = s.op;
        L.base = int(p.lands.size());
        L.c = p.fr.inverse(p.fr.ops[std::size_t(s.op)], s.c);
        L.r = s.homeR;
        L.seed = mix(sd, sLandform, std::int64_t(s.base), 999);
        if (s.op != 0) {  // an image: same shape as its base
            for (const Landform& b : p.lands)
                if (b.kind == kHome && p.sites[std::size_t(b.site)].base == s.base && b.op == 0) L.seed = b.seed, L.base = b.base;
        }
        rockBudget -= plateauFill(L.r) * 3 / 4;
        p.lands.push_back(L);
    }
    // candidates: two per plan cell
    const int P = std::max(p.W, p.H) <= 128 ? 16 : std::max(p.W, p.H) <= 256 ? 24 : 32;
    struct Cand {
        std::uint64_t prio;
        LKind kind;
        P256 c;
        int r;
        std::uint64_t seed;
    };
    std::vector<Cand> cands;
    for (int py = 0; py * P < p.H + P; ++py)
        for (int px = 0; px * P < p.W + P; ++px)
            for (int k = 0; k < 6; ++k) {
                const std::uint64_t h = mix(sd, sPlan, px, py, k);
                Rng rng(h);
                const int cx = px * P + rng.below(P) - P / 2, cy = py * P + rng.below(P) - P / 2;
                // kind by budgets: weights
                const int wPlateau = rockBudget > 0 ? 6 : 0, wRidge = ridgeBudget > 0 ? 2 : 0, wOut = outcropBudget > 0 ? 2 : 0,
                          wDune = duneBudget > 0 ? 2 : 0;
                const int tot = wPlateau + wRidge + wOut + wDune;
                if (!tot) continue;
                int roll = rng.below(tot);
                LKind kind = kPlateau;
                if ((roll -= wPlateau) < 0) kind = rng.below(100) < mesaShare ? kMesa : kPlateau;
                else if ((roll -= wRidge) < 0) kind = kRidgeLine;
                else if ((roll -= wOut) < 0) kind = kOutcrops;
                else kind = kDuneField;
                int r = rng.between(rMin, rMax);
                if (kind == kOutcrops) r = std::max(3, r / 3);
                if (kind == kMesa) r = std::max(5, r * 3 / 4);
                if (kind == kDuneField) r = std::max(5, r * 4 / 5);
                if (kind == kRidgeLine) r = std::clamp(r * 2 / 3, 6, large ? 24 : 14);
                cands.push_back({rng.next() | (std::uint64_t(rng.next()) << 32), kind, {cx * 256 + 128, cy * 256 + 128}, r, rng.next() * 0x9E3779B97F4A7C15ull + h});
            }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        // rock and ridges compete by priority (each keeps its clearance from the other); dunes and outcrops fill between
        auto rank = [](LKind k) { return k == kRidgeLine || k == kPlateau || k == kMesa ? 0 : 1; };
        if (rank(a.kind) != rank(b.kind)) return rank(a.kind) < rank(b.kind);  // rock claims its room first; dunes, ridges and outcrops fill between
        if (a.prio != b.prio) return a.prio < b.prio;
        if (a.c.y != b.c.y) return a.c.y < b.c.y;
        return a.c.x < b.c.x;
    });
    const int maxR = std::min(p.W, p.H) / 2;
    // two passes: the candidates as drawn, then smaller plateaus in the gaps while rock budget is left
    std::vector<Cand> second;
    for (const Cand& c : cands)
        if (c.kind == kPlateau || c.kind == kMesa) {
            Cand s2 = c;
            s2.kind = kPlateau;
            s2.r = std::max(5, c.r * 3 / 5);
            s2.seed ^= 0x5bd1e995ull;
            second.push_back(s2);
        }
    cands.insert(cands.end(), second.begin(), second.end());
    for (const Cand& cd : cands) {
        if (cd.r > maxR) continue;
        std::int64_t* budget = nullptr;
        std::int64_t cost = 0;
        std::int64_t ridgeB = ridgeBudget, outB = outcropBudget;
        switch (cd.kind) {
            case kPlateau:
            case kMesa: budget = &rockBudget, cost = std::int64_t(cd.r) * cd.r * 3 / 2; break;
            case kDuneField: budget = &duneBudget, cost = plateauFill(cd.r) * 2 / 5; break;
            case kRidgeLine: budget = &ridgeB, cost = 1; break;
            case kOutcrops: budget = &outB, cost = 1; break;
            default: break;
        }
        if (!budget || *budget <= 0) continue;
        // the candidate and its images
        bool ok = true;
        std::vector<P256> imgs;
        for (int oi = 0; oi < G; ++oi) imgs.push_back(p.fr.apply(p.fr.ops[std::size_t(oi)], cd.c));
        auto reachOf = [](LKind k, int r) { return k == kRidgeLine ? r : k == kDuneField ? r * 3 / 4 : k == kOutcrops ? r : r; };
        const int reach = reachOf(cd.kind, cd.r);
        for (int a = 0; a < G && ok; ++a)
            for (int b = a + 1; b < G && ok; ++b)
                if (dist256(imgs[std::size_t(a)], imgs[std::size_t(b)]) < std::int64_t(2 * reach + 4) * 256) ok = false;
        // centre may lie a little outside the map: rock comes in over the edge
        if (cd.c.x < -cd.r * 128 || cd.c.y < -cd.r * 128 || cd.c.x > p.W * 256 + cd.r * 128 || cd.c.y > p.H * 256 + cd.r * 128) ok = false;
        if (cd.kind == kRidgeLine || cd.kind == kOutcrops || cd.kind == kDuneField)
            if (cd.c.x < reach * 256 || cd.c.y < reach * 256 || cd.c.x > (p.W - reach) * 256 || cd.c.y > (p.H - reach) * 256) ok = false;
        for (std::size_t li = 0; li < p.lands.size() && ok; ++li) {
            const Landform& L = p.lands[li];
            const P256 lc = p.fr.apply(p.fr.ops[std::size_t(L.op)], L.c);
            // a plateau's lobes reach about 1.6 r: what must stay clear of it (ridges, dunes, outcrops) keeps that distance
            const bool rockL = L.kind == kPlateau || L.kind == kMesa || L.kind == kHome;
            const int lreach = rockL && cd.kind == kRidgeLine ? L.r * 16 / 10 : rockL && (cd.kind == kDuneField || cd.kind == kOutcrops) ? L.r * 13 / 10 : reachOf(L.kind, L.r);
            const bool rockCd = cd.kind == kPlateau || cd.kind == kMesa;
            const int reachHere = rockCd && L.kind == kRidgeLine ? cd.r * 16 / 10 : reach;
            const int gap = (cd.kind == kDuneField) != (L.kind == kDuneField) ? 3 : 4;
            // plateaus may run into each other and into home plateaus: whole rock masses with necks and bays, as in the
            // originals (their cliffs are laid only on the outer outline of the united mass)
            const bool merge = cd.kind == kPlateau && (L.kind == kPlateau || L.kind == kHome);
            const std::int64_t need = merge ? std::int64_t(reach + lreach) * 256 * 55 / 100 : std::int64_t(reachHere + lreach + gap) * 256;
            for (const P256& im : imgs)
                if (dist256(im, lc) < need) ok = false;
        }
        for (const Site& s : p.sites)
            for (const P256& im : imgs)
                if (ok && dist256(im, s.c) < (cd.kind == kPlateau ? std::int64_t(s.homeR * 9 / 10 + reach * 6 / 10 + 2) * 256
                                                                 : std::int64_t(reach + s.homeR * 11 / 10 + (cd.kind == kDuneField ? 4 : 6)) * 256))
                    ok = false;
        if (ok && (cd.kind == kMesa || cd.kind == kRidgeLine || cd.kind == kOutcrops))
            for (const auto& ln : p.lanes)
                for (const P256& im : imgs)
                    if (segDist256(im, ln[0], ln[1]) < std::int64_t(reach + 4) * 256) ok = false;
        if (!ok) continue;
        *budget -= cost * G;
        if (cd.kind == kRidgeLine) ridgeBudget = int(ridgeB);
        if (cd.kind == kOutcrops) outcropBudget = int(outB);
        const int base = int(p.lands.size());
        for (int oi = 0; oi < G; ++oi) {
            Landform L;
            L.kind = cd.kind;
            L.op = oi;
            L.base = base;
            L.c = cd.c;
            L.r = cd.r;
            L.seed = cd.seed;
            p.lands.push_back(L);
        }
    }
    if (std::getenv("D2K_MAPGEN_DEBUG")) std::fprintf(stderr, "budget left: rock %lld dunes %lld ridges %d outcrops %d\n", (long long)rockBudget, (long long)duneBudget, ridgeBudget, outcropBudget);
    // shapes, cliff arcs, ridges
    for (Landform& L : p.lands) {
        Rng rng(mix(L.seed, sCliff, 1));
        makeShape(L, fs);
        L.cliffArcs.clear();
        if (L.kind == kHome || L.kind == kPlateau) {
            // cliff stretches by the slider; home plateaus keep at least half of their outline open (two ways out)
            const int pct = L.kind == kHome ? std::min(cliffPct, 58) : cliffPct;
            const int arcs = L.kind == kHome ? 1 + rng.below(2) : 1;
            int start = rng.below(4096);
            for (int a = 0; a < arcs; ++a) {
                const int len = 4096 * pct / 100 / arcs;
                if (len > 200) L.cliffArcs.push_back({start & 4095, (start + len) & 4095});
                start += 4096 / arcs;
            }
        } else if (L.kind == kMesa) {
            // ringed by cliff with two ramps
            const int ramp0 = rng.below(4096), ramp1 = ramp0 + 1600 + rng.below(900);
            const int gap = 260;
            L.cliffArcs.push_back({(ramp0 + gap) & 4095, (ramp1 - gap) & 4095});
            L.cliffArcs.push_back({(ramp1 + gap) & 4095, (ramp0 + 4096 - gap) & 4095});
        } else if (L.kind == kRidgeLine) {
            const int a = rng.below(16);
            const int len = L.r * 256;
            P256 a0{L.c.x - len * cos16(a) / 256, L.c.y - len * sin16(a) / 256};
            P256 a1{L.c.x + len * cos16(a) / 256, L.c.y + len * sin16(a) / 256};
            L.ridge.clear();
            const int segs = 4;
            for (int k = 0; k <= segs; ++k) {
                P256 q{a0.x + (a1.x - a0.x) * k / segs, a0.y + (a1.y - a0.y) * k / segs};
                if (k > 0 && k < segs) {
                    const int off = (rng.below(5) - 2) * 256 * L.r / 8;
                    q.x += -sin16(a) * off / 256;
                    q.y += cos16(a) * off / 256;
                }
                L.ridge.push_back(q);
            }
        }
        // the map box this copy covers
        const P256 mc = p.fr.apply(p.fr.ops[std::size_t(L.op)], L.c);
        const int ext = L.kind == kRidgeLine ? L.r + 6 : L.r * 17 / 10 + 6;
        L.bx0 = std::max(0, (mc.x >> 8) - ext);
        L.by0 = std::max(0, (mc.y >> 8) - ext);
        L.bx1 = std::min(p.W - 1, (mc.x >> 8) + ext);
        L.by1 = std::min(p.H - 1, (mc.y >> 8) + ext);
    }
}

// ---- terrain

// Trace the outer outline of the landform's own rock cells (Moore neighbourhood), cell centres in map coordinates.
std::vector<std::array<int, 2>> traceOutline(const std::vector<std::uint8_t>& m, int bw, int bh) {
    std::vector<std::array<int, 2>> out;
    int sx = -1, sy = -1;
    for (int y = 0; y < bh && sx < 0; ++y)
        for (int x = 0; x < bw; ++x)
            if (m[std::size_t(y) * bw + x]) {
                sx = x, sy = y;
                break;
            }
    if (sx < 0) return out;
    auto at = [&](int x, int y) { return x >= 0 && y >= 0 && x < bw && y < bh && m[std::size_t(y) * bw + x]; };
    static constexpr int dx8[8] = {1, 1, 0, -1, -1, -1, 0, 1}, dy8[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    int cx = sx, cy = sy, dir = 6;  // came from above
    const int limit = 8 * bw * bh + 16;
    for (int step = 0; step < limit; ++step) {
        out.push_back({cx, cy});
        int k = (dir + 6) & 7, found = -1;
        for (int t = 0; t < 8; ++t, k = (k + 1) & 7)
            if (at(cx + dx8[k], cy + dy8[k])) {
                found = k;
                break;
            }
        if (found < 0) break;
        cx += dx8[found], cy += dy8[found];
        dir = found;
        if (cx == sx && cy == sy && out.size() > 2) break;
    }
    return out;
}

struct Run {
    std::vector<P256> pts;
    bool openStart = false, openEnd = false;
};

// Cliff runs of a plateau: outline stretches inside the cliff arcs, cut at ramps (lanes), the map edge and every 48
// cells.
std::vector<Run> cliffRuns(const Ctx& cx, const Landform& L, const std::vector<std::array<int, 2>>& outline) {
    const Plan& p = cx.plan;
    std::vector<Run> runs;
    const int n = int(outline.size());
    if (n < 12 || L.cliffArcs.empty() || L.noCliffs) return runs;
    std::vector<int> mark(std::size_t(n), 0);  // 0 no cliff, 1 cliff, 2 off the map edge
    for (int i = 0; i < n; ++i) {
        const int x = outline[std::size_t(i)][0], y = outline[std::size_t(i)][1];
        if (x <= 1 || y <= 1 || x >= p.W - 2 || y >= p.H - 2) {
            mark[std::size_t(i)] = 2;
            continue;
        }
        const P256 q = p.fr.inverse(p.fr.ops[std::size_t(L.op)], {x * 256 + 128, y * 256 + 128});
        const int ang = iatan2(q.y - L.c.y, q.x - L.c.x);
        bool in = false;
        for (const auto& arc : L.cliffArcs) {
            const int rel = (ang - arc[0]) & 4095, len = (arc[1] - arc[0]) & 4095;
            if (rel <= len) in = true;
        }
        if (in)
            for (const auto& ln : p.lanes)
                if (segDist256({x * 256 + 128, y * 256 + 128}, ln[0], ln[1]) < 3 * 256) in = false;
        if (in) {  // on the outer outline of the united rock mass only (not where it runs into another plateau)
            bool open = false;
            for (int b = -2; b <= 2 && !open; ++b)
                for (int a = -2; a <= 2 && !open; ++a)
                    if (std::abs(a) + std::abs(b) <= 2 && cx.g.inside(x + a, y + b) && !cx.g.rock[cx.g.at(x + a, y + b)]) open = true;
            bool inner = false;
            for (int b = -1; b <= 1 && !inner; ++b)
                for (int a = -1; a <= 1 && !inner; ++a)
                    if (cx.g.inside(x + a, y + b) && cx.owner[cx.g.at(x + a, y + b)] == 255) inner = true;  // where two plateaus meet
            if (!open || inner) in = false;
        }
        mark[std::size_t(i)] = in ? 1 : 0;
    }
    // start at a non-cliff point so runs do not wrap
    int s0 = -1;
    for (int i = 0; i < n; ++i)
        if (mark[std::size_t(i)] != 1) {
            s0 = i;
            break;
        }
    if (s0 < 0) {  // the whole outline: leave a ramp at the start
        for (int i = 0; i < 6 && i < n; ++i) mark[std::size_t(i)] = 0;
        s0 = 0;
    }
    std::vector<std::array<int, 3>> seq;  // x, y, mark from s0 around
    for (int k = 0; k <= n; ++k) {
        const int i = (s0 + k) % n;
        seq.push_back({outline[std::size_t(i)][0], outline[std::size_t(i)][1], mark[std::size_t(i)]});
    }
    for (std::size_t i = 0; i < seq.size();) {
        if (seq[i][2] != 1) {
            ++i;
            continue;
        }
        std::size_t j = i;
        while (j < seq.size() && seq[j][2] == 1) ++j;
        const bool openS = i > 0 && seq[i - 1][2] == 2, openE = j < seq.size() && seq[j][2] == 2;
        // split long stretches (a ramp at least every 48 cells)
        const std::size_t len = j - i;
        const std::size_t pieces = (len + 47) / 48;
        for (std::size_t k = 0; k < pieces; ++k) {
            std::size_t a = i + len * k / pieces, b = i + len * (k + 1) / pieces;
            if (k > 0) a += 3;
            if (k + 1 < pieces) b -= 3;
            if (b <= a || b - a < 9) continue;
            Run r;
            r.openStart = k == 0 && openS;
            r.openEnd = k + 1 == pieces && openE;
            // smoothed points every 2 outline steps
            for (std::size_t t = a; t < b; t += 2) {
                std::int64_t sx = 0, sy = 0, cnt = 0;
                for (std::size_t u = (t >= a + 2 ? t - 2 : a); u <= std::min(b - 1, t + 2); ++u) {
                    sx += seq[u][0] * 256 + 128;
                    sy += seq[u][1] * 256 + 128;
                    ++cnt;
                }
                r.pts.push_back({std::int32_t(sx / cnt), std::int32_t(sy / cnt)});
            }
            // an open end runs off the map: carry the line onto the nearest edge
            auto toEdge = [&](P256 q) {
                const std::int32_t dl = q.x, dr = p.W * 256 - q.x, dt = q.y, db = p.H * 256 - q.y;
                const std::int32_t m = std::min(std::min(dl, dr), std::min(dt, db));
                if (m == dl) q.x = 0;
                else if (m == dr) q.x = p.W * 256;
                else if (m == dt) q.y = 0;
                else q.y = p.H * 256;
                return q;
            };
            if (r.openStart && !r.pts.empty()) r.pts.insert(r.pts.begin(), toEdge(r.pts.front()));
            if (r.openEnd && !r.pts.empty()) r.pts.push_back(toEdge(r.pts.back()));
            if (r.pts.size() >= 4) runs.push_back(std::move(r));
        }
        i = j;
    }
    return runs;
}

std::uint32_t flagsAt(const Ctx& cx, std::size_t i) { return cx.atr->flagsFor(cx.g.tile[i]); }

void buildTerrain(Ctx& cx) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const TilesetDescription& d = *cx.d;
    g.init(p.W, p.H);
    cx.sdMax.assign(g.tile.size(), 0);
    cx.owner.assign(g.tile.size(), 0);
    const std::uint64_t tseed = layerSeed(p.rc, Layer::Terrain);
    StageClock tc;
    // 1. rock and dune masks from the outlines
    std::vector<std::vector<std::uint8_t>> own(p.lands.size());
    for (std::size_t li = 0; li < p.lands.size(); ++li) {
        Landform& L = p.lands[li];
        if (L.kind == kRidgeLine) continue;
        const int bw = L.bx1 - L.bx0 + 1, bh = L.by1 - L.by0 + 1;
        if (bw <= 0 || bh <= 0) continue;
        own[li].assign(std::size_t(bw) * bh, 0);
        L.sdCache.assign(std::size_t(bw) * bh, -100000);
        for (int y = L.by0; y <= L.by1; ++y)
            for (int x = L.bx0; x <= L.bx1; ++x) {
                int v = cellSd(p, L, x, y);
                L.sdCache[std::size_t(y - L.by0) * bw + (x - L.bx0)] = v;
                if (L.kind == kOutcrops) v -= 128;
                if (v <= 0) continue;
                own[li][std::size_t(y - L.by0) * bw + (x - L.bx0)] = 1;
                const std::size_t i = g.at(x, y);
                if (L.kind == kDuneField) {
                    g.dune[i] = 1;
                } else {
                    g.rock[i] = 1;
                    cx.sdMax[i] = std::uint8_t(std::max<int>(cx.sdMax[i], std::min(255, v / 256 + 1)));
                }
                cx.owner[i] = cx.owner[i] ? 255 : std::uint8_t(std::min<std::size_t>(li + 1, 254));
            }
    }
    for (Landform& L : p.lands)
        if (L.kind != kRidgeLine && L.kind != kDuneField) dropSmall(g, false, 8, L.bx0, L.by0, L.bx1, L.by1);
    tc.lap(" raster");
    // 2. cliff lines along the plateau outlines, then ridges in the sand
    cx.rep.cliffRuns = cx.rep.cliffRunsDropped = cx.rep.ridges = 0;
    for (std::size_t li = 0; li < p.lands.size(); ++li) {
        Landform& L = p.lands[li];
        if (L.kind != kHome && L.kind != kPlateau && L.kind != kMesa) continue;
        const int bw = L.bx1 - L.bx0 + 1, bh = L.by1 - L.by0 + 1;
        if (bw <= 0 || bh <= 0) continue;
        std::vector<std::uint8_t> m(std::size_t(bw) * bh, 0);
        for (int y = L.by0; y <= L.by1; ++y)
            for (int x = L.bx0; x <= L.bx1; ++x)
                m[std::size_t(y - L.by0) * bw + (x - L.bx0)] = own[li][std::size_t(y - L.by0) * bw + (x - L.bx0)] && g.rock[g.at(x, y)];
        auto outline = traceOutline(m, bw, bh);
        for (auto& c : outline) c[0] += L.bx0, c[1] += L.by0;
        const Landform* Lp = &L;
        const Plan* pp = &p;
        const SdFn sdf = [Lp, pp](std::int32_t x, std::int32_t y) {
            const int cx2 = x >> 8, cy2 = y >> 8;  // always asked at cell centres
            if (cx2 >= Lp->bx0 && cx2 <= Lp->bx1 && cy2 >= Lp->by0 && cy2 <= Lp->by1)
                return int(Lp->sdCache[std::size_t(cy2 - Lp->by0) * std::size_t(Lp->bx1 - Lp->bx0 + 1) + std::size_t(cx2 - Lp->bx0)]);
            const P256 q = pp->fr.inverse(pp->fr.ops[std::size_t(Lp->op)], {x, y});
            return shapeSd(*Lp, q.x, q.y);
        };
        int k = 0;
        for (const Run& r : cliffRuns(cx, L, outline)) {
            auto chain = routeCliff(g, d, kRockCliff, r.pts, r.openStart, r.openEnd, sdf, mix(tseed, sCliff, std::int64_t(li), k++));
            if (std::getenv("D2K_MAPGEN_DEBUG"))
                std::fprintf(stderr, "run land %zu kind %d pts %zu open %d%d from %d,%d to %d,%d -> %zu pieces\n", li, int(L.kind), r.pts.size(),
                             r.openStart, r.openEnd, r.pts.front().x >> 8, r.pts.front().y >> 8, r.pts.back().x >> 8, r.pts.back().y >> 8, chain.size());
            if (chain.empty()) {
                ++cx.rep.cliffRunsDropped;
                continue;
            }
            stampChain(g, chain);
            ++cx.rep.cliffRuns;
        }
    }
    for (std::size_t li = 0; li < p.lands.size(); ++li) {
        Landform& L = p.lands[li];
        if (L.kind != kRidgeLine || L.noCliffs) continue;
        std::vector<P256> pts;
        for (const P256& q : L.ridge) pts.push_back(p.fr.apply(p.fr.ops[std::size_t(L.op)], q));
        // the ridge must lie on open sand, two cells from rock
        bool clear = true;
        for (const P256& q : pts) {
            const int x = q.x >> 8, y = q.y >> 8;
            for (int j = -2; j <= 2 && clear; ++j)
                for (int i = -2; i <= 2 && clear; ++i)
                    if (!g.inside(x + i, y + j) || g.rock[g.at(x + i, y + j)] || g.chain[g.at(x + i, y + j)]) clear = false;
        }
        if (!clear) {
            ++cx.rep.cliffRunsDropped;
            continue;
        }
        auto chain = routeCliff(g, d, kSandCliff, pts, false, false, nullptr, mix(tseed, sRidge, std::int64_t(li)));
        if (chain.empty()) {
            ++cx.rep.cliffRunsDropped;
            continue;
        }
        stampChain(g, chain);
        ++cx.rep.ridges;
    }
    tc.lap(" cliffs");
    // 3. plateaus meet their cliffs: the halo forces sand / rock; clear rock left outside a cliff line
    for (std::size_t i = 0; i < g.tile.size(); ++i) {
        if (g.chain[i]) g.rock[i] = g.dune[i] = 0;
        if (g.halo[i] == 'R') g.rock[i] = 1, g.lockIn[i] = 1;
        if (g.halo[i] == 'S') g.rock[i] = 0, g.lockOut[i] = 1;
    }
    {
        std::deque<std::pair<std::size_t, int>> q;
        for (std::size_t i = 0; i < g.tile.size(); ++i)
            if (g.halo[i] == 'S') q.push_back({i, 0});
        std::vector<std::uint8_t> seen(g.tile.size(), 0);
        for (auto& e : q) seen[e.first] = 1;
        while (!q.empty()) {
            const auto [i, dd] = q.front();
            q.pop_front();
            g.rock[i] = 0;
            if (dd >= 3) continue;
            const int x = int(i % std::size_t(g.w)), y = int(i / std::size_t(g.w));
            static constexpr int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto& dv : d4) {
                const int nx = x + dv[0], ny = y + dv[1];
                if (!g.inside(nx, ny)) continue;
                const std::size_t ni = g.at(nx, ny);
                if (seen[ni] || g.chain[ni] || g.halo[ni] == 'R' || !g.rock[ni]) continue;
                bool nearChain = false;
                for (int b = -2; b <= 2 && !nearChain; ++b)
                    for (int a = -2; a <= 2 && !nearChain; ++a)
                        if (g.inside(nx + a, ny + b) && g.chain[g.at(nx + a, ny + b)]) nearChain = true;
                if (nearChain && cx.sdMax[ni] <= 2) {
                    seen[ni] = 1;
                    q.push_back({ni, dd + 1});
                }
            }
        }
    }
    // 4. regular masks per landform box (landforms keep sand between them, so the boxes are independent)
    for (const Landform& L : p.lands) {
        if (L.kind == kRidgeLine || L.kind == kDuneField) continue;
        dropSmall(g, false, 8, L.bx0, L.by0, L.bx1, L.by1);
        regularize(g, false, L.bx0, L.by0, L.bx1, L.by1);
    }
    // dunes: only on open sand, two cells from everything else
    for (const Landform& L : p.lands) {
        if (L.kind != kDuneField) continue;
        for (int y = L.by0; y <= L.by1; ++y)
            for (int x = L.bx0; x <= L.bx1; ++x) {
                const std::size_t i = g.at(x, y);
                if (!g.dune[i]) continue;
                bool ok = x > 0 && y > 0 && x < g.w - 1 && y < g.h - 1;
                for (int b = -2; b <= 2 && ok; ++b)
                    for (int a = -2; a <= 2 && ok; ++a)
                        if (rockLike(g, x + a, y + b) || (g.inside(x + a, y + b) && g.chain[g.at(x + a, y + b)])) ok = false;
                if (!ok) g.dune[i] = 0;
            }
        dropSmall(g, true, 9, L.bx0, L.by0, L.bx1, L.by1);
        regularize(g, true, L.bx0, L.by0, L.bx1, L.by1);
    }
    tc.lap(" masks");
    // 5. tiles
    assignTiles(g, d, tseed, 0, 0, g.w - 1, g.h - 1);
    for (const Landform& L : p.lands) {
        if (L.kind == kRidgeLine) continue;
        diagonals(g, d, L.kind == kDuneField, tseed, L.bx0, L.by0, L.bx1, L.by1);
    }
    // repair only where something other than plain sand is (the background is always legal)
    for (const Landform& L : p.lands) repairJoins(g, d, tseed, L.bx0 - 1, L.by0 - 1, L.bx1 + 1, L.by1 + 1);
    tc.lap(" tiles");
}

// ---- decorations (6.9): whole pieces on plain ground with a ring of plain tiles

int placeDecorations(Ctx& cx, int ground, bool blocking, int want, int x0, int y0, int x1, int y1, std::uint64_t seed,
                     const std::vector<std::uint8_t>& avoid) {
    Grid& g = cx.g;
    const auto& decor = cx.d->decorations();
    std::vector<const Decoration*> list;
    unsigned total = 0;
    for (const Decoration& dc : decor) {
        if (dc.ground != ground) continue;
        bool blocks = false;
        for (int j = 0; j < dc.h; ++j)
            for (int i = 0; i < dc.w; ++i)
                if (!(cx.atr->flagsFor(dc.tile(i, j)) & kDrive)) blocks = true;
        if (blocks != blocking) continue;
        list.push_back(&dc);
        total += unsigned(std::max(1, dc.weight));
    }
    if (list.empty() || want <= 0) return 0;
    x0 = std::max(x0, 1), y0 = std::max(y0, 1), x1 = std::min(x1, g.w - 2), y1 = std::min(y1, g.h - 2);
    if (x1 <= x0 || y1 <= y0) return 0;
    const std::uint8_t plain = ground == 0 ? kSand : kRock;
    int placed = 0;
    for (int t = 0; t < want * 40 && placed < want; ++t) {
        const std::uint64_t h = mix(seed, sDecor, t, ground, blocking);
        unsigned r = unsigned(h % total);
        const Decoration* dc = list.back();
        for (const Decoration* c : list) {
            if (r < unsigned(std::max(1, c->weight))) {
                dc = c;
                break;
            }
            r -= unsigned(std::max(1, c->weight));
        }
        const int x = x0 + int((h >> 20) % std::uint64_t(x1 - x0 + 1)), y = y0 + int((h >> 40) % std::uint64_t(y1 - y0 + 1));
        bool ok = true;
        for (int j = -1; j <= dc->h && ok; ++j)
            for (int i = -1; i <= dc->w && ok; ++i) {
                const int cx2 = x + i, cy2 = y + j;
                if (!g.inside(cx2, cy2)) {
                    ok = false;
                    break;
                }
                const std::size_t ci = g.at(cx2, cy2);
                if (g.role[ci] != plain || g.special[ci] || avoid[ci]) ok = false;
                if (ground == 0 && !cx.d->isPlainSand(g.tile[ci])) ok = false;
                if (ground == 1 && !cx.d->isPlainRock(g.tile[ci])) ok = false;
            }
        if (!ok) continue;
        for (int j = 0; j < dc->h; ++j)
            for (int i = 0; i < dc->w; ++i) {
                const std::size_t ci = g.at(x + i, y + j);
                g.tile[ci] = dc->tile(i, j);
                g.role[ci] = kDecor;
            }
        ++placed;
    }
    return placed;
}

// ---- decoration props (docs/decoration-props.md): the original tile blocks of wrecks / bones / ruins
// (render/decor_props.hpp) that Enhanced / 3D draw as our props, on plain ground of their own class with a ring of
// plain tiles; written as the original tiles (they load in the original game, blocked as its TILEATR says).
int placeProps(Ctx& cx, const char* tileset, int want, std::uint64_t seed, const std::vector<std::uint8_t>& avoid) {
    namespace dc = render::decor;
    Grid& g = cx.g;
    std::vector<int> list;  // whole rectangular members on one ground class
    for (int mi : dc::membersOf(tileset)) {
        const dc::Member& m = dc::members()[std::size_t(mi)];
        bool whole = true, sand = true, rock = true;
        for (int k = 0; k < m.w * m.h; ++k) {
            whole = whole && m.tiles[k] >= 0;
            sand = sand && m.ground[k] == 's';
            rock = rock && m.ground[k] == 'r';
        }
        if (whole && (sand || rock)) list.push_back(mi);
    }
    if (list.empty() || want <= 0 || g.w < 4 || g.h < 4) return 0;
    int placed = 0;
    for (int t = 0; t < want * 40 && placed < want; ++t) {
        const std::uint64_t h = mix(seed, sProps, t);
        const dc::Member& m = dc::members()[std::size_t(list[std::size_t(h % list.size())])];
        const bool onRock = m.ground[0] == 'r';
        const int x = 1 + int((h >> 20) % std::uint64_t(std::max(1, g.w - m.w - 1)));
        const int y = 1 + int((h >> 40) % std::uint64_t(std::max(1, g.h - m.h - 1)));
        bool ok = true;
        for (int j = -1; j <= m.h && ok; ++j)
            for (int i = -1; i <= m.w && ok; ++i) {
                if (!g.inside(x + i, y + j)) {
                    ok = false;
                    break;
                }
                const std::size_t ci = g.at(x + i, y + j);
                if (g.role[ci] != (onRock ? kRock : kSand) || g.special[ci] || avoid[ci]) ok = false;
                if (!onRock && !cx.d->isPlainSand(g.tile[ci])) ok = false;
                if (onRock && !cx.d->isPlainRock(g.tile[ci])) ok = false;
            }
        if (!ok) continue;
        for (int k = 0; k < m.w * m.h; ++k) {
            const std::size_t ci = g.at(x + k % m.w, y + k / m.w);
            g.tile[ci] = std::uint16_t(m.tiles[k]);
            g.role[ci] = kDecor;
        }
        ++placed;
    }
    return placed;
}

// ---- distances

std::vector<int> stepsFrom(const Ctx& cx, const std::vector<std::size_t>& from, int limit) {
    const Grid& g = cx.g;
    std::vector<int> dist(g.tile.size(), -1);
    std::deque<std::size_t> q;
    for (std::size_t s : from) {
        dist[s] = 0;
        q.push_back(s);
    }
    while (!q.empty()) {
        const std::size_t i = q.front();
        q.pop_front();
        if (limit >= 0 && dist[i] >= limit) continue;
        const int x = int(i % std::size_t(g.w)), y = int(i / std::size_t(g.w));
        static constexpr int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& dv : d4) {
            const int nx = x + dv[0], ny = y + dv[1];
            if (!g.inside(nx, ny)) continue;
            const std::size_t ni = g.at(nx, ny);
            if (dist[ni] >= 0 || !(flagsAt(cx, ni) & kDrive)) continue;
            dist[ni] = dist[i] + 1;
            q.push_back(ni);
        }
    }
    return dist;
}

// ---- spice (6.6)

int rasterField(Ctx& cx, const Field& f, std::vector<std::uint8_t>& level) {
    int added = 0;
    Grid& g = cx.g;
    int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
    for (const P256& q : f.line) x0 = std::min(x0, q.x >> 8), y0 = std::min(y0, q.y >> 8), x1 = std::max(x1, q.x >> 8), y1 = std::max(y1, q.y >> 8);
    const int pad = f.halfW / 256 * 2 + 3;
    x0 = std::max(0, x0 - pad), y0 = std::max(0, y0 - pad), x1 = std::min(g.w - 1, x1 + pad), y1 = std::min(g.h - 1, y1 + pad);
    const Noise wn(f.seed, sSpice, 3), wn2(f.seed ^ 9, sSpice, 9);
    std::int64_t total = 0;
    std::vector<std::int64_t> segLen;
    for (std::size_t k = 0; k + 1 < f.line.size(); ++k) segLen.push_back(dist256(f.line[k], f.line[k + 1])), total += segLen.back();
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const P256 c{x * 256 + 128, y * 256 + 128};
            // distance to the line and how far along it
            std::int64_t best = INT64_MAX, along = 0, acc = 0;
            for (std::size_t k = 0; k + 1 < f.line.size(); ++k) {
                const std::int64_t dd = segDist256(c, f.line[k], f.line[k + 1]);
                if (dd < best) {
                    best = dd;
                    along = acc + dist256(c, f.line[k]);
                }
                acc += segLen[k];
            }
            const int pm = total ? int(std::min<std::int64_t>(1000, along * 1000 / total)) : 0;
            // width: narrower towards the ends, varying at two scales
            const int taper = std::min(pm, 1000 - pm);
            std::int64_t w = std::int64_t(f.halfW) * (550 + std::min(450, taper * 3)) / 1000;
            w += std::int64_t(f.halfW) * (wn.at(c.x, c.y) * 2 / 5 + wn2.at(c.x, c.y) * 3 / 5) / 512;
            if (best > w) continue;
            const std::size_t i = g.at(x, y);
            if (g.role[i] != kSand || !cx.d->isPlainSand(g.tile[i])) continue;
            std::uint8_t lv = 2;
            if (f.coreW > 0 && pm >= f.coreFrom && pm <= f.coreTo && best <= f.coreW + (wn.at(c.y, c.x) * f.coreW / 600)) lv = 4;
            if (!level[i]) ++added;
            level[i] = std::max(level[i], lv);
        }
    return added;
}

Field makeField(const Ctx& cx, P256 c, int lenCells, int halfW, int thickPct, std::uint64_t seed) {
    Rng rng(seed);
    Field f;
    f.seed = seed;
    const int a = rng.below(16);
    const int len = lenCells * 256 / 2;
    P256 a0{c.x - len * cos16(a) / 256, c.y - len * sin16(a) / 256}, a1{c.x + len * cos16(a) / 256, c.y + len * sin16(a) / 256};
    const int bend = (rng.below(5) - 2) * lenCells * 256 / 10;
    P256 m{(a0.x + a1.x) / 2 - sin16(a) * bend / 256, (a0.y + a1.y) / 2 + cos16(a) * bend / 256};
    f.line = {a0, m, a1};
    f.halfW = halfW * 256;
    if (thickPct > 0) {
        const int from = rng.between(50, 450), span = rng.between(300, 500);
        f.coreFrom = from;
        f.coreTo = std::min(1000, from + span);
        f.coreW = std::max(160, f.halfW * thickPct / 100);
    }
    (void)cx;
    return f;
}

// Symmetric layouts: drop field centres whose own images come closer than `minCells` (a field would meet its mirror
// image and form a ring or an arc across the axis). Keeps the list when nothing would be left.
void awayFromAxes(const Plan& p, const Grid& g, std::vector<std::size_t>& cand, int minCells) {
    const int G = int(p.fr.ops.size());
    if (G <= 1) return;
    std::vector<std::size_t> keep;
    for (std::size_t i : cand) {
        const P256 c{int(i % std::size_t(g.w)) * 256 + 128, int(i / std::size_t(g.w)) * 256 + 128};
        bool ok = true;
        for (int oi = 1; oi < G && ok; ++oi)
            if (dist256(c, p.fr.apply(p.fr.ops[std::size_t(oi)], c)) < std::int64_t(minCells) * 256) ok = false;
        if (ok) keep.push_back(i);
    }
    if (!keep.empty()) cand.swap(keep);
}

int spiceUnits(const Ctx& cx, const std::vector<int>& dist, int limit) {
    int u = 0;
    for (std::size_t i = 0; i < dist.size(); ++i)
        if (dist[i] >= 0 && dist[i] <= limit) u += cx.g.special[i] == kSpThin ? 1 : cx.g.special[i] == kSpThick ? 2 : 0;
    return u;
}

void placeSpice(Ctx& cx) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const Options& o = p.rc.options;
    const std::uint64_t sd = layerSeed(p.rc, Layer::Spice);
    std::vector<std::uint8_t> level(g.tile.size(), 0);
    std::int64_t sandCells = 0;
    for (std::size_t i = 0; i < g.tile.size(); ++i) sandCells += g.role[i] == kSand ? 1 : 0;
    const std::int64_t target = std::int64_t(p.W) * p.H * lerp3(o.spice, 50, 180, 300) / 1000;
    const int thickPct = lerp3(o.thickSpice, 25, 55, 80);
    const int fieldScale = lerp3(o.spiceFields, 60, 100, 160);
    const int homeTarget = std::max(100, lerp3(o.homeSpice, 110, 220, 350));
    const int G = int(p.fr.ops.size());
    std::vector<Field> fields;
    // home fields: a sand cell 9 to 15 vehicle steps from the site, per base site, imaged
    for (std::size_t si = 0; si < p.sites.size(); ++si) {
        const Site& s = p.sites[si];
        if (s.op != 0) continue;
        const std::size_t start = g.at(std::clamp(s.c.x >> 8, 0, p.W - 1), std::clamp(s.c.y >> 8, 0, p.H - 1));
        const std::vector<int> dist = stepsFrom(cx, {start}, 40);
        std::vector<std::size_t> cand;
        for (std::size_t i = 0; i < dist.size(); ++i)
            if (dist[i] >= s.homeR - 1 && dist[i] <= s.homeR + 7 && g.role[i] == kSand) cand.push_back(i);
        if (cand.empty())
            for (std::size_t i = 0; i < dist.size(); ++i)
                if (dist[i] >= 6 && g.role[i] == kSand) cand.push_back(i);
        if (cand.empty()) continue;
        const int len = (10 + o.homeSpice / 8) * fieldScale / 100, hw = 2 + o.homeSpice / 40;
        awayFromAxes(p, g, cand, len + 4 * hw + 6);
        const std::size_t pick = cand[std::size_t(mix(sd, sSpice, std::int64_t(si)) % cand.size())];
        const P256 c{int(pick % std::size_t(g.w)) * 256 + 128, int(pick / std::size_t(g.w)) * 256 + 128};
        const Field f = makeField(cx, c, len, hw, thickPct, mix(sd, sSpice, std::int64_t(si), 1));
        for (int oi = 0; oi < G; ++oi) {
            Field fi = f;
            for (P256& q : fi.line) q = p.fr.apply(p.fr.ops[std::size_t(oi)], q);
            fields.push_back(fi);
        }
    }
    for (const Field& f : fields) rasterField(cx, f, level);
    // middle fields until the budget is reached
    std::int64_t have = 0;
    for (std::uint8_t v : level) have += v ? 1 : 0;
    const int fieldLen = (16 + std::max(p.W, p.H) / 16) * fieldScale / 100, fieldW = 2 + fieldScale / 50;
    for (int t = 0; t < 4000 * G && have < target; ++t) {  // (symmetric layouts: most tries land near an axis)
        const std::uint64_t h = mix(sd, sSpice, t, 7);
        const int x = int(h % std::uint64_t(p.W)), y = int((h >> 24) % std::uint64_t(p.H));
        const P256 c{x * 256 + 128, y * 256 + 128};
        bool ok = g.role[g.at(x, y)] == kSand && !level[g.at(x, y)];
        for (const Site& s : p.sites)
            if (ok && dist256(c, s.c) < std::int64_t(s.homeR + 8) * 256) ok = false;
        // symmetric layouts: a field must not meet its own image (no rings or arcs across an axis); near an axis it is
        // made shorter, and where even a short one would meet its image it is not made
        int len = fieldLen, fw = fieldW;
        if (G > 2) fw = std::max(2, fieldW - 1);  // four or eight images leave little room between the axes
        for (int oi = 1; oi < G && ok; ++oi) {
            const int d = int(dist256(c, p.fr.apply(p.fr.ops[std::size_t(oi)], c)) / 256);
            len = std::min(len, (d - 2 * fw - 6) * 2 / 3);  // its half length, bend and width stay short of the image
        }
        if (len < 4) ok = false;
        if (!ok) continue;
        const Field f = makeField(cx, c, len, fw, thickPct, mix(sd, sSpice, t, 8));
        for (int oi = 0; oi < G; ++oi) {
            Field fi = f;
            for (P256& q : fi.line) q = p.fr.apply(p.fr.ops[std::size_t(oi)], q);
            have += rasterField(cx, fi, level);
        }
    }
    if (std::getenv("D2K_MAPGEN_DEBUG")) std::fprintf(stderr, "spice: %lld of %lld cells before the symmetry pass\n", (long long)have, (long long)target);
    // a thick cell is surrounded by spice where its neighbour is plain sand
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            if (level[g.at(x, y)] != 4) continue;
            for (int b = -1; b <= 1; ++b)
                for (int a = -1; a <= 1; ++a) {
                    if (!g.inside(x + a, y + b)) continue;
                    const std::size_t ni = g.at(x + a, y + b);
                    if (!level[ni] && g.role[ni] == kSand) level[ni] = 2;
                }
        }
    // symmetric layouts: a cell keeps its spice only when every image of it can take spice too (6.8)
    if (G > 1)
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x) {
                const std::size_t i = g.at(x, y);
                if (!level[i]) continue;
                std::uint8_t lv = level[i];
                for (int oi = 1; oi < G; ++oi) {
                    const P256 q = p.fr.apply(p.fr.ops[std::size_t(oi)], {x * 256 + 128, y * 256 + 128});
                    const int qx = q.x >> 8, qy = q.y >> 8;
                    if (!g.inside(qx, qy) || g.role[g.at(qx, qy)] != kSand) lv = 0;
                    else lv = std::min(lv, level[g.at(qx, qy)]);
                }
                if (lv != level[i]) level[i] = lv | 0x80;  // marked: fixed after the pass
            }
    for (std::size_t i = 0; i < g.tile.size(); ++i) level[i] &= 0x7f;
    for (std::size_t i = 0; i < g.tile.size(); ++i)
        if (level[i]) g.special[i] = level[i] == 4 ? kSpThick : kSpThin;
    (void)sandCells;
    (void)homeTarget;
}

// More spice near a start that has too little within 30 steps (6.10 "spice").
void topUpHomeSpice(Ctx& cx) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const Options& o = p.rc.options;
    const int homeTarget = std::max(100, lerp3(o.homeSpice, 110, 220, 350) * 7 / 10);
    const std::uint64_t sd = layerSeed(p.rc, Layer::Spice);
    const int G = int(p.fr.ops.size());
    for (std::size_t si = 0; si < p.sites.size(); ++si) {
        const Site& s = p.sites[si];
        if (s.flagCells.empty() || s.op != 0) continue;  // images get the same field through their op
        for (int round = 0; round < 3; ++round) {
            const std::size_t f0 = g.at(s.flagCells[0][0], s.flagCells[0][1]);
            const std::vector<int> dist = stepsFrom(cx, {f0}, 30);
            if (spiceUnits(cx, dist, 30) >= homeTarget) break;
            std::vector<std::size_t> cand;
            for (std::size_t i = 0; i < dist.size(); ++i)
                if (dist[i] >= 7 && dist[i] <= 22 && g.role[i] == kSand && !g.special[i]) cand.push_back(i);
            if (cand.empty()) {
                cx.rep.problems.push_back("start " + std::to_string(si + 1) + ": no open sand for a home spice field");
                break;
            }
            awayFromAxes(p, g, cand, 10 + 4 * 3 + 6);
            const std::size_t pick = cand[std::size_t(mix(sd, sSpice, std::int64_t(si), 100 + round) % cand.size())];
            std::vector<std::uint8_t> level(g.tile.size(), 0);
            const Field f = makeField(cx, {int(pick % std::size_t(g.w)) * 256 + 128, int(pick / std::size_t(g.w)) * 256 + 128}, 10, 3,
                                      lerp3(o.thickSpice, 25, 55, 80), mix(sd, sSpice, std::int64_t(si), 200 + round));
            for (int oi = 0; oi < G; ++oi) {
                Field fi = f;
                for (P256& q : fi.line) q = p.fr.apply(p.fr.ops[std::size_t(oi)], q);
                rasterField(cx, fi, level);
            }
            for (std::size_t i = 0; i < level.size(); ++i)
                if (level[i] && !g.special[i]) g.special[i] = level[i] == 4 ? kSpThick : kSpThin;
            // thick cells next to bare sand become thin
            for (std::size_t i = 0; i < level.size(); ++i) {
                if (g.special[i] != kSpThick) continue;
                const int x = int(i % std::size_t(g.w)), y = int(i / std::size_t(g.w));
                for (int b = -1; b <= 1; ++b)
                    for (int a = -1; a <= 1; ++a)
                        if (g.inside(x + a, y + b) && g.role[g.at(x + a, y + b)] == kSand && !g.special[g.at(x + a, y + b)])
                            g.special[g.at(x + a, y + b)] = kSpThin;
            }
            cx.rep.repairs.push_back("start " + std::to_string(si + 1) + ": home spice field added");
        }
    }
}

// ---- flags (6.7)

bool deployOk(const Ctx& cx, int x, int y) {
    const Grid& g = cx.g;
    if (y < 3 || x < 2 || x > g.w - 3 || y > g.h - 3) return false;
    for (int b = -2; b <= 2; ++b)
        for (int a = -2; a <= 2; ++a) {
            const std::size_t i = g.at(x + a, y + b);
            if (!(cx.atr->flagsFor(g.tile[i]) & kBuild) || g.special[i]) return false;
        }
    return true;
}

void placeFlags(Ctx& cx) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const std::uint64_t sd = layerSeed(p.rc, Layer::Starts);
    std::vector<std::array<int, 2>> all;
    auto& all2 = all;
    for (std::size_t si = 0; si < p.sites.size(); ++si) {
        Site& s = p.sites[si];
        s.flagCells.clear();
        // a symmetric image takes the images of its base site's flags where they pass (6.8)
        if (s.op != 0) {
            const Site* b0 = nullptr;
            for (const Site& o : p.sites)
                if (o.base == s.base && o.op == 0) b0 = &o;
            bool all = b0 != nullptr && !b0->flagCells.empty();
            std::vector<std::array<int, 2>> img;
            if (all)
                for (const auto& f : b0->flagCells) {
                    const P256 q = p.fr.apply(p.fr.ops[std::size_t(s.op)], {f[0] * 256 + 128, f[1] * 256 + 128});
                    const int x = q.x >> 8, y = q.y >> 8;
                    if (!g.inside(x, y) || !deployOk(cx, x, y)) all = false;
                    img.push_back({x, y});
                }
            if (all) {
                for (const auto& f : img) {
                    s.flagCells.push_back(f);
                    all2.push_back(f);
                }
                continue;
            }
            cx.rep.notes.push_back("start " + std::to_string(si + 1) + ": its flags are not exact images (cliffs differ)");
        }
        const int cx0 = std::clamp(s.c.x >> 8, 0, p.W - 1), cy0 = std::clamp(s.c.y >> 8, 0, p.H - 1);
        const int ringR = s.flags == 1 ? 0 : s.flags == 2 ? 4 : 5;
        const int a0 = int(mix(sd, sFlags, std::int64_t(s.base)) % 16);
        for (int f = 0; f < s.flags; ++f) {
            const int a = (a0 + f * 16 / std::max(1, s.flags)) & 15;
            // symmetric copies mirror the angle through their op
            const P256 want0{cx0 * 256 + 128 + ringR * cos16(a), cy0 * 256 + 128 + ringR * sin16(a)};
            const int wx = std::clamp(want0.x >> 8, 0, p.W - 1), wy = std::clamp(want0.y >> 8, 0, p.H - 1);
            // nearest passing cell (square spiral by distance, then row, then column)
            int bx = -1, by = -1;
            for (int r = 0; r <= 12 && bx < 0; ++r)
                for (int dy = -r; dy <= r && bx < 0; ++dy)
                    for (int dx = -r; dx <= r; ++dx) {
                        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                        const int x = wx + dx, y = wy + dy;
                        if (!g.inside(x, y) || !deployOk(cx, x, y)) continue;
                        bool apart = true;
                        for (const auto& o : all)
                            if (std::abs(o[0] - x) < 5 && std::abs(o[1] - y) < 5) apart = false;
                        if (!apart) continue;
                        bx = x, by = y;
                        break;
                    }
            if (bx < 0) {
                cx.rep.problems.push_back("start " + std::to_string(si + 1) + ": no buildable 5 x 5 for flag " + std::to_string(f + 1));
                continue;
            }
            s.flagCells.push_back({bx, by});
            all.push_back({bx, by});
        }
    }
}

// ---- blooms and worm spots

void placeBlooms(Ctx& cx, const std::vector<std::uint8_t>& reach) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const Options& o = p.rc.options;
    const std::uint64_t sd = layerSeed(p.rc, Layer::Blooms);
    const std::int64_t area = std::int64_t(p.W) * p.H;
    int want = int(area * lerp3(o.blooms, 0, 17, 40) / 10000);
    if (std::max(p.W, p.H) <= 255) want = std::min(want, 28);
    const int G = int(p.fr.ops.size());
    want = want / G * G;
    // distance to the nearest spice (Chebyshev, capped)
    std::vector<std::pair<int, int>> placed;
    for (int t = 0; t < want * 200 && int(placed.size()) < want; ++t) {
        const std::uint64_t h = mix(sd, sBlooms, t);
        const int x = 2 + int(h % std::uint64_t(std::max(1, p.W - 4))), y = 2 + int((h >> 24) % std::uint64_t(std::max(1, p.H - 4)));
        std::vector<std::array<int, 2>> imgs;
        bool ok = true;
        for (int oi = 0; oi < G && ok; ++oi) {
            const P256 q = p.fr.apply(p.fr.ops[std::size_t(oi)], {x * 256 + 128, y * 256 + 128});
            const int qx = q.x >> 8, qy = q.y >> 8;
            if (qx < 2 || qy < 2 || qx >= p.W - 2 || qy >= p.H - 2) {
                ok = false;
                break;
            }
            for (int b = -2; b <= 2 && ok; ++b)
                for (int a = -2; a <= 2 && ok; ++a) {
                    const std::size_t i = g.at(qx + a, qy + b);
                    if (g.role[i] != kSand || g.special[i]) ok = false;
                }
            if (!ok || !reach[g.at(qx, qy)]) {
                ok = false;
                break;
            }
            int near = 99;
            for (int b = -9; b <= 9; ++b)
                for (int a = -9; a <= 9; ++a)
                    if (g.inside(qx + a, qy + b)) {
                        const std::uint16_t sp = g.special[g.at(qx + a, qy + b)];
                        if (sp == kSpThin || sp == kSpThick) near = std::min(near, std::max(std::abs(a), std::abs(b)));
                    }
            if (near < 3 || near > 9) ok = false;
            for (const Site& s : p.sites)
                for (const auto& f : s.flagCells)
                    if (std::abs(f[0] - qx) < 8 && std::abs(f[1] - qy) < 8) ok = false;
            for (const auto& b : placed)
                if (std::abs(b.first - qx) < 5 && std::abs(b.second - qy) < 5) ok = false;
            for (const auto& im : imgs)
                if (std::abs(im[0] - qx) < 5 && std::abs(im[1] - qy) < 5) ok = false;
            imgs.push_back({qx, qy});
        }
        if (!ok) continue;
        for (const auto& im : imgs) {
            g.special[g.at(im[0], im[1])] = kSpBloom;
            placed.push_back({im[0], im[1]});
        }
    }
    cx.rep.blooms = int(placed.size());
}

void placeWorms(Ctx& cx, const std::vector<std::uint8_t>& reach) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    const Options& o = p.rc.options;
    const std::uint64_t sd = layerSeed(p.rc, Layer::Worms);
    int want = std::max(p.W, p.H) <= 255 ? std::min(8, (o.worms * 6 + 50) / 100)
                                          : int(std::int64_t(p.W) * p.H * o.worms / 50 / (128 * 128));
    const int G = int(p.fr.ops.size());
    if (G > 1) want = (want + G - 1) / G * G;
    std::vector<std::array<int, 2>> placed;
    for (int t = 0; t < want * 300 && int(placed.size()) < want; ++t) {
        const std::uint64_t h = mix(sd, sWorms, t);
        const int x = 1 + int(h % std::uint64_t(std::max(1, p.W - 2))), y = 1 + int((h >> 24) % std::uint64_t(std::max(1, p.H - 2)));
        std::vector<std::array<int, 2>> imgs;
        bool ok = true;
        for (int oi = 0; oi < G && ok; ++oi) {
            const P256 q = p.fr.apply(p.fr.ops[std::size_t(oi)], {x * 256 + 128, y * 256 + 128});
            const int qx = q.x >> 8, qy = q.y >> 8;
            if (!g.inside(qx, qy)) {
                ok = false;
                break;
            }
            const std::size_t i = g.at(qx, qy);
            if (g.role[i] != kSand || g.special[i] || !reach[i]) ok = false;
            const int minD = t < want * 150 ? 20 : 9;
            for (const Site& s : p.sites)
                for (const auto& f : s.flagCells)
                    if (std::abs(f[0] - qx) < minD && std::abs(f[1] - qy) < minD) ok = false;
            for (const auto& w : placed)
                if (std::abs(w[0] - qx) < 16 && std::abs(w[1] - qy) < 16) ok = false;
            for (const auto& w : imgs)
                if (std::abs(w[0] - qx) < 16 && std::abs(w[1] - qy) < 16) ok = false;
            imgs.push_back({qx, qy});
        }
        if (!ok) continue;
        for (const auto& w : imgs) {
            g.special[g.at(w[0], w[1])] = kSpWorm;
            placed.push_back(w);
        }
    }
    cx.rep.wormSpots = int(placed.size());
}

// ---- checks (6.10)

std::vector<std::uint8_t> mainArea(const Ctx& cx, std::vector<std::size_t> from) {
    std::vector<std::uint8_t> r(cx.g.tile.size(), 0);
    if (from.empty()) {
        // the largest drivable area
        std::vector<int> comp(cx.g.tile.size(), -1);
        int best = -1, bestSize = 0, id = 0;
        for (std::size_t i = 0; i < comp.size(); ++i) {
            if (comp[i] >= 0 || !(flagsAt(cx, i) & kDrive)) continue;
            const std::vector<int> d = stepsFrom(cx, {i}, -1);
            int n = 0;
            for (std::size_t k = 0; k < d.size(); ++k)
                if (d[k] >= 0) comp[k] = id, ++n;
            if (n > bestSize) bestSize = n, best = id;
            ++id;
        }
        for (std::size_t i = 0; i < comp.size(); ++i) r[i] = comp[i] == best && best >= 0;
        return r;
    }
    const std::vector<int> d = stepsFrom(cx, from, -1);
    for (std::size_t i = 0; i < d.size(); ++i) r[i] = d[i] >= 0;
    return r;
}

void measure(Ctx& cx) {
    Plan& p = cx.plan;
    Grid& g = cx.g;
    Report& rep = cx.rep;
    const std::int64_t n = std::int64_t(g.tile.size());
    std::int64_t build = 0, blocked = 0, dunes = 0, spice = 0, thick = 0;
    for (std::size_t i = 0; i < g.tile.size(); ++i) {
        const std::uint32_t f = flagsAt(cx, i);
        build += (f & kBuild) ? 1 : 0;
        blocked += (f & kDrive) ? 0 : 1;
        dunes += (g.role[i] == kDune || g.role[i] == detail::kDuneEdge) ? 1 : 0;
        spice += (g.special[i] == kSpThin || g.special[i] == kSpThick) ? 1 : 0;
        thick += g.special[i] == kSpThick ? 1 : 0;
    }
    rep.buildablePct10 = int(build * 1000 / n);
    rep.blockedPct10 = int(blocked * 1000 / n);
    rep.dunePct10 = int(dunes * 1000 / n);
    rep.spicePct10 = int(spice * 1000 / n);
    rep.thickPct10 = spice ? int(thick * 1000 / spice) : 0;
    rep.sites.clear();
    rep.flags = 0;
    std::vector<std::size_t> flagIdx;
    for (const Site& s : p.sites)
        for (const auto& f : s.flagCells) flagIdx.push_back(g.at(f[0], f[1]));
    rep.flags = int(flagIdx.size());
    const std::vector<std::uint8_t> area = flagIdx.empty() ? mainArea(cx, {}) : mainArea(cx, {flagIdx[0]});
    rep.oneLand = true;
    for (std::size_t fi : flagIdx)
        if (!area[fi]) rep.oneLand = false;
    std::int64_t drivable = 0, inArea = 0;
    for (std::size_t i = 0; i < g.tile.size(); ++i)
        if (flagsAt(cx, i) & kDrive) {
            ++drivable;
            inArea += area[i] ? 1 : 0;
        }
    rep.pocketCells = int(drivable - inArea);
    rep.maxDetourPct = 0;
    for (std::size_t si = 0; si < p.sites.size(); ++si) {
        const Site& s = p.sites[si];
        SiteReport sr;
        sr.x = s.c.x >> 8;
        sr.y = s.c.y >> 8;
        sr.flags = s.flagCells;
        if (!s.flagCells.empty()) {
            const std::size_t f0 = g.at(s.flagCells[0][0], s.flagCells[0][1]);
            // buildable cells joined to the flag
            std::vector<std::uint8_t> seen(g.tile.size(), 0);
            std::deque<std::size_t> q{f0};
            seen[f0] = 1;
            int cnt = 0;
            while (!q.empty()) {
                const std::size_t i = q.front();
                q.pop_front();
                if (!(flagsAt(cx, i) & kBuild)) continue;
                ++cnt;
                const int x = int(i % std::size_t(g.w)), y = int(i / std::size_t(g.w));
                static constexpr int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& dv : d4)
                    if (g.inside(x + dv[0], y + dv[1]) && !seen[g.at(x + dv[0], y + dv[1])]) {
                        seen[g.at(x + dv[0], y + dv[1])] = 1;
                        q.push_back(g.at(x + dv[0], y + dv[1]));
                    }
            }
            sr.buildable = cnt;
            // a buildable 6 x 6 within 10 cells
            const int fx = s.flagCells[0][0], fy = s.flagCells[0][1];
            for (int y = fy - 10; y <= fy + 4 && !sr.block6; ++y)
                for (int x = fx - 10; x <= fx + 4 && !sr.block6; ++x) {
                    bool all = true;
                    for (int b = 0; b < 6 && all; ++b)
                        for (int a = 0; a < 6 && all; ++a)
                            if (!g.inside(x + a, y + b) || !(flagsAt(cx, g.at(x + a, y + b)) & kBuild)) all = false;
                    sr.block6 = all;
                }
            const std::vector<int> dist = stepsFrom(cx, {f0}, 60);
            sr.spice30 = spiceUnits(cx, dist, 30);
            sr.spice60 = spiceUnits(cx, dist, 60);
            int ns = -1;
            for (std::size_t i = 0; i < dist.size(); ++i)
                if (dist[i] >= 0 && (g.special[i] == kSpThin || g.special[i] == kSpThick) && (ns < 0 || dist[i] < ns)) ns = dist[i];
            sr.nearestSpice = ns;
            for (const auto& f : s.flagCells) sr.deploy = sr.deploy && deployOk(cx, f[0], f[1]) == false ? sr.deploy : sr.deploy;
            // steps to the nearest other site
            const std::vector<int> all = stepsFrom(cx, {f0}, -1);
            int best = -1;
            for (std::size_t sj = 0; sj < p.sites.size(); ++sj) {
                if (sj == si || p.sites[sj].flagCells.empty()) continue;
                const int fx2 = p.sites[sj].flagCells[0][0], fy2 = p.sites[sj].flagCells[0][1];
                const int dd = all[g.at(fx2, fy2)];
                if (dd < 0) continue;
                if (best < 0 || dd < best) best = dd;
                const int cb = std::abs(fx2 - fx) + std::abs(fy2 - fy);
                if (cb > 0) rep.maxDetourPct = std::max(rep.maxDetourPct, dd * 100 / cb);
            }
            sr.toNearestSite = best;
        }
        rep.sites.push_back(sr);
    }
    // bad joins left in the whole map
    int bad = 0;
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            const std::uint16_t t = g.tile[g.at(x, y)];
            if (x + 1 < g.w && !cx.d->okH(t, g.tile[g.at(x + 1, y)])) ++bad;
            if (y + 1 < g.h && !cx.d->okV(t, g.tile[g.at(x, y + 1)])) ++bad;
        }
    rep.badJoins = bad;
}


}  // namespace

std::uint64_t mapHash(const formats::MapFile& m) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto put = [&](std::uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            h ^= (v >> (8 * i)) & 0xff;
            h *= 0x100000001b3ull;
        }
    };
    put(std::uint32_t(m.width), 2);
    put(std::uint32_t(m.height), 2);
    for (const auto& c : m.cells) {
        put(c.tile, 2);
        put(c.special, 2);
    }
    return h;
}

GeneratedMap generate(const Recipe& in, const formats::TileAtr& atr, const JobRunner&) {
    GeneratedMap out;
    std::vector<std::string> changed;
    const Recipe rc = nearestValid(in, limitsFor(in.width, in.height, 16000), &changed);
    out.recipe = rc;
    Ctx cx;
    cx.d = &TilesetDescription::get(rc.tileset);
    cx.atr = &atr;
    for (const auto& c : changed) cx.rep.notes.push_back("recipe: " + c);
    Plan& p = cx.plan;
    p.rc = rc;
    p.W = rc.width;
    p.H = rc.height;
    p.seed = rc.seed;
    p.fr.W = std::int64_t(p.W) * 256;
    p.fr.H = std::int64_t(p.H) * 256;
    p.fr.ops = opsOf(rc.options.layout);
    StageClock clk;
    planSites(p);
    planLandforms(p);
    clk.lap("plan");
    // Terrain with repairs: a start that vehicles cannot reach loses the cliffs around it (at most three rounds).
    for (int round = 0; round < 4; ++round) {
        buildTerrain(cx);
        for (std::size_t i = 0; i < cx.g.tile.size(); ++i) cx.g.special[i] = 0;
        placeFlags(cx);
        std::vector<std::size_t> flags;
        for (const Site& s : p.sites)
            for (const auto& f : s.flagCells) flags.push_back(cx.g.at(f[0], f[1]));
        if (flags.empty() || round == 3) break;
        const std::vector<std::uint8_t> area = mainArea(cx, {flags[0]});
        std::vector<std::uint8_t> bad(cx.g.tile.size(), 0);
        bool allIn = true;
        // the flags outside the first flag's area, and the first flag's own area when most flags are elsewhere
        int outside = 0;
        for (std::size_t fi : flags) outside += area[fi] ? 0 : 1;
        const std::vector<std::uint8_t> other = outside * 2 > int(flags.size()) ? area : std::vector<std::uint8_t>{};
        std::vector<std::size_t> stuck;
        for (std::size_t fi : flags)
            if (!area[fi]) allIn = false, stuck.push_back(fi);
        if (allIn) break;
        const std::vector<std::uint8_t> stuckArea = mainArea(cx, stuck);
        // landforms whose cliff cells border the cut-off area lose their cliffs
        int dropped = 0;
        for (std::size_t li = 0; li < p.lands.size(); ++li) {
            Landform& L = p.lands[li];
            if (L.noCliffs) continue;
            bool touches = false;
            for (int y = L.by0; y <= L.by1 && !touches; ++y)
                for (int x = L.bx0; x <= L.bx1 && !touches; ++x) {
                    if (!cx.g.chain[cx.g.at(x, y)]) continue;
                    static constexpr int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    for (const auto& dv : d4)
                        if (cx.g.inside(x + dv[0], y + dv[1]) && stuckArea[cx.g.at(x + dv[0], y + dv[1])]) touches = true;
                }
            if (touches) {
                L.noCliffs = true;
                ++dropped;
            }
        }
        cx.rep.repairs.push_back("cut-off start: cliffs removed from " + std::to_string(dropped) + " landform(s)");
        if (!dropped) break;
        (void)bad;
        (void)other;
    }
    clk.lap("terrain");
    cx.rep.landforms = int(p.lands.size());
    if (std::getenv("D2K_MAPGEN_DEBUG"))
        for (const Landform& L : p.lands) std::fprintf(stderr, "land kind %d r %d at %d,%d op %d\n", int(L.kind), L.r, L.c.x >> 8, L.c.y >> 8, L.op);
    // spice, then flags again on the final ground, blooms, worm spots, decorations
    placeSpice(cx);
    for (const Site& s : p.sites)
        for (const auto& f : s.flagCells) cx.g.special[cx.g.at(f[0], f[1])] = 0;
    placeFlags(cx);
    topUpHomeSpice(cx);
    std::vector<std::size_t> flagIdx;
    for (const Site& s : p.sites)
        for (const auto& f : s.flagCells) flagIdx.push_back(cx.g.at(f[0], f[1]));
    const std::vector<std::uint8_t> reach = flagIdx.empty() ? mainArea(cx, {}) : mainArea(cx, {flagIdx[0]});
    // nothing placed in pockets: spice there is removed
    for (std::size_t i = 0; i < cx.g.tile.size(); ++i)
        if (!reach[i] && (cx.g.special[i] == kSpThin || cx.g.special[i] == kSpThick)) cx.g.special[i] = 0;
    clk.lap("spice");
    placeBlooms(cx, reach);
    clk.lap("blooms");
    placeWorms(cx, reach);
    // decorations: blocking ones by "rough ground" (outcrops first), others by "decorations"; never near a start,
    // on spice or next to it
    {
        std::vector<std::uint8_t> avoid(cx.g.tile.size(), 0);
        for (int y = 0; y < cx.g.h; ++y)
            for (int x = 0; x < cx.g.w; ++x) {
                if (!cx.g.special[cx.g.at(x, y)]) continue;
                for (int b = -2; b <= 2; ++b)
                    for (int a = -2; a <= 2; ++a)
                        if (cx.g.inside(x + a, y + b)) avoid[cx.g.at(x + a, y + b)] = 1;
            }
        for (const Site& s : p.sites)
            for (const auto& f : s.flagCells)
                for (int b = -9; b <= 9; ++b)
                    for (int a = -9; a <= 9; ++a)
                        if (cx.g.inside(f[0] + a, f[1] + b)) avoid[cx.g.at(f[0] + a, f[1] + b)] = 1;
        const std::uint64_t dseed = layerSeed(rc, Layer::Decorations);
        const Options& o = rc.options;
        int placed = 0;
        for (std::size_t li = 0; li < p.lands.size(); ++li) {
            const Landform& L = p.lands[li];
            if (L.kind != kOutcrops) continue;
            const int n = 2 + L.r / 2;
            placed += placeDecorations(cx, 1, true, n / 2 + 1, L.bx0, L.by0, L.bx1, L.by1, mix(dseed, sDecor, std::int64_t(li)), avoid);
            placed += placeDecorations(cx, 0, true, n / 2, L.bx0, L.by0, L.bx1, L.by1, mix(dseed, sDecor, std::int64_t(li), 1), avoid);
        }
        const std::int64_t area = std::int64_t(p.W) * p.H;
        const int rough = int(area * lerp3(o.rough, 0, 35, 80) / 10000);
        const int deco = int(area * lerp3(o.decorations, 0, 25, 50) / 10000);
        placed += placeDecorations(cx, 1, true, rough / 2, 0, 0, p.W - 1, p.H - 1, mix(dseed, sDecor, 1), avoid);
        placed += placeDecorations(cx, 0, true, rough / 2, 0, 0, p.W - 1, p.H - 1, mix(dseed, sDecor, 2), avoid);
        placed += placeDecorations(cx, 1, false, deco / 2, 0, 0, p.W - 1, p.H - 1, mix(dseed, sDecor, 3), avoid);
        placed += placeDecorations(cx, 0, false, deco / 2, 0, 0, p.W - 1, p.H - 1, mix(dseed, sDecor, 4), avoid);
        // Decoration props ("Props" 0 none .. 50 a few .. 100 many: 0 / 2 / 6 per 64 x 64 cells, at least one).
        if (o.props > 0) {
            const int want = std::max(1, int(area * lerp3(o.props, 0, 2, 6) / 4096));
            placed += placeProps(cx, tilesetFile(rc.tileset), want, layerSeed(rc, Layer::Props), avoid);
        }
        cx.rep.decorations = placed;
    }
    // flags last (special 23)
    for (const Site& s : p.sites)
        for (const auto& f : s.flagCells) cx.g.special[cx.g.at(f[0], f[1])] = kSpStart;
    clk.lap("worms+decor");
    measure(cx);
    clk.lap("measure");
    // report and output
    Report& rep = cx.rep;
    rep.width = p.W;
    rep.height = p.H;
    const int side = std::max(p.W, p.H);
    rep.ruleSet = side <= 128 ? "original" : side <= 255 ? "byte" : "experimental";
    rep.worksInOriginal = side <= 128 && rc.tileset == Tileset::Bgbs && rep.flags == 8 && rep.blooms <= 28 && rc.options.baseKit == 0;
    if (!rep.oneLand) rep.problems.push_back("not every start can reach every other by vehicle");
    for (std::size_t i = 0; i < rep.sites.size(); ++i) {
        const SiteReport& s = rep.sites[i];
        if (s.buildable < 150) rep.problems.push_back("start " + std::to_string(i + 1) + ": only " + std::to_string(s.buildable) + " buildable cells");
        if (!s.block6) rep.problems.push_back("start " + std::to_string(i + 1) + ": no buildable 6 x 6");
        if (s.spice30 < 100) rep.problems.push_back("start " + std::to_string(i + 1) + ": " + std::to_string(s.spice30) + " spice within 30 steps");
    }
    out.map.width = p.W;
    out.map.height = p.H;
    out.map.cells.resize(cx.g.tile.size());
    for (std::size_t i = 0; i < cx.g.tile.size(); ++i) out.map.cells[i] = {cx.g.tile[i], cx.g.special[i]};
    rep.hash = mapHash(out.map);
    out.players = rc.options.players;
    out.report = std::move(rep);
    return out;
}

Report check(const formats::MapFile& m, const formats::TileAtr& atr, Tileset ts) {
    Ctx cx;
    cx.d = &TilesetDescription::get(ts);
    cx.atr = &atr;
    cx.plan.W = m.width;
    cx.plan.H = m.height;
    cx.g.init(m.width, m.height);
    for (std::size_t i = 0; i < m.cells.size(); ++i) {
        cx.g.tile[i] = m.cells[i].tile;
        cx.g.special[i] = m.cells[i].special;
        const std::uint16_t t = m.cells[i].tile;
        cx.g.role[i] = cx.d->isPlainSand(t) ? kSand : cx.d->isPlainRock(t) ? kRock : cx.d->isPlainDune(t) ? kDune : kDecor;
    }
    // every flag is its own site (group them by distance: flags within 24 cells share a site)
    for (int y = 0; y < m.height; ++y)
        for (int x = 0; x < m.width; ++x)
            if (m.at(x, y).special == kSpStart) {
                bool joined = false;
                for (Site& s : cx.plan.sites)
                    if (!joined && std::abs((s.c.x >> 8) - x) < 24 && std::abs((s.c.y >> 8) - y) < 24) {
                        s.flagCells.push_back({x, y});
                        joined = true;
                    }
                if (!joined) {
                    Site s;
                    s.c = {x * 256 + 128, y * 256 + 128};
                    s.flagCells.push_back({x, y});
                    cx.plan.sites.push_back(s);
                }
            }
    measure(cx);
    Report rep = cx.rep;
    rep.width = m.width;
    rep.height = m.height;
    int blooms = 0, worms = 0;
    for (const auto& c : m.cells) {
        blooms += c.special >= 41 && c.special <= 45 ? 1 : 0;
        worms += c.special == kSpWorm ? 1 : 0;
    }
    rep.blooms = blooms;
    rep.wormSpots = worms;
    const int side = std::max(m.width, m.height);
    rep.ruleSet = side <= 128 ? "original" : side <= 255 ? "byte" : "experimental";
    if (side <= 255 && blooms > 28) rep.problems.push_back(std::to_string(blooms) + " blooms (at most 28 fit the crate table with room for crates)");
    if (side <= 128 && rep.flags != 8) rep.notes.push_back(std::to_string(rep.flags) + " start flags: the original game needs exactly 8");
    rep.worksInOriginal = side <= 128 && rep.flags == 8 && blooms <= 28;
    if (!rep.oneLand) rep.problems.push_back("not every start can reach every other by vehicle");
    for (std::size_t i = 0; i < rep.sites.size(); ++i) {
        const SiteReport& s = rep.sites[i];
        if (s.buildable < 150) rep.problems.push_back("start " + std::to_string(i + 1) + ": only " + std::to_string(s.buildable) + " buildable cells");
        if (s.spice30 < 100) rep.problems.push_back("start " + std::to_string(i + 1) + ": " + std::to_string(s.spice30) + " spice within 30 steps");
    }
    rep.hash = mapHash(m);
    return rep;
}

std::vector<std::uint8_t> overview(const GeneratedMap& gm, const formats::TileAtr& atr, int maxTexels, int& outW, int& outH) {
    const formats::MapFile& m = gm.map;
    const int side = std::max(m.width, m.height);
    const int step = std::max(1, (side + std::max(1, maxTexels) - 1) / std::max(1, maxTexels));
    outW = (m.width + step - 1) / step;
    outH = (m.height + step - 1) / step;
    std::vector<std::uint8_t> img(std::size_t(outW) * outH, 0);
    const TilesetDescription& d = TilesetDescription::get(gm.recipe.tileset);
    for (int y = 0; y < m.height; y += step)
        for (int x = 0; x < m.width; x += step) {
            const auto& c = m.at(x, y);
            const std::uint32_t f = atr.flagsFor(c.tile);
            Kind k = Kind::Sand;
            if (c.special == kSpStart) k = Kind::Start;
            else if (c.special == kSpWorm) k = Kind::Worm;
            else if (c.special >= 41 && c.special <= 45) k = Kind::Bloom;
            else if (c.special == kSpThick) k = Kind::ThickSpice;
            else if (c.special == kSpThin) k = Kind::ThinSpice;
            else if (d.pieceGroupOf(c.tile) == kRockCliff || d.pieceGroupOf(c.tile) == kSandCliff) k = Kind::Cliff;
            else if (!(f & kDrive)) k = Kind::Rough;
            else if (f & kBuild) k = Kind::Rock;
            else if (d.pieceGroupOf(c.tile) == mapgen::kRockEdge) k = Kind::Rim;
            else if (d.isPlainDune(c.tile) || d.pieceGroupOf(c.tile) == mapgen::kDuneEdge) k = Kind::Dunes;
            img[std::size_t(y / step) * outW + x / step] = std::uint8_t(k);
        }
    return img;
}

}  // namespace d2k::mapgen
