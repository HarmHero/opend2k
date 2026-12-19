#include "mapgen/compose.hpp"

#include "mapgen/hash.hpp"

#include <algorithm>
#include <array>

namespace d2k::mapgen {
namespace detail {

namespace {

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

bool maskAt(const Grid& g, bool dunes, int x, int y) { return dunes ? duneLike(g, x, y) : rockLike(g, x, y); }

std::uint8_t& maskRef(Grid& g, bool dunes, int x, int y) { return dunes ? g.dune[g.at(x, y)] : g.rock[g.at(x, y)]; }

}  // namespace

bool rockLike(const Grid& g, int x, int y) {
    x = clampi(x, 0, g.w - 1);
    y = clampi(y, 0, g.h - 1);
    const std::size_t i = g.at(x, y);
    return g.rock[i] || g.chain[i] == kRockCliff;
}

bool duneLike(const Grid& g, int x, int y) { return g.inside(x, y) && g.dune[g.at(x, y)]; }

std::uint16_t pickWeighted(std::span<const std::uint16_t> tiles, std::span<const std::uint8_t> weights, std::uint64_t h) {
    unsigned total = 0;
    for (std::size_t i = 0; i < tiles.size(); ++i) total += i < weights.size() ? weights[i] : 1u;
    if (!total) return tiles.empty() ? 0 : tiles[0];
    unsigned r = unsigned(h % total);
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        const unsigned wgt = i < weights.size() ? weights[i] : 1u;
        if (r < wgt) return tiles[i];
        r -= wgt;
    }
    return tiles.back();
}

void dropSmall(Grid& g, bool dunes, int least, int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, g.w - 1);
    y1 = std::min(y1, g.h - 1);
    if (x1 < x0 || y1 < y0) return;
    const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    std::vector<std::uint8_t> seen(std::size_t(bw) * std::size_t(bh), 0);
    std::vector<int> comp, stack;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const std::size_t li = std::size_t(y - y0) * bw + (x - x0);
            if (seen[li] || !maskRef(g, dunes, x, y)) continue;
            comp.clear();
            stack.assign(1, int(li));
            seen[li] = 1;
            bool touchesBox = false;
            while (!stack.empty()) {
                const int c = stack.back();
                stack.pop_back();
                comp.push_back(c);
                const int cx = x0 + c % bw, cy = y0 + c / bw;
                static constexpr int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& d : d4) {
                    const int nx = cx + d[0], ny = cy + d[1];
                    if (nx < x0 || ny < y0 || nx > x1 || ny > y1) {
                        if (g.inside(nx, ny) && maskRef(g, dunes, nx, ny)) touchesBox = true;
                        continue;
                    }
                    const std::size_t ni = std::size_t(ny - y0) * bw + (nx - x0);
                    if (!seen[ni] && maskRef(g, dunes, nx, ny)) {
                        seen[ni] = 1;
                        stack.push_back(int(ni));
                    }
                }
            }
            if (int(comp.size()) < least && !touchesBox)
                for (int c : comp) {
                    const int cx = x0 + c % bw, cy = y0 + c / bw;
                    if (!g.lockIn[g.at(cx, cy)]) maskRef(g, dunes, cx, cy) = 0;
                }
        }
}

