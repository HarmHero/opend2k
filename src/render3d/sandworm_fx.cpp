#include "render3d/sandworm_fx.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render3d::sandworm {
namespace {
constexpr float tau = 2 * kPi;
constexpr Vec3 sand{0.95f, 0.72f, 0.43f}, chalk{1.0f, 0.84f, 0.59f}, rust{0.69f, 0.414f, 0.19f};
constexpr Vec3 wind{10.5f, 0, 3.8f};

float sat(float v) { return std::clamp(v, 0.0f, 1.0f); }
float smooth(float v) { v = sat(v); return v * v * (3 - 2 * v); }
float sq(float v) { return v * v; }
Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

// Independent seed per particle, so dropping fine grit for a distant view
// doesn't change the movement of the large clouds or the shape of the arcs.
struct Noise {
    unsigned state;
    float operator()() {
        state = state * 747796405u + 2891336453u;
        const unsigned n = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
        return float(((n >> 22u) ^ n) & 65535) / 65535;
    }
};

Vec3 flank(const Pose& p, float s, float angle, float extra) {
    const auto ring = p.section(s);
    const float r = 32 + 9 * sat(1 - (s - 12) / 57) + extra;
    return ring.p + (ring.side * std::cos(angle) + ring.crown * std::sin(angle)) * r;
}

// An irregular path locked to the moving flank, with short, fading offshoots.
// Stored as map X/Z and height just as for the travelling worm's forked discharge.
void arc(Spray& out, const Pose& pose, unsigned seed, float since, float start, float angle, float sweep) {
    if (since <= 0 || since > 0.34f) return;
    const float pulse = render::wormsign::current(since / 0.34f);
    if (pulse < 0.006f) return;
    Noise rnd{seed};
    const int n = render::wormsign::kSegments;
    const float path = std::min(start - 8, 88.0f);
    render::wormsign::Channel main{};
    main.n = n;
    for (int j = 0; j <= n; ++j) {
        const float k = float(j) / n;
        const float s = start - k * path + (rnd() - 0.5f) * 4.1f;
        const float a = angle + sweep * k + 0.17f * std::sin(k * 13 + 0.8f) + 0.069f * std::sin(k * 28) +
                        (rnd() - 0.5f) * 0.12f;
        const Vec3 v = flank(pose, s, a, 1.1f + 2.5f * rnd());
        const float light = pulse * smooth((since - k * 0.06f) / 0.025f) * (1 - 0.35f * k);
        main.p[j] = {v.x, v.z, v.y, 5.6f * (1 - 0.42f * k), light};
        if (j == 9 || j == 24) out.lights.push_back({v, Vec3{0.22f, 0.59f, 1.39f} * light, 33});
        if (j % 7 != 3 || j > 25) continue;
        render::wormsign::Channel fork{};
        fork.n = 8;
        fork.p[0] = main.p[j];
        for (int i = 1; i <= 8; ++i) {
            const float q = float(i) / 8;
            const Vec3 p = flank(pose, s - 8 * q, a + (j % 2 ? 0.5f : -0.5f) * q + (rnd() - 0.5f) * 0.074f, rnd() * 3);
            fork.p[i] = {p.x, p.z, p.y, 1.8f - 1.3f * q, light * (1 - q)};
        }
        out.arcs.push_back(fork);
    }
    out.arcs.push_back(main);
}
}  // namespace

