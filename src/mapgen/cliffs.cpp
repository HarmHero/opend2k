#include "mapgen/cliffs.hpp"

#include "mapgen/hash.hpp"

#include <algorithm>
#include <map>
#include <tuple>

namespace d2k::mapgen::detail {

namespace {

constexpr int kL = 1, kT = 2, kR = 4, kB = 8;

// The edge of piece a that piece b at offset (dx, dy) touches, or 0.
int edgeOf(const Piece& a, int dx, int dy, const Piece& b) {
    if (dx >= a.w) return (dy < a.h && dy + b.h > 0) ? kR : 0;
    if (dx + b.w <= 0) return (dy < a.h && dy + b.h > 0) ? kL : 0;
    if (dy >= a.h) return (dx < a.w && dx + b.w > 0) ? kB : 0;
    if (dy + b.h <= 0) return (dx < a.w && dx + b.w > 0) ? kT : 0;
    return 0;
}

int borderEdges(const Grid& g, const Piece& p, int x, int y) {
    int e = 0;
    if (x == 0) e |= kL;
    if (y == 0) e |= kT;
    if (x + p.w == g.w) e |= kR;
    if (y + p.h == g.h) e |= kB;
    return e;
}

// tile_rules.py sorts edges by letter (B, L, R, T): the first of those present.
int firstEdge(int set) {
    for (int e : {kB, kL, kR, kT})
        if (set & e) return e;
    return 0;
}

struct Node {
    std::int64_t score;   // 1/64 units
    std::uint64_t tie;
    const Piece* p;
    int x, y, inEdge, idx;
    std::int64_t devs;    // 1/64 cell
    int pens, parent;
};

}  // namespace

std::vector<PlacedPiece> routeCliff(const Grid& g, const TilesetDescription& d, int group, const std::vector<P256>& pts, bool openStart,
                                    bool openEnd, const SdFn& sd, std::uint64_t seed) {
    std::vector<PlacedPiece> out;
    if (pts.size() < 2) return out;
    // Samples every half cell along the line.
    std::vector<P256> s;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const std::int64_t dx = pts[i + 1].x - pts[i].x, dy = pts[i + 1].y - pts[i].y;
        const int k = std::max<int>(1, int(isqrt64(dx * dx + dy * dy) / 128));
        for (int j = 0; j < k; ++j) s.push_back({std::int32_t(pts[i].x + dx * j / k), std::int32_t(pts[i].y + dy * j / k)});
    }
    s.push_back(pts.back());
    const int n = int(s.size());
    std::vector<const Piece*> starts;
    for (const Piece& p : d.pieces())
        if (p.group == group && p.weight >= 2 && !p.next.empty() && !p.joint) starts.push_back(&p);
    auto isEnd = [&](const Piece& p) { return p.group == group && p.end && !p.joint; };

    auto nearest = [&](std::int64_t cx, std::int64_t cy, int i0, int& bi) {
        std::int64_t best = INT64_MAX;
        bi = i0;
        for (int i = std::max(0, i0 - 2); i < std::min(n, i0 + 18); ++i) {
            const std::int64_t dx = cx - s[std::size_t(i)].x, dy = cy - s[std::size_t(i)].y, d2 = dx * dx + dy * dy;
            if (d2 < best) {
                best = d2;
                bi = i;
            }
        }
        return isqrt64(best) / 4;  // 1/64 cell
    };
    auto penalty = [&](const Piece& p, int x, int y) {
        int pen = 0;
        for (const Piece::Around& a : p.around) {
            const int cx = x + a.dx, cy = y + a.dy;
            if (!g.inside(cx, cy)) continue;
            if (g.chain[g.at(cx, cy)]) pen += 3;
            if (sd) {
                const int v = sd(cx * 256 + 128, cy * 256 + 128);
                if ((a.c == 'R' && v < 102) || (a.c == 'S' && v > 486)) pen += 1;
            }
        }
        return pen;
    };
    std::vector<Node> arena;
    arena.reserve(4096);
    auto freeAt = [&](const Piece& p, int x, int y, int parent) {
        if (x < 0 || y < 0 || x + p.w > g.w || y + p.h > g.h) return false;
        for (int j = 0; j < p.h; ++j)
            for (int i = 0; i < p.w; ++i) {
                const std::size_t c = g.at(x + i, y + j);
                if (g.chain[c] || g.halo[c]) return false;
            }
        // the chain's own earlier pieces (only those near enough to overlap)
        for (int k = parent, depth = 0; k >= 0 && depth < 24; k = arena[std::size_t(k)].parent, ++depth) {
            const Node& a = arena[std::size_t(k)];
            if (a.x < x + p.w && x < a.x + a.p->w && a.y < y + p.h && y < a.y + a.p->h) return false;
        }
        return true;
    };