void regularize(Grid& g, bool dunes, int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, g.w - 1);
    y1 = std::min(y1, g.h - 1);
    auto like = [&](int x, int y) { return maskAt(g, dunes, x, y); };
    auto lockedOut = [&](int x, int y) { return g.lockOut[g.at(x, y)] || g.chain[g.at(x, y)]; };
    auto lockedIn = [&](int x, int y) { return g.lockIn[g.at(x, y)] != 0; };
    for (int round = 0; round < 60; ++round) {
        bool changed = false;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (!maskRef(g, dunes, x, y)) continue;
                const bool n = like(x, y - 1), s = like(x, y + 1), w = like(x - 1, y), e = like(x + 1, y);
                if (((!n && !s) || (!w && !e)) && !lockedIn(x, y)) {
                    maskRef(g, dunes, x, y) = 0;
                    changed = true;
                } else if (n && s && w && e) {
                    static constexpr int dg[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
                    int miss = 0;
                    for (const auto& d : dg) miss += like(x + d[0], y + d[1]) ? 0 : 1;
                    if (miss >= 2)
                        for (const auto& d : dg) {
                            const int cx = x + d[0], cy = y + d[1];
                            if (!like(cx, cy) && g.inside(cx, cy) && !lockedOut(cx, cy)) {
                                maskRef(g, dunes, cx, cy) = 1;
                                changed = true;
                            }
                        }
                }
            }
        // a slot one cell wide between two parts of the mask: fill it
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (maskRef(g, dunes, x, y) || lockedOut(x, y)) continue;
                if ((x > 0 && x < g.w - 1 && like(x - 1, y) && like(x + 1, y)) ||
                    (y > 0 && y < g.h - 1 && like(x, y - 1) && like(x, y + 1))) {
                    maskRef(g, dunes, x, y) = 1;
                    changed = true;
                }
            }
        // a checkerboard 2 x 2: fill one of the two open cells, or open one of the two filled ones
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const bool a = like(x, y), b = like(x + 1, y), c = like(x, y + 1), d = like(x + 1, y + 1);
                int fill[2][2];
                bool any = false;
                if (a && d && !b && !c) {
                    fill[0][0] = x + 1, fill[0][1] = y, fill[1][0] = x, fill[1][1] = y + 1;
                    any = true;
                } else if (b && c && !a && !d) {
                    fill[0][0] = x, fill[0][1] = y, fill[1][0] = x + 1, fill[1][1] = y + 1;
                    any = true;
                }
                if (!any) continue;
                bool done = false;
                for (auto& f : fill)
                    if (!lockedOut(f[0], f[1])) {
                        maskRef(g, dunes, f[0], f[1]) = 1;
                        changed = done = true;
                        break;
                    }
                if (!done) {
                    const int q[4][2] = {{x, y}, {x + 1, y}, {x, y + 1}, {x + 1, y + 1}};
                    for (const auto& c2 : q)
                        if (maskRef(g, dunes, c2[0], c2[1]) && !lockedIn(c2[0], c2[1])) {
                            maskRef(g, dunes, c2[0], c2[1]) = 0;
                            changed = true;
                            break;
                        }
                }
            }
        if (dunes) {
            // two inner corners side by side: the dune borders have no such join; fill the notches
            auto inner = [&](int x, int y) {
                return maskRef(g, dunes, x, y) && like(x, y - 1) && like(x, y + 1) && like(x - 1, y) && like(x + 1, y);
            };
            for (int y = std::max(y0, 1); y <= std::min(y1, g.h - 2); ++y)
                for (int x = std::max(x0, 1); x <= std::min(x1, g.w - 3); ++x)
                    if (inner(x, y) && inner(x + 1, y))
                        for (int dy : {-1, 1})
                            if (!like(x - 1, y + dy) && !like(x + 2, y + dy)) {
                                maskRef(g, dunes, x - 1, y + dy) = maskRef(g, dunes, x + 2, y + dy) = 1;
                                changed = true;
                            }
            for (int y = std::max(y0, 1); y <= std::min(y1, g.h - 3); ++y)
                for (int x = std::max(x0, 1); x <= std::min(x1, g.w - 2); ++x)
                    if (inner(x, y) && inner(x, y + 1))
                        for (int dx : {-1, 1})
                            if (!like(x + dx, y - 1) && !like(x + dx, y + 2)) {
                                maskRef(g, dunes, x + dx, y - 1) = maskRef(g, dunes, x + dx, y + 2) = 1;
                                changed = true;
                            }
        }
        if (!changed) return;
    }
    // Still irregular after the cap: remove what has no tile (removing only shrinks the mask, so this ends).
    for (int pass = 0; pass < 8; ++pass) {
        bool any = false;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (maskRef(g, dunes, x, y) && !g.lockIn[g.at(x, y)] && edgeKey(g, dunes, x, y) == '?') {
                    maskRef(g, dunes, x, y) = 0;
                    any = true;
                }
        if (!any) return;
    }
}

