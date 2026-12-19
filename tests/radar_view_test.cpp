// Camera, markers and input must agree even if the image is coarser than the world.
#include "render/radar_view.hpp"
#include "platform/start_positions.hpp"

#include <cmath>
#include <cstdio>

using namespace d2k::render::radar;
static int errors;
#define CHECK(test)                                                                                                                          \
    do {                                                                                                                                     \
        if (!(test)) {                                                                                                                       \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                                                                  \
            ++errors;                                                                                                                        \
        }                                                                                                                                    \
    } while (false)

static bool close(double a, double b) { return std::abs(a - b) < .00001; }

int main() {
    // On a very narrow phone map, a greedy first fit could put start 8
    // above start 5 with a leader crossing half the panel.
    {
        const std::vector<std::array<int, 2>> points{{112, 67}, {11, 97}, {61, 155}, {104, 446}, {20, 514}, {73, 737}, {15, 834}, {117, 882}};
        const auto pins = d2k::platform::startMarkers(points, 129, 970, 32, 240, 46, 113, 0);
        CHECK(pins.size() == 8);
        for (const auto& a : pins) {
            CHECK(std::abs(a.y - a.flagY) <= 61);
            for (const auto& b : pins)
                if (a.x == b.x && a.flagY < b.flagY) CHECK(a.y < b.y);
        }
    }
    // A tall or wide map has room for touch labels beside it. Keep the
    // anchors on the exact cell centres and the entire hit area in the panel.
    for (bool tall : {false, true}) {
        const int W = tall ? 55 : 1024, H = tall ? 1024 : 55;
        const float w = W * .5f, h = H * .5f, mx = (512 - w) / 2, my = (512 - h) / 2;
        std::vector<std::array<int, 2>> points;
        for (int i = 0; i < 8; ++i) {
            const int a = i % 2 ? 52 : 1, b = 120 * i + 30;
            points.push_back({tall ? a : b, tall ? b : a});
        }
        const auto pins = d2k::platform::startMarkers(points, W, H, w, h, 65, mx, my);
        CHECK(pins.size() == points.size());
        for (int i = 0; i < int(pins.size()); ++i) {
            const auto& p = pins[i];
            CHECK(p.radius >= 32);
            CHECK(p.x - p.radius >= -mx && p.x + p.radius <= w + mx);
            CHECK(p.y - p.radius >= -my && p.y + p.radius <= h + my);
            CHECK(p.x + p.radius <= 0 || p.y + p.radius <= 0 || p.x - p.radius >= w || p.y - p.radius >= h);
            CHECK(std::abs(p.flagX - (points[i][0] + .5f) * .5f) < .001f);
            CHECK(std::abs(p.flagY - (points[i][1] + .5f) * .5f) < .001f);
            for (int j = 0; j < i; ++j)
                CHECK(std::max(std::abs(p.x - pins[j].x), std::abs(p.y - pins[j].y)) + .001f >= 2 * p.radius);
        }
    }
    CHECK(!largeMap(128, 128));
    CHECK(largeMap(129, 90) && largeMap(64, 129));
    CHECK(!largeMap(0, 200));
    for (const int cells : {129, 255, 256, 1024, 4096, 16000}) {
        for (const int shortSide : {53, 128, cells - 1, cells}) {
            for (const bool horizontal : {true, false}) {
                int w = horizontal ? cells : shortSide, h = horizontal ? shortSide : cells;
                auto win = windowAt(w, h, 0, 0);
                CHECK(win.x == (w >= 128 ? 0 : -(128 - w) / 2));
                CHECK(win.y == (h >= 128 ? 0 : -(128 - h) / 2));
                win = windowAt(w, h, w - 1, h - 1);
                CHECK(win.contains(w - 1, h - 1));
                CHECK(win.x == (w >= 128 ? w - 128 : -(128 - w) / 2));
                CHECK(win.y == (h >= 128 ? h - 128 : -(128 - h) / 2));
                CHECK(!win.contains(w, h - 1) && !win.contains(w - 1, h));
                CHECK(!win.contains(-1, 0) && !win.contains(0, -1));
                CHECK(!win.contains(win.x + 128, win.y + 56));
                View view;
                view.reset(w, h);
                view.place({41.25, 85.5, 160.75, 193});
                CHECK(view.following() && close(view.zoom(), 1));
                CHECK(view.destination().w <= 160.7501 && view.destination().h <= 193.0001);
                CHECK(!view.contains(41, 85.5));
                auto pt = view.project(w * .5, h * .5);
                CHECK(close(pt.x, 121.625) && close(pt.y, 182));
                for (int i = 0; i < 50; ++i) {
                    const double x = (w - .01) * i / 49, y = (h - .01) * (49 - i) / 49;
                    const auto p = view.project(x, y);
                    CHECK(view.contains(p.x, p.y));
                    const auto c = view.tileAt(p.x, p.y);
                    CHECK(close(x, c.x) && close(y, c.y));
                }
                CHECK(!view.contains(view.destination().x + view.destination().w, pt.y));
                view.zoomAt(2, pt.x, pt.y);
                CHECK(close(view.zoom(), 2));
                CHECK(close(view.tileAt(pt.x, pt.y).x, w / 2.0));
                view.pan(-1e8, 1e8);
                const auto edge = view.source();
                CHECK(!view.following() && close(edge.x + edge.w, w) && close(edge.y, 0));
                view.follow(0, h);
                CHECK(view.following() && close(view.source().x, 0));
                CHECK(close(view.source().y + view.source().h, h));
                view.pan(8000, -7000);
                CHECK(!view.following());
                view.track(w, 0);
                CHECK(close(view.source().x, 0));
                view.fit();
                CHECK(view.following() && close(view.zoom(), 1));
                view.zoomAt(5000, pt.x, pt.y);
                CHECK(view.zoom() <= std::max(w, h) / 32.0 + .0001);
                view.fit();
                auto q = view.project(w * .5, h * .5);
                view.zoomAt(2, q.x, q.y);
                const auto src = view.texels(cells > 4096 ? 16 : cells > 1024 ? 4 : 1);
                CHECK(src.w > 0 && src.h > 0 && src.w <= 1024 && src.h <= 1024);
            }
        }
    }
    // A zoomed radar distinguishes a click from a pan on release. The
    // initial motion counts even when it arrives with the release event.
    View wide;
    wide.reset(1024, 192);
    wide.place({20, 40, 206, 206});
    Pointer drag;
    CHECK(!drag.start(wide, 121, 142, 4));
    wide.zoomAt(4, 121, 142);
    CHECK(!drag.start(wide, 121, 41, 4));
    CHECK(drag.start(wide, 121, 142, 4));
    drag.move(wide, 122, 144);
    CHECK(drag.finish(wide, 123, 142));
    CHECK(!drag.held() && !drag.finish(wide, 123, 142));
    const auto left = wide.source().x;
    CHECK(drag.start(wide, 121, 142, 4));
    drag.move(wide, 125, 141);
    CHECK(!drag.finish(wide, 137, 142));
    CHECK(close(wide.source().x, left - 16 / wide.scale()));
    CHECK(drag.start(wide, 121, 142, 4));
    CHECK(!drag.finish(wide, 121, 165));
    CHECK(!wide.following());
    // The controller can select the last tile, even where panning stops.
    Aim aim;
    aim.begin(wide);
    aim.move(wide, 1, 1, 10);
    auto dest = wide.project(aim.tile.x, aim.tile.y);
    CHECK(wide.contains(dest.x, dest.y));
    CHECK(int(aim.tile.x) == 1023 && int(aim.tile.y) == 191);
    aim.move(wide, -1, -1, 10);
    CHECK(int(aim.tile.x) == 0 && int(aim.tile.y) == 0);
    wide.fit();
    aim.begin(wide);
    aim.move(wide, 1, -1, 3);
    CHECK(int(aim.tile.x) == 1023 && int(aim.tile.y) == 0);
    aim.begin(wide);
    CHECK(close(aim.tile.x, 512.) && close(aim.tile.y, 96.));
    View v;
    v.reset(16000, 16000);
    v.place({27, 36, 250, 250});
    const auto at = v.tileAt(152.5, 213.5);
    v.zoomAt(16, 152.5, 213.5);
    CHECK(close(v.tileAt(152.5, 213.5).x, at.x) && close(v.tileAt(152.5, 213.5).y, at.y));
    const auto prev = v.source();
    v.place({13, 15, 200, 200});
    CHECK(close(prev.x, v.source().x) && close(prev.y, v.source().y));
    v.zoomAt(.0001, 47, 51);
    CHECK(close(v.zoom(), 1) && v.following());
    v.zoomAt(NAN, 47, 51);
    CHECK(close(v.zoom(), 1));
    v.pan(NAN, 100);
    CHECK(close(v.source().x, 0));
    v.reset(0, 0);
    CHECK(!v.contains(12, 30));
    std::printf("Radar projection checks: %d failures\n", errors);
    return errors ? 1 : 0;
}