std::vector<std::uint32_t> makePlume() {
    // Prelight the relief of each little billow. The world sun and shadow map
    // tint the result in the sprite pass. Every cell fades to a clear border.
    constexpr int n = kCloudSide;
    std::vector<std::uint32_t> out(n * n * kCloudCount);
    std::vector<float> h(n * n);
    for (int c = 0; c < kCloudCount; ++c) {
        auto noise = [c](float x, float y, unsigned seed) {
            int u = int(std::floor(x)), v = int(std::floor(y));
            auto at = [seed, c](int i, int j) {
                Noise rnd{unsigned(i) * 1317971u + unsigned(j) * 65537u + seed + c * 817u};
                return rnd() - 0.5f;
            };
            const float a = smooth(x - u), b = smooth(y - v);
            return ((1 - a) * at(u, v) + a * at(u + 1, v)) * (1 - b) +
                   ((1 - a) * at(u, v + 1) + a * at(u + 1, v + 1)) * b;
        };
        const bool fall = c + 1 == kCloudCount;
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const float x = float(i) * 2 / (n - 1) - 1, y = float(j) * 2 / (n - 1) - 1;
                float density;
                if (fall) {
                    const float u = y + noise(3 * x, 3 * y, 838) * 0.052f;
                    density = 1 - x * x - (1.9f + 0.7f * x) * u * u + 0.78f * noise(5 * x, 28 * u, 956)
                              + 0.53f * noise(21 * x, 56 * u, 556) + 0.43f * noise(48 * x, 68 * u, 315);
                } else {
                    const float u = x + noise(4 * x, 4 * y, 475) * 0.18f;
                    const float v = y + noise(4 * x, 4 * y, 963) * 0.18f;
                    const float a = noise(2 * u, 2 * v, 2711), b = noise(6 * u, 6 * v, 932);
                    const float f = noise(15 * u, 15 * v, 23799), g = noise(31 * u, 31 * v, 843);
                    density = 0.93f - 1.49f * (sq(u) + sq(v)) + 0.67f * a + 0.51f * b + 0.28f * f + 0.13f * g;
                }
                h[j * n + i] = sat(density) * smooth(9 * (1 - std::max(std::abs(x), std::abs(y))));
            }
        }
        for (int j = 1; j + 1 < n; ++j) {
            for (int i = 1; i + 1 < n; ++i) {
                const int k = j * n + i;
                Noise grain{unsigned(k * 9467 + c * 1031)};
                const float relief = h[k + n] - h[k - n] + 0.5f * (h[k + 1] - h[k - 1]);
                const float alpha = fall ? sq(h[k]) * (0.25f + 0.75f * grain()) : smooth(h[k] * 1.21f);
                const float lit = fall ? 0.94f + 0.5f * grain() : 1.13f - 0.59f * j / n + 2.45f * relief + 0.19f * (grain() - 0.5f);
                out[(j * kCloudCount + c) * n + i] = (std::uint32_t(255 * sat(alpha)) << 24) | (std::uint32_t(sat(lit) * 255) * 0x10101u);
            }
        }
    }
    return out;
}