char edgeKey(const Grid& g, bool dunes, int x, int y) {
    auto like = [&](int a, int b) { return maskAt(g, dunes, a, b); };
    const int n = !like(x, y - 1), s = !like(x, y + 1), w = !like(x - 1, y), e = !like(x + 1, y);
    if (n || s || w || e) {
        const int code = n << 3 | s << 2 | w << 1 | e;
        switch (code) {
            case 8: return '3';
            case 4: return 'C';
            case 2: return 'E';
            case 1: return 'D';
            case 10: return '1';
            case 9: return '5';
            case 6: return 'Z';
            case 5: return 'B';
            default: return '?';
        }
    }
    static constexpr char keys[4] = {'F', 'S', 'R', 'W'};
    static constexpr int dg[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    char k = 0;
    int miss = 0;
    for (int i = 0; i < 4; ++i)
        if (!like(x + dg[i][0], y + dg[i][1])) {
            ++miss;
            if (!k) k = keys[i];
        }
    if (miss == 0) return 0;
    return miss == 1 ? k : '?';
}

namespace {

std::uint16_t borderTile(const TilesetDescription& d, int group, char key, std::uint64_t h) {
    const auto& ps = d.borders(group, key);
    if (ps.empty()) return 0;
    unsigned total = 0;
    for (const Piece* p : ps) total += unsigned(std::max(1, p->weight));
    unsigned r = unsigned(h % total);
    for (const Piece* p : ps) {
        const unsigned w = unsigned(std::max(1, p->weight));
        if (r < w) return p->tiles[0];
        r -= w;
    }
    return ps.back()->tiles[0];
}

}  // namespace

void assignTiles(Grid& g, const TilesetDescription& d, std::uint64_t seed, int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, g.w - 1);
    y1 = std::min(y1, g.h - 1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const std::size_t i = g.at(x, y);
            if (g.chain[i] || g.role[i] == kCliff || g.role[i] == kDecor) continue;
            const std::uint64_t h = mix(seed, sVariant, x, y);
            g.key[i] = 0;
            if (g.rock[i]) {
                const char k = edgeKey(g, false, x, y);
                if (k == 0 || k == '?') {
                    g.tile[i] = pickWeighted(d.plainRock(), d.plainRockWeights(), h);
                    g.role[i] = kRock;
                } else {
                    g.tile[i] = borderTile(d, kRockEdge, k, h);
                    g.role[i] = kRockEdge;
                    g.key[i] = std::uint8_t(k);
                }
            } else if (g.dune[i]) {
                const char k = edgeKey(g, true, x, y);
                if (k == 0 || k == '?') {
                    g.tile[i] = pickWeighted(d.plainDunes(), d.plainDuneWeights(), h);
                    g.role[i] = kDune;
                } else {
                    g.tile[i] = borderTile(d, kDuneEdge, k, h);
                    g.role[i] = kDuneEdge;
                    g.key[i] = std::uint8_t(k);
                }
            } else {
                g.tile[i] = pickWeighted(d.plainSand(), d.plainSandWeights(), h);
                g.role[i] = kSand;
            }
        }
}

int badPairsAt(const Grid& g, const TilesetDescription& d, int x, int y, std::uint16_t t) {
    int bad = 0;
    if (x > 0 && !d.okH(g.tile[g.at(x - 1, y)], t)) ++bad;
    if (x + 1 < g.w && !d.okH(t, g.tile[g.at(x + 1, y)])) ++bad;
    if (y > 0 && !d.okV(g.tile[g.at(x, y - 1)], t)) ++bad;
    if (y + 1 < g.h && !d.okV(t, g.tile[g.at(x, y + 1)])) ++bad;
    return bad;
}

