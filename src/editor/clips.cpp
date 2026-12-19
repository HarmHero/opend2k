#include "editor/clips.hpp"

#include <algorithm>
#include <cstring>

namespace d2k::editor {

namespace {
constexpr char kMagic[8] = {'D', '2', 'K', 'S', 'T', 'A', 'M', 'P'};
constexpr std::uint16_t kVersion = 1;
constexpr int kMaxStampSide = 1024;

struct Out {
    std::vector<std::uint8_t> b;
    void u8(std::uint32_t v) { b.push_back(std::uint8_t(v)); }
    void u16(std::uint32_t v) { u8(v), u8(v >> 8); }
    void u32(std::uint32_t v) { u16(v), u16(v >> 16); }
    void str(const std::string& s) {
        u16(std::uint32_t(std::min<std::size_t>(s.size(), 0xffff)));
        b.insert(b.end(), s.begin(), s.begin() + std::ptrdiff_t(std::min<std::size_t>(s.size(), 0xffff)));
    }
};
struct In {
    const std::vector<std::uint8_t>& b;
    std::size_t at = 0;
    bool ok = true;
    std::uint32_t u8() {
        if (at >= b.size()) return ok = false, 0;
        return b[at++];
    }
    std::uint32_t u16() { return u8() | u8() << 8; }
    std::uint32_t u32() { return u16() | u16() << 16; }
    std::string str() {
        const std::size_t n = u16();
        if (!ok || at + n > b.size()) return ok = false, std::string();
        std::string s(b.begin() + std::ptrdiff_t(at), b.begin() + std::ptrdiff_t(at + n));
        at += n;
        return s;
    }
};

MapObject turnedObject(const MapObject& o, int newX, int newY) {
    MapObject m = o;
    m.x = newX, m.y = newY;
    m.facing = std::uint8_t((o.facing + 2) & 7);  // facings 0..7 clockwise from north
    m.id = 0, m.rawSpecial = 0;
    return m;
}
}  // namespace

std::vector<std::uint8_t> encodeStamp(const Clip& c) {
    Out o;
    o.b.insert(o.b.end(), std::begin(kMagic), std::end(kMagic));
    o.u16(kVersion);
    o.str(c.name);
    o.str(c.f.tileset);
    o.u16(std::uint32_t(c.f.w));
    o.u16(std::uint32_t(c.f.h));
    o.u8(c.f.byClass ? 1 : 0);
    for (std::size_t i = 0; i < c.f.cells.size(); ++i) {
        o.u16(c.f.cells[i].tile);
        o.u8(c.f.cells[i].spice);
        o.u8(i < c.f.mask.size() ? c.f.mask[i] : 1);
    }
    o.u32(std::uint32_t(c.f.objects.size()));
    for (const MapObject& m : c.f.objects) {
        o.u16(std::uint32_t(m.x)), o.u16(std::uint32_t(m.y));
        o.u8(std::uint32_t(m.kind)), o.u8(m.owner.kind), o.u8(m.owner.index);
        o.u16(m.type), o.u8(m.facing), o.u16(m.flags), o.u16(m.rawSpecial);
    }
    return o.b;
}

std::optional<Clip> decodeStamp(const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 10 || std::memcmp(bytes.data(), kMagic, 8) != 0) return std::nullopt;
    In in{bytes, 8};
    if (in.u16() != kVersion) return std::nullopt;
    Clip c;
    c.stamp = true;
    c.name = in.str();
    c.f.tileset = in.str();
    c.f.w = int(in.u16());
    c.f.h = int(in.u16());
    c.f.byClass = in.u8() != 0;
    if (!in.ok || c.f.w <= 0 || c.f.h <= 0 || c.f.w > kMaxStampSide || c.f.h > kMaxStampSide) return std::nullopt;
    const std::size_t n = std::size_t(c.f.w) * std::size_t(c.f.h);
    if (bytes.size() - in.at < n * 4) return std::nullopt;  // size first, then allocate
    c.f.cells.resize(n);
    c.f.mask.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        c.f.cells[i].tile = std::uint16_t(in.u16());
        c.f.cells[i].spice = std::uint8_t(std::min<std::uint32_t>(in.u8(), 2));
        c.f.mask[i] = in.u8() ? 1 : 0;
    }
    const std::uint32_t objects = in.u32();
    if (!in.ok || objects > n * 4 || bytes.size() - in.at < std::size_t(objects) * 14) return std::nullopt;
    for (std::uint32_t i = 0; i < objects; ++i) {
        MapObject m;
        m.x = int(in.u16()), m.y = int(in.u16());
        const std::uint32_t kind = in.u8();
        m.kind = ObjectKind(std::min<std::uint32_t>(kind, std::uint32_t(ObjectKind::Opaque)));
        m.owner.kind = Owner::Kind(std::min<std::uint32_t>(in.u8(), 2));
        m.owner.index = std::uint8_t(in.u8() & 7);
        m.type = std::uint16_t(in.u16());
        m.facing = std::uint8_t(in.u8() & 7);
        m.flags = std::uint16_t(in.u16());
        m.rawSpecial = std::uint16_t(in.u16());
        if (m.x < c.f.w && m.y < c.f.h) c.f.objects.push_back(m);
    }
    if (!in.ok) return std::nullopt;
    return c;
}