void Spray::sample(const Strike& strike, float t, bool infantry, bool detail) {
    grains.clear();
    lights.clear();
    arcs.clear();
    if (t <= 0 || t >= kDuration) return;
    const auto p = pose(strike, t);
    const auto head = p.section(0);
    auto grain = [&](Grain::Kind kind, Vec3 pos, Vec3 colour, float size, float alpha, float angle, Vec3 vel = {}) {
        // A billow can reach the height of the chin. Fade it at the moving
        // skin, before its card cuts through the open throat behind the teeth.
        if (kind == Grain::Dust || kind == Grain::Puff || kind == Grain::Mist) {
            const Vec3 v = pos - head.p;
            const Vec3 radial = v + head.axis * std::clamp(-dot(v, head.axis), 0.0f, 53.0f);
            const float distance = length(radial) - 31 - size * 0.34f;
            alpha *= 1 - p.gape * (1 - smooth(distance / 12));
        }
        if (alpha > 0.004f && size > 0.02f)
            grains.push_back({kind, pos, colour, size, sat(alpha), angle, vel});
    };

    // Sand rolls out from the first rupture, keeps boiling around the buried
    // column, then rises a second time where the head plunges back in.
    auto plume = [&](Vec3 base, float age, unsigned seed, float radius, float duration, int count) {
        if (age <= 0 || age > duration + 1.72f) return;
        for (int i = 0; i < count; ++i) {
            Noise rnd{seed + 1543u * unsigned(i)};
            const float birth = duration * (i % 3 == 0 ? sq(rnd()) : rnd());
            const float life = 1.1f + 0.83f * rnd();
            const float a = age - birth, k = a / life;
            if (k <= 0 || k >= 1) continue;
            const float theta = tau * rnd();
            const Vec3 out{std::cos(theta), 0, std::sin(theta)};
            const float distance = radius * (0.84f + 0.29f * rnd()) + (14 + 44 * rnd()) * (1 - sq(1 - k));
            const float size = (25 + 34 * rnd()) * (0.48f + 1.0f * k);
            const float loft = (11 + 42 * rnd()) * (1 - sq(1 - k)) * (1 - 0.32f * k);
            const auto v = base + out * distance + Vec3{0, loft, 0} + wind * (a * a);
            const float cover = smooth(k * 9) * (1 - k) * sat((3.77f - t) * 1.5f);
            const Vec3 col = mix(rust, chalk, 0.035f + 0.68f * rnd() + 0.29f * k) * 1.29f;
            grain(Grain::Dust, v, col, size, cover * 0.71f, theta + k * 1.4f);
            if ((i & 3) != 0)
                grain(Grain::Puff, v - Vec3{0, 3.8f, 0}, col * 1.11f, size * 0.48f, cover * 0.74f, theta - k * 1.3f);
            if ((i & 1) == 0) grain(Grain::Mist, v + Vec3{0, 3, 0}, sand, size * 1.94f, cover * 0.21f, theta - k);
        }
        if (age > 1.17f) return;
        for (int i = 0; i < (detail ? 260 : 85); ++i) {
            Noise rnd{seed + 1987u * unsigned(i)};
            const float a = age - rnd() * 0.31f;
            if (a < 0) continue;
            const float theta = tau * rnd();
            const Vec3 out{std::cos(theta), 0, std::sin(theta)};
            const float h = 2 + (54 + rnd() * 105 - 192 * a) * a;
            if (h < 0) continue;
            const Vec3 pos = base + out * (radius * (0.5f + 0.44f * rnd()) + (23 + rnd() * 75) * a) + Vec3{0, h, 0};
            const float size = 0.44f + 1.65f * sq(rnd());
            grain(Grain::Sand, pos, sand * (0.45f + 0.66f * rnd()), size, sat(a * 24), theta + a * 16);
        }
    };
    plume({}, t - 0.055f, strike.seed, 35, 2.47f, detail ? 266 : 158);
    plume(p.dir * 105, t - 2.20f, strike.seed ^ 0x152au, 29, 0.68f, detail ? 149 : 98);

    // The displaced air rolls each column of sand over itself. The warm
    // crest moves ahead of a dark foot. Small puffs share the eddy's velocity,
    // so the cloud has depth even when viewed level with the horizon.
    for (int i = 0; i < 42; ++i) {
        Noise rnd{strike.seed ^ (0x968532u + unsigned(i) * 317u)};
        const float k = (t - 0.18f - (i / 14 + rnd() * 0.86f) * 0.69f) / (1.07f + 0.65f * rnd());
        if (k <= 0 || k >= 1) continue;
        const float a = tau * (i + 0.91f * rnd()) / 14 + 0.12f * k;
        const Vec3 out{std::cos(a), 0, std::sin(a)}, across{-out.z, 0, out.x};
        const float roll = k * 3.9f;
        const float radius = 37 + (18 + 29 * rnd()) * k - 6 * std::sin(roll);
        const float height = (32 + 32 * rnd()) * std::sin(2.42f * k) + 1;
        const Vec3 hub = out * radius + Vec3{0, height, 0} + wind * (k * k * 1.45f);
        const float size = (48 + 35 * rnd()) * (0.48f + k);
        const float cover = smooth(k * 5) * smooth((1 - k) * 2.2f) * sat((3.72f - t) * 1.5f);
        const Vec3 tint = mix(sand, chalk, rnd());
        grain(Grain::Mist, hub - Vec3{0, 12, 0}, mix(rust, sand, 0.31f), size * 1.43f, cover * 0.49f, roll);
        for (int j = 0; j < (detail ? 6 : 3); ++j) {
            const float theta = tau * rnd(), u = 0.13f + rnd() * 0.25f;
            const float f = std::cos(theta + roll);
            const Vec3 v = out * std::sin(theta + roll) + across * (rnd() - 0.5f) * 2 + Vec3{0, f, 0};
            const Vec3 colour = mix(sand * 0.83f, tint * 1.49f, 0.59f + 0.41f * f);
            grain(Grain::Puff, hub + v * (size * u), colour, size * (0.46f + 0.5f * rnd()), cover * 0.93f, theta - roll);
        }
    }

    // Every grain detaches from the ring where it used to sit. Evaluate that
    // earlier pose at its own release time, then let gravity and wind take over.
    if (t > 0.25f && t < 2.75f) {
        for (unsigned r = 0; r < 16; ++r) {
            Noise lane{strike.seed + r * 17239};
            const float angle = (r < 8 ? 0.0f : kPi) + (lane() - 0.54f) * 1.62f;
            const float s0 = 4.6f + (r % 5) * 14;
            const float start = 0.23f + lane() * 0.29f + 0.003f * s0;
            const float duration = 0.80f + 0.78f * lane();
            const int n = detail ? 119 : 47;
            for (int j = 0; j < n; ++j) {
                Noise rnd{strike.seed + r * 49157u + unsigned(j) * 1201u};
                const float f = (j + rnd()) / n, birth = start + f * duration, a = t - birth;
                if (a <= 0 || a > 1.04f) continue;
                const auto before = pose(strike, birth);
                const float ro = angle + (rnd() - 0.5f) * 0.20f + 0.11f * std::sin(12 * f + r);
                const float s = s0 + 4 * (rnd() - 0.5f);
                const Vec3 src = flank(before, s, ro, 1.91f);
                if (src.y <= 3) continue;
                const Vec3 away = normalize(src - before.section(s).p);
                const Vec3 vel = away * (5 + 13 * rnd()) + before.dir * (8 + rnd() * 16) + Vec3{0, -8 - 21 * rnd(), 0};
                const Vec3 q = src + vel * a + (wind + Vec3{0, -159, 0}) * (a * a);
                if (q.y < 0) continue;
                const float alpha = smooth((1 - f) * 6) * smooth(19 * a) * (1 - 0.61f * a);
                const auto fall = vel + Vec3{0, -318 * a, 0};
                const Vec3 c = mix(rust, chalk, 0.24f + rnd() * 0.81f) * 1.23f;
                grain(Grain::Stream, q, c, (0.84f + 1.93f * rnd()) * (1 + a), alpha * 0.83f, 0, fall);
                if (j % 4 == 0) grain(Grain::Dust, q, c, 4 + a * 12, alpha * 0.22f, 4 * f + a);
            }
        }
    }

    // Leader, return stroke and a short residual discharge before the dive.
    const auto nearArc = [&](unsigned salt, float birth, float length, float angle, float turn) {
        const float side = strike.nearSide;
        arc(*this, p, strike.seed ^ salt, t - birth, length, side < 0 ? kPi - angle : angle, turn * side);
    };
    nearArc(0, 0.28f, 52, -0.48f, 0.20f);
    nearArc(117u, 0.49f, 71, -0.13f, -0.68f);
    nearArc(439u, 0.754f, 96, 0.42f, -0.73f);
    arc(*this, p, strike.seed ^ 145u, t - 0.83f, 108, strike.nearSide < 0 ? 0.15f : kPi, 0.63f);
    nearArc(983u, 1.962f, 123, 0.54f, -0.55f);
    const float flash = sat(1 - std::abs(t - 0.32f) / 0.09f);
    if (flash > 0) {
        const Vec3 v = head.p + head.side * (34 * strike.nearSide) + head.axis * 4;
        lights.push_back({v, Vec3{0.31f, 0.63f, 1.41f} * flash, 80});
        grain(Grain::Glow, v, {0.37f, 0.68f, 1}, 55, flash * 0.76f, 0);
    }

    if (!strike.visibleVictim || infantry || t < kImpact || t >= kImpact + 0.74f) return;
    // Ignition remains in the throat. A few tongues of the pressure front
    // and hot fragments get through the teeth before the second whorl closes.
    const float since = t - kImpact;
    const float fire = sat(since * 26) * sat((0.39f - since) * 4.2f);
    if (fire > 0) {
        const auto at = p.prey(8) + head.crown * 7 + head.axis * 9;
        lights.push_back({at, Vec3{1.74f, 0.62f, 0.092f} * fire, 48});
        grain(Grain::Glow, at, {1, 0.46f, 0.10f}, 47, fire * 0.82f, 0);
        const auto jet = head.p + head.axis * (6 + 4 * smooth(since * 9)) - head.crown * 2;
        const float pulse = smooth((0.245f - since) * 5.5f) * fire;
        for (int i = 0; i < 7; ++i) {
            const float a = i * 2.4f;
            const auto v = (head.side * std::cos(a) + head.crown * std::sin(a)) * (2 + 41 * since);
            const auto q = mix(at, jet, 0.49f + 0.45f * std::sin(a + 0.63f)) + v;
            grain(Grain::Flame, q, {1, 0.51f, 0.10f}, 8 + 24 * since, pulse * 0.82f, a + 3 * since);
        }
        grain(Grain::Glow, jet, {1, 0.76f, 0.39f}, 19, 0.79f * pulse, t);
    }
    for (unsigned i = 0; i < (detail ? 90u : 39u); ++i) {
        Noise rnd{strike.seed + i * 2753};
        const float birth = kImpact + rnd() * 0.19f;
        const float age = t - birth;
        if (age < 0 || age > 0.54f) continue;
        const float a = tau * rnd();
        const auto birthPose = pose(strike, birth);
        const Vec3 spawn = birthPose.prey(8) + head.side * (12 * rnd() - 5) + head.crown * 7 + head.axis * 8;
        const Vec3 v = (head.side * std::cos(a) + head.crown * std::sin(a)) * (28 + 88 * rnd()) + head.axis * (62 + 135 * rnd());
        const Vec3 q = spawn + v * age - head.axis * (320 * age * age) - Vec3{0, 82 * age * age, 0};
        grain(Grain::Ember, q, {1, 0.38f + 0.59f * rnd(), 0.12f}, 0.78f + 0.94f * rnd(), 1 - age / 0.51f, a,
              v - head.axis * (640 * age) - Vec3{0, 164 * age, 0});
    }
}

}  // namespace d2k::render3d::sandworm