void diagonals(Grid& g, const TilesetDescription& d, bool dunes, std::uint64_t seed, int x0, int y0, int x1, int y1) {
    static constexpr char cand[4][2] = {{'2', 'Q'}, {'4', 'T'}, {'X', 'A'}, {'V', 'G'}};  // the open cell at (0,0) (1,0) (0,1) (1,1)
    const int group = dunes ? kDuneEdge : kRockEdge;
    const std::uint8_t edgeRole = dunes ? kDuneEdge : kRockEdge;
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, g.w - 2);
    y1 = std::min(y1, g.h - 2);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const int q[4][2] = {{x, y}, {x + 1, y}, {x, y + 1}, {x + 1, y + 1}};
            bool skip = false;
            int out = -1, outs = 0, edges = 0;
            for (int k = 0; k < 4; ++k) {
                const std::size_t i = g.at(q[k][0], q[k][1]);
                if (g.chain[i] || g.role[i] == kCliff || g.role[i] == kDiag || g.role[i] == kDecor) skip = true;
                const bool in = dunes ? g.dune[i] : g.rock[i];
                if (!in) {
                    ++outs;
                    out = k;
                }
                if (g.role[i] == edgeRole) ++edges;
            }
            if (skip || outs != 1 || edges < 3 || g.role[g.at(q[out][0], q[out][1])] != kSand) continue;
            const std::uint64_t h = mix(seed, sTiles, x, y, dunes ? 1 : 0);
            if ((h & 3) == 0) continue;  // a quarter of the steps stay steps
            for (int t = 0; t < 2; ++t) {
                const char key = cand[out][(t + int((h >> 8) & 1)) & 1];
                const Piece* p = d.diagonal(group, key);
                if (!p) continue;
                std::uint16_t old[4];
                int before = 0;
                for (int k = 0; k < 4; ++k) before += badPairsAt(g, d, q[k][0], q[k][1], g.tile[g.at(q[k][0], q[k][1])]);
                for (int k = 0; k < 4; ++k) {
                    old[k] = g.tile[g.at(q[k][0], q[k][1])];
                    g.tile[g.at(q[k][0], q[k][1])] = p->tile(k & 1, k >> 1);
                }
                int after = 0;
                for (int k = 0; k < 4; ++k) after += badPairsAt(g, d, q[k][0], q[k][1], g.tile[g.at(q[k][0], q[k][1])]);
                if (after == 0 || (before > 0 && after < before)) {
                    for (const auto& c : q) g.role[g.at(c[0], c[1])] = kDiag;
                    break;
                }
                for (int k = 0; k < 4; ++k) g.tile[g.at(q[k][0], q[k][1])] = old[k];
            }
        }
}

namespace {

std::vector<std::uint16_t> alternatives(const Grid& g, const TilesetDescription& d, std::size_t i) {
    std::vector<std::uint16_t> out;
    switch (g.role[i]) {
        case kSand: out.assign(d.plainSand().begin(), d.plainSand().end()); break;
        case kRock: out.assign(d.plainRock().begin(), d.plainRock().end()); break;
        case kDune: out.assign(d.plainDunes().begin(), d.plainDunes().end()); break;
        case kRockEdge:
        case kDuneEdge:
            for (const Piece* p : d.borders(g.role[i] == kRockEdge ? kRockEdge : kDuneEdge, char(g.key[i]))) out.push_back(p->tiles[0]);
            break;
        default: break;
    }
    return out;
}

}  // namespace

int repairJoins(Grid& g, const TilesetDescription& d, std::uint64_t seed, int x0, int y0, int x1, int y1) {
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, g.w - 1);
    y1 = std::min(y1, g.h - 1);
    int left = 0;
    for (int round = 0; round < 8; ++round) {
        left = 0;
        bool changed = false;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const std::size_t i = g.at(x, y);
                int cur = badPairsAt(g, d, x, y, g.tile[i]);
                if (!cur) continue;
                std::vector<std::uint16_t> alts = alternatives(g, d, i);
                if (alts.empty()) {
                    left += cur;
                    continue;
                }
                const std::size_t n = alts.size(), start = std::size_t(mix(seed, sVariant, x, y, round + 1) % n);
                for (std::size_t k = 0; k < n && cur; ++k) {
                    const std::uint16_t t = alts[(start + k) % n];
                    const int b = badPairsAt(g, d, x, y, t);
                    if (b < cur) {
                        g.tile[i] = t;
                        cur = b;
                        changed = true;
                    }
                }
                left += cur;
            }
        if (!changed || !left) break;
    }
    return left;
}

}  // namespace detail

// ---- the editor's calls

namespace {

struct TargetGrid {
    detail::Grid g;
};

}  // namespace

Ground groundOf(const TilesetDescription& d, std::uint16_t t, bool* fixed) {
    if (fixed) *fixed = false;
    if (d.isPlainSand(t)) return Ground::Sand;
    if (d.isPlainRock(t)) return Ground::Rock;
    if (d.isPlainDune(t)) return Ground::Dunes;
    const int grp = d.pieceGroupOf(t);
    if (grp == kRockEdge) return Ground::Rock;
    if (grp == kDuneEdge) return Ground::Dunes;
    if (fixed) *fixed = true;
    return grp == kRockCliff ? Ground::Rock : Ground::Sand;
}

