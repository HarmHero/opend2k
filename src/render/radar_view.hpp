#pragma once
// The large-map radar uses tile coordinates throughout. Only the texture source
// uses texels. Keep the viewport, overlays and hit tests on the same transform.
#include <algorithm>
#include <cmath>

namespace d2k::render::radar {
inline constexpr int kClassicSpan = 128;
inline constexpr bool largeMap(int w, int h) { return w > 0 && h > 0 && (w > kClassicSpan || h > kClassicSpan); }

struct Window {
    int x = 0, y = 0, width = 0, height = 0;
    bool contains(int tx, int ty) const {
        return tx >= 0 && ty >= 0 && tx < width && ty < height && tx >= x && ty >= y && tx < x + kClassicSpan && ty < y + kClassicSpan;
    }
};
// The same centring as MapOverview::window. Negative origins pad a short axis.
inline Window windowAt(int w, int h, int cx, int cy) {
    auto axis = [](int n, int at) {
        return n < kClassicSpan ? -(kClassicSpan - n) / 2 : std::clamp(at - kClassicSpan / 2, 0, n - kClassicSpan);
    };
    return {axis(w, cx), axis(h, cy), w, h};
}

struct Point {
    double x = 0, y = 0;
};
struct Rect {
    double x = 0, y = 0, w = 0, h = 0;
};

class View {
public:
    void reset(int width, int height) {
        width_ = width;
        height_ = height;
        area_ = {};
        fit();
    }
    void place(Rect area) {
        area_ = area;
        layout();
    }
    void fit() {
        zoom_ = 1;
        follow(width_ * .5, height_ * .5);
    }
    double zoom() const { return zoom_; }
    double maxZoom() const { return std::max(1., std::max(width_, height_) / 32.); }
    bool following() const { return follow_; }
    bool ready() const { return scale_ > 0; }
    double scale() const { return scale_; }
    const Rect& source() const { return src_; }
    const Rect& destination() const { return dst_; }
    Rect texels(int cellsPerTexel) const {
        const double step = std::max(1, cellsPerTexel);
        return {src_.x / step, src_.y / step, src_.w / step, src_.h / step};
    }
    bool contains(double x, double y) const { return ready() && x >= dst_.x && x < dst_.x + dst_.w && y >= dst_.y && y < dst_.y + dst_.h; }
    Point project(double tx, double ty) const { return {dst_.x + (tx - src_.x) * scale_, dst_.y + (ty - src_.y) * scale_}; }
    Point tileAt(double sx, double sy) const {
        if (!ready()) return {};
        return {src_.x + (sx - dst_.x) / scale_, src_.y + (sy - dst_.y) / scale_};
    }
    void setFollowing(bool enabled) { follow_ = enabled; }
    // Clamp a controller cursor to tile centres at the world boundary, even
    // when the camera window cannot pan any farther.
    Point clampTile(Point p) const {
        if (width_ <= 0 || height_ <= 0) return {};
        return {std::clamp(p.x, .5, width_ - .5), std::clamp(p.y, .5, height_ - .5)};
    }
    void follow(double tx, double ty) {
        follow_ = true;
        track(tx, ty);
    }
    void track(double tx, double ty) {
        if (!follow_ || !std::isfinite(tx) || !std::isfinite(ty)) return;
        centre_ = {tx, ty};
        layout();
    }
    // A zoom at the cursor keeps that point stable. Dragging the image pans
    // independently until a click on the radar, Follow, or a full zoom-out.
    void zoomAt(double factor, double sx, double sy) {
        if (!ready() || factor <= 0 || !std::isfinite(factor) || !contains(sx, sy)) return;
        const double value = std::clamp(zoom_ * factor, 1., maxZoom());
        if (value == zoom_) return;
        if (value == 1) {
            fit();
            return;
        }
        const Point before = tileAt(sx, sy);
        zoom_ = value;
        layout();
        const Point after = tileAt(sx, sy);
        follow_ = false;
        centre_.x += before.x - after.x;
        centre_.y += before.y - after.y;
        layout();
    }
    void pan(double dx, double dy) {
        if (!ready() || zoom_ <= 1 || !std::isfinite(dx) || !std::isfinite(dy)) return;
        centre_.x -= dx / scale_;
        centre_.y -= dy / scale_;
        follow_ = false;
        layout();
    }

private:
    void layout() {
        if (width_ <= 0 || height_ <= 0 || !(area_.w > 0 && area_.h > 0)) {
            src_ = dst_ = {};
            scale_ = 0;
            return;
        }
        scale_ = std::min(area_.w / width_, area_.h / height_) * zoom_;
        src_.w = std::min(double(width_), area_.w / scale_);
        src_.h = std::min(double(height_), area_.h / scale_);
        src_.x = std::clamp(centre_.x - src_.w * .5, 0., width_ - src_.w);
        src_.y = std::clamp(centre_.y - src_.h * .5, 0., height_ - src_.h);
        centre_ = {src_.x + src_.w * .5, src_.y + src_.h * .5};
        dst_.w = src_.w * scale_;
        dst_.h = src_.h * scale_;
        dst_.x = area_.x + (area_.w - dst_.w) * .5;
        dst_.y = area_.y + (area_.h - dst_.h) * .5;
    }
    int width_ = 0, height_ = 0;
    Rect area_, src_, dst_;
    Point centre_;
    double zoom_ = 1, scale_ = 0;
    bool follow_ = true;
};

class Pointer {
public:
    bool start(const View& v, double x, double y, double slop) {
        held_ = v.zoom() > 1 && v.contains(x, y);
        moved_ = false;
        last_ = {x, y};
        slop_ = slop;
        return held_;
    }
    bool held() const { return held_; }
    void move(View& v, double x, double y) {
        if (!held_) return;
        const double dx = x - last_.x, dy = y - last_.y;
        if (!moved_ && std::hypot(dx, dy) < slop_) return;
        moved_ = true;
        last_ = {x, y};
        v.pan(dx, dy);
    }
    bool finish(View& v, double x, double y) {
        if (!held_) return false;
        move(v, x, y);
        held_ = false;
        return !moved_ && v.contains(x, y);
    }

private:
    Point last_;
    double slop_ = 0;
    bool held_ = false, moved_ = false;
};

struct Aim {
    Point tile;
    bool active = false;
    void begin(const View& view) {
        auto src = view.source();
        tile = view.clampTile({src.x + src.w * .5, src.y + src.h * .5});
        active = true;
    }
    void move(View& view, double x, double y, double dt) {
        if (!view.ready()) return;
        if (!active) begin(view);
        const auto src = view.source();
        const double delta = std::max(src.w, src.h) * dt * .64;
        tile = view.clampTile({tile.x + x * delta, tile.y + y * delta});
        // At the margins move the window along with the reticle.
        const auto margin = [](double t, double start, double size) { return std::clamp(t - start, size * .15, size * .85) + start - t; };
        view.pan(margin(tile.x, src.x, src.w) * view.scale(), margin(tile.y, src.y, src.h) * view.scale());
        view.setFollowing(false);
    }
};
}  // namespace d2k::render::radar