    std::vector<int> beam;
    const int sx = s[0].x >> 8, sy = s[0].y >> 8;
    for (const Piece* p : starts) {
        if (isEnd(*p) == openStart) continue;
        for (int y = sy - 3; y < sy + 3; ++y)
            for (int x = sx - 3; x < sx + 3; ++x) {
                if (!freeAt(*p, x, y, -1)) continue;
                int idx = 0;
                const std::int64_t dev = nearest(std::int64_t(x) * 256 + p->w * 128, std::int64_t(y) * 256 + p->h * 128, 0, idx);
                if (dev > 109 || idx > 4) continue;  // 1.7 cells
                int first = 0;
                if (openStart) {
                    const int off = borderEdges(g, *p, x, y) & p->ports;
                    if (!off) continue;
                    first = firstEdge(off);
                }
                const int pen = penalty(*p, x, y);
                arena.push_back({std::int64_t(idx) * 64 - 2 * dev - 384 * pen, mix(seed, sCliff, p->index, x, y), p, x, y, first, idx, dev,
                                 pen, -1});
                beam.push_back(int(arena.size()) - 1);
            }
    }
    std::vector<int> done;
    constexpr std::size_t kBeam = 64;
    for (int step = 0; step < n + 4 && !beam.empty(); ++step) {
        std::sort(beam.begin(), beam.end(), [&](int a, int b) {
            const Node &A = arena[std::size_t(a)], &B = arena[std::size_t(b)];
            if (A.score != B.score) return A.score > B.score;
            if (A.tie != B.tie) return A.tie < B.tie;
            return a < b;
        });
        if (beam.size() > kBeam) beam.resize(kBeam);
        std::map<std::tuple<int, int, int>, int> nxt;
        for (int ni : beam) {
            const Node node = arena[std::size_t(ni)];
            const Piece& p = *node.p;
            for (const Piece::Next& link : p.next) {
                if (link.edge == node.inEdge || link.weight < 1) continue;
                const Piece& q = d.pieces()[std::size_t(link.to)];
                if (q.joint || q.weight < 2 || q.group != group) continue;
                const bool qEnd = isEnd(q);
                if (qEnd && (openEnd || node.idx < n - 1 - 10)) continue;
                const int qx = node.x + link.dx, qy = node.y + link.dy;
                if (!freeAt(q, qx, qy, ni)) continue;
                int idx2 = 0;
                const std::int64_t dev = nearest(std::int64_t(qx) * 256 + q.w * 128, std::int64_t(qy) * 256 + q.h * 128, node.idx, idx2);
                if (dev > 154 || idx2 < node.idx) continue;  // 2.4 cells
                const int pen = node.pens + penalty(q, qx, qy);
                const std::int64_t sc = std::int64_t(idx2) * 64 - 2 * dev - 384 * pen - 13 * (step + 1) + 8 * link.weight;
                const int in2 = edgeOf(q, -link.dx, -link.dy, p);
                arena.push_back({sc, mix(seed, sCliff, q.index * 4096 + qx, qy, step), &q, qx, qy, in2, idx2, node.devs + dev, pen, ni});
                const int id = int(arena.size()) - 1;
                const auto key = std::make_tuple(q.index, qx, qy);
                auto it = nxt.find(key);
                if (it == nxt.end() || arena[std::size_t(it->second)].score < sc) nxt[key] = id;
                const bool atEdge = (borderEdges(g, q, qx, qy) & (q.ports & ~in2)) != 0;
                if ((qEnd && idx2 >= n - 1 - 8) || (openEnd && atEdge && idx2 >= n - 8)) done.push_back(id);
            }
        }
        beam.clear();
        for (const auto& kv : nxt)
            if (!isEnd(*arena[std::size_t(kv.second)].p)) beam.push_back(kv.second);
        if (!done.empty() && step > n / 2) break;
    }
    if (done.empty()) return out;
    int best = done[0];
    auto worse = [&](int a, int b) {  // a worse than b?
        const Node &A = arena[std::size_t(a)], &B = arena[std::size_t(b)];
        if (A.pens != B.pens) return A.pens > B.pens;
        const std::int64_t ka = A.devs * 10 - std::int64_t(A.idx) * 192, kb = B.devs * 10 - std::int64_t(B.idx) * 192;
        if (ka != kb) return ka > kb;
        return A.tie > B.tie;
    };
    for (int c : done)
        if (worse(best, c)) best = c;
    for (int k = best; k >= 0; k = arena[std::size_t(k)].parent) out.push_back({arena[std::size_t(k)].p, arena[std::size_t(k)].x, arena[std::size_t(k)].y});
    std::reverse(out.begin(), out.end());
    return out;
}

void stampChain(Grid& g, const std::vector<PlacedPiece>& chain) {
    for (const PlacedPiece& pp : chain) {
        const Piece& p = *pp.piece;
        for (int j = 0; j < p.h; ++j)
            for (int i = 0; i < p.w; ++i) {
                const std::size_t c = g.at(pp.x + i, pp.y + j);
                g.tile[c] = p.tile(i, j);
                g.role[c] = kCliff;
                g.chain[c] = std::uint8_t(p.joint ? kRockCliff : p.group);
                g.rock[c] = g.dune[c] = 0;
            }
    }
    for (const PlacedPiece& pp : chain)
        for (const Piece::Around& a : pp.piece->around) {
            const int cx = pp.x + a.dx, cy = pp.y + a.dy;
            if (!g.inside(cx, cy) || g.chain[g.at(cx, cy)]) continue;
            if (a.c == 'S' || a.c == 'R') g.halo[g.at(cx, cy)] = std::uint8_t(a.c);
        }
}

}  // namespace d2k::mapgen::detail