void paintClass(ComposeTarget& t, const TilesetDescription& d, std::span<const CellPos> cells, Ground gr, std::uint32_t seed) {
    for (const CellPos& c : cells) {
        if (c.x < 0 || c.y < 0 || c.x >= t.width() || c.y >= t.height() || t.locked(c.x, c.y)) continue;
        const std::uint64_t h = mix(seed, sVariant, c.x, c.y);
        std::uint16_t tile = 0;
        switch (gr) {
            case Ground::Sand: tile = detail::pickWeighted(d.plainSand(), d.plainSandWeights(), h); break;
            case Ground::Rock: tile = detail::pickWeighted(d.plainRock(), d.plainRockWeights(), h); break;
            case Ground::Dunes: tile = detail::pickWeighted(d.plainDunes(), d.plainDuneWeights(), h); break;
        }
        t.setTile(c.x, c.y, tile);
    }
}

ComposeResult recomposeBorders(ComposeTarget& t, const TilesetDescription& d, int x0, int y0, int x1, int y1, bool regular,
                               std::uint32_t seed) {
    ComposeResult res;
    const int W = t.width(), H = t.height();
    // A working grid over the rectangle plus a margin of two cells (classes read from the tiles).
    const int bx0 = std::max(0, x0 - 2), by0 = std::max(0, y0 - 2), bx1 = std::min(W - 1, x1 + 2), by1 = std::min(H - 1, y1 + 2);
    if (bx1 < bx0 || by1 < by0) return res;
    detail::Grid g;
    g.init(bx1 - bx0 + 1, by1 - by0 + 1);
    for (int y = by0; y <= by1; ++y)
        for (int x = bx0; x <= bx1; ++x) {
            const std::size_t i = g.at(x - bx0, y - by0);
            bool fixed = false;
            const std::uint16_t tile = t.tile(x, y);
            const Ground gr = groundOf(d, tile, &fixed);
            g.tile[i] = tile;
            if (fixed) {
                const int grp = d.pieceGroupOf(tile);
                g.chain[i] = std::uint8_t(grp == kRockCliff || grp == kSandCliff ? grp : 0);
                g.role[i] = grp == kRockCliff || grp == kSandCliff ? detail::kCliff : detail::kDecor;
                g.lockOut[i] = g.lockIn[i] = 1;
                if (gr == Ground::Rock && !g.chain[i]) g.rock[i] = 1;
                continue;
            }
            g.rock[i] = gr == Ground::Rock;
            g.dune[i] = gr == Ground::Dunes;
            const bool inRect = x >= x0 && x <= x1 && y >= y0 && y <= y1;
            if (!inRect || t.locked(x, y)) g.lockOut[i] = g.lockIn[i] = 1;
        }
    if (regular) {
        detail::regularize(g, false, 0, 0, g.w - 1, g.h - 1);
        detail::regularize(g, true, 0, 0, g.w - 1, g.h - 1);
    }
    // Tiles only inside the rectangle and one cell around it.
    const int ix0 = std::max(bx0, x0 - 1) - bx0, iy0 = std::max(by0, y0 - 1) - by0;
    const int ix1 = std::min(bx1, x1 + 1) - bx0, iy1 = std::min(by1, y1 + 1) - by0;
    std::vector<std::uint16_t> before(g.tile);
    for (int y = iy0; y <= iy1; ++y)
        for (int x = ix0; x <= ix1; ++x) {
            const std::size_t i = g.at(x, y);
            if (g.role[i] == detail::kCliff || g.role[i] == detail::kDecor || t.locked(x + bx0, y + by0)) continue;
            const char k = g.rock[i] ? detail::edgeKey(g, false, x, y) : g.dune[i] ? detail::edgeKey(g, true, x, y) : 0;
            if (k == '?') res.noPiece.push_back({x + bx0, y + by0});
            // keep a plain tile that already has the right class
            const std::uint16_t old = g.tile[i];
            const bool plainOk = k == 0 && ((g.rock[i] && d.isPlainRock(old)) || (g.dune[i] && d.isPlainDune(old)) ||
                                            (!g.rock[i] && !g.dune[i] && d.isPlainSand(old)));
            if (plainOk) continue;
            detail::assignTiles(g, d, seed, x, y, x, y);
        }
    for (int y = iy0; y <= iy1; ++y)
        for (int x = ix0; x <= ix1; ++x) {
            const std::size_t i = g.at(x, y);
            if (g.tile[i] != before[i]) {
                t.setTile(x + bx0, y + by0, g.tile[i]);
                ++res.changed;
            }
        }
    return res;
}

}  // namespace d2k::mapgen