Fragment turnFragment(const Fragment& f, FootprintFn fp, const void* ctx) {
    Fragment t;
    t.w = f.h, t.h = f.w;
    t.tileset = f.tileset;
    t.byClass = true;
    t.cells.resize(f.cells.size());
    t.mask.resize(f.mask.size());
    // (x, y) -> (h - 1 - y, x)
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const std::size_t from = std::size_t(y * f.w + x), to = std::size_t(x * t.w + (f.h - 1 - y));
            t.cells[to] = f.cells[from];
            t.mask[to] = f.mask[from];
        }
    for (const MapObject& o : f.objects) {
        const auto [w, h] = fp ? fp(ctx, o) : std::pair<int, int>{1, 1};
        // The footprint's corners turn; the new anchor is the top-left of the turned rectangle.
        const int nx = f.h - 1 - (o.y + h - 1), ny = o.x;
        (void)w;
        t.objects.push_back(turnedObject(o, std::max(0, nx), ny));
    }
    return t;
}

Fragment mirrorFragment(const Fragment& f, FootprintFn fp, const void* ctx) {
    Fragment t = f;
    t.byClass = true;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const std::size_t from = std::size_t(y * f.w + x), to = std::size_t(y * f.w + (f.w - 1 - x));
            t.cells[to] = f.cells[from];
            t.mask[to] = f.mask[from];
        }
    t.objects.clear();
    for (const MapObject& o : f.objects) {
        const auto [w, h] = fp ? fp(ctx, o) : std::pair<int, int>{1, 1};
        (void)h;
        MapObject m = o;
        m.x = std::max(0, f.w - 1 - (o.x + w - 1));
        m.facing = std::uint8_t((8 - o.facing) & 7);
        m.id = 0, m.rawSpecial = 0;
        t.objects.push_back(m);
    }
    return t;
}

MapDocument resizedDocument(const MapDocument& d, int width, int height, int anchor, CellData fill, int* dropped) {
    anchor = std::clamp(anchor, 0, 8);
    const int col = anchor % 3, row = anchor / 3;
    const int dx = col == 0 ? 0 : col == 1 ? (width - d.width()) / 2 : width - d.width();
    const int dy = row == 0 ? 0 : row == 1 ? (height - d.height()) / 2 : height - d.height();
    MapDocument out = d;
    MapDocument::Writer w{out};
    w.resize(width, height, fill);  // (clears the objects)
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x)
            if (out.inside(x + dx, y + dy)) w.setCell(x + dx, y + dy, d.cell(x, y));
    int lost = 0;
    for (MapObject o : d.objects()) {
        o.x += dx, o.y += dy;
        if (out.inside(o.x, o.y)) w.insert(o);
        else ++lost;
    }
    w.touchTerrain();
    w.touchObjects();
    if (dropped) *dropped = lost;
    return out;
}

}  // namespace d2k::editor
