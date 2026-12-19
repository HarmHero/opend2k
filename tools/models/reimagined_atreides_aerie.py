"""Aerie, an alternative Atreides infantry hall for the Reimagined pack.

Use the same Blender invocation as reimagined_barracks_atreides_v3.py, with a
separate --out directory. Pass --damaged for the matching damaged pair.
Coordinates are in building pixels, +Y north, +Z up. The hall keeps all
three entrances, the spawn lane, flag hinges and the effect node contract.
"""

import itertools
import math
import os
import sys
from functools import partial

import bmesh
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import barracks_detail as detail
import reimagined_kit as RK

# The kit now recalculates split normals after decimation. Preserve it
# across the older generator's local export override.
kit_lod = RK.export_lod
import reimagined_barracks_atreides_v3 as A

BC, K, HK, EG = A.BC, A.K, A.HK, A.EG
C, UP = A.C, Vector((0, 0, 1))
DAMAGED = A.DAMAGED

# The shoulder, wrist and primaries are posed separately on the two sides.
# Each station gives the leading and trailing edges of a three-dimensional fan.
NEAR = (
    ((2.5, 12.5, 33.6), (-4.3, -3.3, 17.1)),
    ((-3.8, 7.3, 37.3), (-7.3, -6.2, 13.8)),
    ((-8.5, 3.2, 42.72), (-12.2, -8.6, 12.83)),
    ((-13.2, -0.5, 41.55), (-17.7, -10.3, 16.02)),
    ((-19.4, -5.3, 38.6), (-23.5, -11.65, 22.05)),
    ((-25.3, -9.0, 35.6), (-28.1, -12.8, 28.88)),
    ((-30.8, -11.0, 32.63), (-30.7, -11.0, 31.52)),
)
FAR = (
    ((6.8, 17.7, 33.7), (15.8, 22.8, 18.3)),
    ((10.8, 21.3, 36.0), (18.6, 26.4, 20.6)),
    ((13.5, 25.2, 38.1), (21.8, 29.8, 24.7)),
    ((15.7, 28.8, 41.65), (22.66, 32.6, 29.31)),
    ((18.1, 31.7, 45.9), (23.68, 34.15, 35.2)),
    ((20.7, 33.7, 48.5), (24.35, 35.1, 40.2)),
    ((23.12, 35.5, 51.4), (25.3, 35.7, 46.55)),
)
PRIMARIES = ("ae_brown_mid", "ae_brown", "ae_brown_mid", "ae_brown_lt", "ae_brown_mid")
PLATES = ("ab_ivory_a", "ab_ivory_b", "ab_ivory_d", "ab_ivory_c")


def span(stations, u, edge=0):
    """Catmull-Rom interpolation, clamped outside the span."""
    u = min(len(stations) - 1, max(u, 0.0))
    i = int(u)
    t = u - i
    a, b, c, d = (Vector(stations[min(len(stations) - 1, max(0, j))][edge]) for j in range(i - 1, i + 3))
    return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))


def wing(main, stations):
    near = stations is NEAR
    batch = HK.Batch("eagle_wing_near" if near else "eagle_wing_far")
    knots = [i / 4 for i in range(25)]

    def radius(u):
        return (2.45 + 0.24 * math.sin(u * 1.2) - 2.04 * (u / 6) ** 1.8) * (1 if near else 1.13)

    widths = [radius(u) for u in knots]
    widths[-1] = 0.25
    HK.limb(batch, "ae_shade", [span(stations, u) for u in knots], widths, 12, squash=[(1, 0.84) for _ in knots], hint=UP)

    # Overlapping enamel scales hug the convex spar. Their parameterisation
    # follows the spar over the elbow, into the swept outer primaries.
    scale = HK.Batch("eagle_wrist")
    hint = Vector((0.58, -0.81, 0))

    def frame(u):
        t = (span(stations, u + 0.06) - span(stations, u - 0.06)).normalized()
        side = (hint - t * hint.dot(t)).normalized()
        up = side.cross(t).normalized()
        if near:
            up.negate()
        return side, up

    def shell(u, a, h):
        side, up = frame(u)
        r = radius(u)
        return span(stations, u) + side * (math.cos(a) * (r + h)) + up * (math.sin(a) * (0.84 * r + h))

    for row in range(13):
        for j in range(8):
            start = row * 0.42 + 0.13 * (j % 2)
            centre = math.radians(-18 + j * 28)

            def on_wrist(t, across, z, start=start, centre=centre, row=row):
                u = start + t * (0.68 - 0.03 * row)
                return shell(u, centre + across / radius(start), z + 0.07)

            EG.scallop(scale, EG.WHITE[(j + row) % 2], on_wrist, radius(start) * 0.75, lift=0.15, ridge=0.055)
    # The nearest point on the curved spar gives the outwards normal.
    line = [span(stations, i / 10) for i in range(61)]
    scale.objects(main, ref=lambda c: c - min(line, key=lambda q: (c - q).length_squared))

    # Flight feathers overlap like louvres. Each row has its own pitch and
    # follows the local tangent so the undersides also read from the rear.
    rows = ((13, 0.96 if near else 1.0, 0.0, 4.74), (15, 0.515, 0.88, 4.08), (18, 0.155, 1.59, 3.14))
    for row, (count, reach, lift, width) in enumerate(rows):
        for i in range(count):
            u = 0.24 + 5.42 * (i + 0.42 * (row % 2)) / count
            v = min(5.96, u + (0.55 if near else 0.43) + 0.14 * math.sin(0.9 * u))
            root, end = span(stations, u), span(stations, v, 1)
            tangent = (span(stations, u + 0.18) - span(stations, u - 0.18)).normalized()
            delta = end - root
            n = tangent.cross(delta).normalized()
            if n.dot(Vector((0, -1, 1))) < 0:
                n.negate()
            w = (1 - 0.41 * (u / 6) ** 2) * (0.96 if near else 0.78)
            f = reach * (1.0 - 0.04 * (i % 2)) * (1 + 0.12 * math.sin(i * 1.6) if row else 1)
            if DAMAGED and ((near and i in (5, 6, 11)) or (not near and i in (6, 12))):
                f *= (0.31 + 0.23 * (i % 2)) if row == 0 else 0.68
            t = root + n * (lift * w - 0.24)
            bronze = PRIMARIES[(i + 2 * row) % len(PRIMARIES)]
            if row == 1:
                bronze = ("ae_brown", "ae_brown_mid", "ae_brown")[i % 3]
            mat = EG.WHITE[i % 2] if row == 2 else bronze
            HK.feather(
                batch,
                mat,
                t,
                delta,
                n,
                delta.length * f,
                w * width,
                roll=14 if near else -13,
                droop=0.034,
                bow=0.034 if near else -0.028,
                tip=0.258 if not row else 0.22,
                slim=0.8 if not row else 0.95,
                slim_from=0.61,
                tipup=0.029 if not row else 0.013,
                sharp=0.14 if not row else 0.0,
                asym=0.137,
                ridge=0.235,
                thick=0.39,
                kind=1 + row,
                ts=HK.TS_COVERT if row else HK.TS_FLIGHT,
            )
    # A thin raised tip protects the last long feather on each wing.
    pt = span(stations, 6)
    trip = [span(stations, t) for t in (5.55, 5.85, 6.0)]
    trip.append(pt + Vector((-0.61, -0.25, -0.89) if near else (0.67, 0.23, -0.02)))
    HK.limb(batch, "ae_white_b" if near else "ab_gilt_b", trip, (0.56, 0.58, 0.45, 0.15), 9, hint=UP)
    # Close the exposed turn-under of the end cap around the last primary.
    tip = [span(stations, q) for q in (4.72, 5.14, 5.46, 5.82, 6)]
    lip = [p + Vector((0, -0.5, 0.18)) * w for p, w in zip(tip, (1.0, 0.94, 0.85, 0.61, 0.10))]
    HK.limb(batch, "ae_white", lip, (0.92, 0.95, 0.86, 0.65, 0.29), 10, hint=UP)
    batch.objects(main)


class Mantle:
    """The white body and the head use a common frame with a lifted chin."""

    forward = Vector((0.82, -0.572, 0))
    side = Vector((0.572, 0.82, 0.055))

    def __call__(self, s, f, z):
        return Vector((4.5, 14.3, 1.7)) + self.side * s * 1.08 + self.forward * f + UP * z

    turn = Matrix.Rotation(math.radians(-4.2), 3, "Z")

    def head(self, s, f, z):
        origin = self(0.0, 3.0, 34.0)
        p = self(1.163 * s, 4.08 + (f - 3) * 1.26, 34.48 + 1.23 * (z - 34) + 0.18 * (f - 3))
        return origin + self.turn @ (p - origin)


def talons(main, bird):
    """Forward-reaching feet with separate scutes, knuckles and hooked tips."""
    b = HK.Batch("eagle_talons")

    def hook(points, radius):
        # Slip an intermediate section along the curve between knuckles.
        # Leave the tips narrow so the negative space survives at game zoom.
        stations = [(p, Vector((r, 0, 0))) for p, r in zip(points, radius)]
        keys = [0.5 * i for i in range(len(stations) * 2 - 1)]
        HK.limb(b, "ab_talon", [span(stations, u) for u in keys], [span(stations, u, 1).x for u in keys], 9)

    for side in (-1, 1):

        def at(s, f, z, side=side):
            # The shanks splay from the breast. Keep the two toes of the
            # far foot visible past the head in the south view.
            u = min(1.0, max(0.0, (f - 3.0) / 10.1))
            length = u * u * (3 - 2 * u)
            drift = max(0, f - 5) * 0.09 if side == 1 else 0
            return bird((s + drift + 1.94 * length) * side, f + length, z - (3.15 + 0.57 * side) * length)

        thigh = [at(*p) for p in ((3.4, 2.2, 30.7), (4.4, 5.7, 28.8), (5.4, 9.2, 26.8), (5.8, 11.9, 25.9))]
        HK.limb(b, "ae_shade", thigh, (2.9, 3.1, 2.42, 1.71), 12)
        # Fit the covert courses to the inclined leg. The overlapping
        # tips float just outside its taper all the way around the sides.
        lengthwise = (thigh[-1] - thigh[0]).normalized()
        high = (UP - UP.dot(lengthwise) * lengthwise).normalized()
        lateral = high.cross(lengthwise) * side
        for row, start, end in ((0, 0, 2), (1, 1, 3)):
            for i in range(8):
                a = math.radians(-38 + 33 * i + 13 * row)
                outward = lateral * math.cos(a) + high * math.sin(a)
                root = thigh[start].lerp(thigh[start + 1], 0.19) + outward * (2.68 + row * 0.18)
                tip = thigh[end] + outward * (2.89 - 0.81 * row) - lengthwise * (0.46 * row + 0.16 * (i % 2))
                HK.feather(
                    b,
                    EG.WHITE[(i + row) % 2],
                    root,
                    tip - root,
                    outward,
                    (tip - root).length,
                    2.64 - row * 0.4,
                    ts=HK.TS_COVERT,
                    kind=4,
                    roll=side * 7,
                    droop=0.005,
                    camber=0.116,
                    thick=0.32,
                    tip=0.13,
                )
        # A joint guard around the transition between plumes and gold.
        wrist = (at(6.10, 13.2, 25.7) - thigh[-1]).normalized()
        for u, r, mat in ((0.04, 1.89, "ab_gilt_b"), (0.39, 1.81, "ab_trim_dk"), (0.75, 1.6, "ab_gilt_a")):
            p = thigh[-1] + u * wrist
            main.append(A.tube("cuff", p - 0.19 * wrist, p + 0.2 * wrist, r, mat, 14, r - 0.09))
        HK.limb(b, "ab_foot_dk", [thigh[-1], at(6.1, 13.1, 25.7), at(6.23, 14.05, 26.6)], (1.4, 1.28, 1.05), 12)
        # The rear spur opens below the palm. Each front toe starts
        # on its own knuckle and spreads before hooking over the arch.
        heel = [at(5.96, 13.07, 25.9), at(5.60, 13.12, 24.9), at(5.21, 13.69, 23.88)]
        HK.limb(b, "ab_foot", heel, (0.95, 0.87, 0.66), 9)
        spur = [heel[-1], at(5.04, 14.39, 23.15), at(4.98, 15.43, 22.76), at(4.91, 16.37, 22.87), at(4.92, 17.21, 23.46)]
        hook(spur, (0.70, 0.61, 0.44, 0.26, 0.043))
        for k in (-1, 0, 1):
            t = 6.1 + 1.90 * k
            length = 17.51 - abs(k) * 0.92 - 0.18 * k
            bones = [at(6.1 + 0.58 * k, 13.0, 25.9), at(t, 14.81, 27.1), at(t + 0.46 * k, length, 28.0 - 0.34 * abs(k))]
            HK.limb(b, "ab_foot", bones, (1.0, 0.89, 0.74), 10)
            main.append(K.ball("knuckle", tuple(bones[1]), 0.95, "ae_beak", 8))
            direction = (bones[-1] - bones[1]).normalized()
            for u in (0.28, 0.66):
                p = bones[1].lerp(bones[-1], u)
                main.append(A.tube("scute", p - direction * 0.1, p + direction * 0.1, 0.96 - u * 0.18, "ab_gilt_b", 9))
            claw = [
                bones[-1],
                at(t + 0.81 * k, length + 1.31, 28.23 - 0.39 * abs(k)),
                at(t + 1.18 * k, length + 2.67, 27.73 - 0.42 * abs(k)),
                at(t + 1.35 * k, length + 3.69, 26.81 - 0.43 * abs(k)),
                at(t + 1.42 * k, length + 4.12, 25.56 - 0.35 * abs(k)),
                at(t + 1.38 * k, length + 4.11, 24.64),
                at(t + 1.16 * k, length + 3.76, 23.67 + 0.19 * k),
            ]
            hook(claw, (0.86, 0.78, 0.65, 0.51, 0.37, 0.23, 0.043))
    b.objects(main)


def crown(main, bird):
    """The short feathers sweep back from the bill to the nape."""
    b = HK.Batch("crown")

    # Use the same elliptical sections as the skull, interpolated along
    # the bill. The first row ends under the cap at the root of the beak.
    def surface(f, a, height):
        pair = next((p, q) for p, q in itertools.pairwise(EG.CRANIUM) if f <= q[0])
        p, q = pair
        t = max(0, (f - p[0]) / (q[0] - p[0]))
        z, w, h = [a0 + (a1 - a0) * t for a0, a1 in zip(p[1:], q[1:])]
        return bird.head((w + height) * math.sin(a), f, z + (h + height) * math.cos(a))

    for row in range(5):
        for j in range(-4, 5):
            phi = (j + (0.48 if row % 2 else 0)) * 0.246
            start = 10.97 - 1.44 * row - 0.164 * abs(j)

            def feather(t, x, h, phi=phi, start=start):
                return surface(start - 1.91 * t, phi + x / 3.15, h + 0.021 - 0.218 * max(0, 1.0 - 1.91 * t) ** 2)

            EG.scallop(b, EG.WHITE[(j + row) % 2], feather, 1.05, lift=0.105, ridge=0.044, roll=0.032)
    b.objects(main, ref=lambda p: p - bird.head(0, 6.8, 35.6))


def bill(main, bird):
    """Sculpt one continuous hook. Each section leans with the tip."""
    b = HK.Batch("bill")
    # Cast the bill in the same family of warm alloys as the primaries.
    # A shorter overhang leaves the white planes of the face in view.
    def mouth(s, f, z):
        return bird.head(0.90 * s, 9.0 + 0.807 * (f - 9.0), 35.0 + 0.776 * (z - 35.0))

    # Forward position, elevation, half breadth and depth, downward pitch.
    sections = (
        (8.61, 35.42, 2.34, 1.55, 0),
        (10.4, 35.52, 2.47, 1.57, 3),
        (11.59, 35.37, 2.19, 1.49, 15),
        (12.52, 35.04, 1.78, 1.32, 32),
        (13.22, 34.42, 1.33, 1.15, 49),
        (13.66, 33.57, 0.96, 0.93, 71),
        (13.78, 32.82, 0.77, 0.715, 93),
        (13.45, 32.15, 0.48, 0.51, 116),
        (12.97, 31.64, 0.27, 0.273, 137),
        (12.29, 31.39, 0.044, 0.043, 165),
    )

    def at(sec, a, h=0):
        f, z, w, r, angle = sec
        tilt = math.radians(angle)
        depth = math.cos(a) * (r + h)
        return mouth((w + h) * math.sin(a), f + math.sin(tilt) * depth, z + math.cos(tilt) * depth)

    b.loft("ae_beak", [[at(row, j * math.tau / 20) for j in range(20)] for row in sections])
    # The upper bill closes over the narrow tip of the lower one.
    lower = (
        (9.68, 34.26, 1.19, 0.51),
        (10.24, 34.14, 1.44, 0.56),
        (11.09, 34.02, 1.32, 0.575),
        (11.83, 33.955, 1.14, 0.62),
        (12.47, 33.769, 0.91, 0.548),
        (12.86, 33.528, 0.34, 0.316),
    )
    line = (
        (10.43, 34.24, 1.21, 0.11),
        (11.12, 34.175, 1.35, 0.13),
        (11.74, 34.005, 1.29, 0.09),
        (12.58, 33.633, 0.84, 0.167),
        (12.98, 33.39, 0.39, 0.09),
    )
    EG.ellipse_loft(b, "ab_foot_dk", mouth, lower, 18)
    EG.ellipse_loft(b, "ab_dark", mouth, line, 14)
    # The nostrils follow the curvature of the cere.
    for sign in (-1, 1):
        nose = [at(row, math.radians(a * sign), -0.046) for row, a in zip(sections[1:4], (64, 68, 76))]
        HK.limb(b, "ab_dark", nose, (0.064, 0.207, 0.04), 8)
    b.objects(main)


def visage(main, moving, bird):
    """Frame the amber inlays directly in the ivory casting."""
    b = HK.Batch("eagle_head")
    pt = bird.head
    forehead = EG.CRANIUM[:-1] + ((10.84, 35.17, 1.99, 1.91), (11.57, 35.24, 1.25, 1.09))
    EG.ellipse_loft(b, "ae_white", pt, forehead, 24)
    for i, sign in enumerate((1, -1)):
        c = pt(3.03 * sign, 8.29, 35.99)
        ax = (pt(4.03 * sign, 8.51, 36.0) - c).normalized()
        # The dark enamel socket is inset like a cloisonné lozenge.
        # Its long axis follows the sloping junction of crown and cheek.
        forward = pt(0, 9.0, 35.52) - pt(0, 7.0, 36.31)
        tangent = (forward - ax * ax.dot(forward)).normalized()
        up = ax.cross(tangent).normalized()
        if up.z < 0:
            up.negate()

        def stone(mat, scale, depth, width=1.0, height=1.0, centre=c, normal=ax, t=tangent, v=up):
            contours = []
            for r, h in zip(scale, depth):
                ring = []
                for j in range(16):
                    phi = j * math.tau / 16
                    x, y = math.cos(phi), math.sin(phi)
                    edge = 1 - abs(x) * 0.41
                    ring.append(centre + t * (x * r * width) + v * (y * r * height * edge) + normal * (h - 0.1 * x * x))
                contours.append(ring)
            b.loft(mat, contours)

        stone("ab_foot_dk", (0.95, 1, 0.86), (-0.70, 0.085, 0.179), 1.48, 0.835)
        stone("ae_socket", (1.0, 0.97, 0.89), (0.02, 0.158, 0.210), 1.281, 0.711)
        gem = A.HS.cut_gem(
            f"eye{i}", (0, 0, 0), ax, 0.573, 0.621, 0.253, A.EAGLE["eye_mats"], hint=up, tiers=((0.82, 0.57), (0.51, 1)), girdle=0.07
        )
        pupil = [(0, 0.235), (0.289, 0.231), (0.243, 0.263), (0, 0.304)]
        gem.append(A.HS.revolve(f"eye{i}_pupil", (0, 0, 0), ax, pupil, "ab_pupil", 12, hint=up))
        moving.append((gem, f"eye_{i}", tuple(c + 0.199 * ax + 0.06 * tangent), None))
        # Cheek feathers sweep back from the eye. Their edges overlap
        # along the jaw, then spread slightly towards the nape.
        for j in range(4):
            start = pt(sign * (2.92 - 0.26 * j), 7.65 - 0.15 * j, 35.42 - 0.722 * j)
            tip = pt(sign * (4.49 - 0.49 * j), 2.1 - 0.39 * j, 34.02 - 1.11 * j)
            normal = bird.side * sign - 0.091 * UP * j
            HK.feather(
                b,
                EG.WHITE[j % 2],
                start,
                tip - start,
                normal,
                (tip - start).length,
                1.74 + 0.061 * j,
                roll=12 * sign,
                tip=0.18,
                ridge=0.114,
                bow=0.073,
                thick=0.264,
                kind=4,
                ts=HK.TS_COVERT,
            )
    b.objects(main)
    crown(main, bird)
    bill(main, bird)


def eagle(main, moving, anchors):
    bird = Mantle()
    wing(main, NEAR)
    wing(main, FAR)
    EG.body(main, bird)
    EG.tail(main, bird, 1.6, A.BROKEN["tail"] if DAMAGED else ())
    visage(main, moving, bird)
    talons(main, bird)


def hall(main, moving, anchors):
    # The walls are flared in two steps. The collar over the arch takes the
    # load across the infantry lane, which stays open all the way to spawn.
    def band(label, r0, r1, z0, z1, mat, start=-60, end=240):
        main.append(A.ring(label, [(r0, z0), (r1, z0), (r1, z1), (r0, z1)], mat, 60, (start, end)))

    band("foundation", 14.5, 16.8, 0.82, 5.85, "ab_stone_b", -65, 245)
    band("sill", 15.8, 17.4, 1.0, 1.7, "ab_base_dk", -65, 245)
    band("skirting", 15.8, 17.15, 2.0, 2.34, "ab_trim", -65, 245)
    band("moulding", 15.0, 17.16, 5.2, 6.36, "ab_trim", -65, 245)

    def point(r, z, t):
        # The thickness of the arch is constant from the floor to its
        # keystone. The azimuth of the cut therefore varies with height.
        gap = math.degrees(math.asin((A.GATE[0].ro - 0.19) / r))
        return (*A.polar(C, r, -90 + gap + (360 - 2 * gap) * t), z)

    def cut(label, section, material, a, b, steps=3):
        mesh = bmesh.new()
        A.rings_solid(mesh, [[point(r, z, a + (b - a) * j / steps) for r, z in section] for j in range(steps + 1)])
        main.append(A.new_obj(label, mesh, material))

    cut("mantle_wall", [(16.1, 5.4), (10.4, 21.3), (9.5, 21.3), (15.25, 5.4)], "ab_core", 0, 1, 64)
    main.append(K.cyl("haunch", C, 10.71, 21.26, 31.0, "ab_stone", 48, 5.55))
    main.append(A.ring("crown", [(4.7, 28.5), (7.4, 28.5), (6.6, 30.2), (4.7, 30.2)], "ab_trim", 48))

    # Recessed house enamel between the bronze mount and the breast.
    seat = A.ring("mantle_band", [(6.1, 29.89), (6.92, 29.89), (6.37, 31.29), (5.37, 31.29)], "HOUSE", 40)
    main.append(K.house(seat, 0.73))
    main.append(A.ring("mantle_lip", [(5.5, 31.20), (6.5, 31.20), (6.4, 31.52), (5.5, 31.52)], "ab_gilt_b", 40))
    for i in range(20):
        lo, hi = (i + 0.02) / 20, (i + 0.98) / 20
        prof = [(15.65, 5.95), (16.9, 5.95), (16.96, 7.0), (11.4, 21.55), (10.0, 21.55)]
        if not (DAMAGED and i in (0, 5, 13, 18)):
            cut("buttress", prof, PLATES[i % 4], lo, hi)
        cut("shoe", [(16.3, 5.88), (17.1, 5.88), (17.12, 6.48), (16.3, 6.48)], "ab_gilt_b", lo, hi)
        for t in (lo + 0.002, hi - 0.002):
            main.append(A.tube("rib", point(16.93, 7.04, t), point(11.45, 21.53, t), 0.22, "ab_ivory_e", 6, 0.14))
        if i in (5, 6, 7, 9, 11, 12, 14, 16, 17):
            t = (lo + hi) / 2
            # Recessed slit windows and their sun hoods on the rear faces.
            cut("slit", [(15.3, 10.6), (15.73, 10.6), (15.14, 12.02), (14.69, 12.02)], "ab_core", lo + 0.004, hi - 0.004)
            cut("glass", [(15.45, 10.78), (15.73, 10.78), (15.39, 11.64), (15.15, 11.64)], "win_lit", lo + 0.008, hi - 0.008)
            cut("awning", [(14.76, 11.92), (15.82, 11.92), (15.01, 12.59), (14.6, 12.59)], "ab_trim", lo + 0.001, hi - 0.001)
            main.append(A.tube("mullion", point(15.8, 10.6, t), point(15.27, 11.97, t), 0.13, "ab_trim_dk", 6))
    for i in range(24):
        a = i * 15
        arc = (a + 0.28, a + 14.74)
        main.append(A.ring("shoulder", [(10.5, 21.25), (11.5, 21.25), (6.75, 29.27), (5.55, 29.3)], PLATES[(i * 3) % 4], 4, arc))
        main.append(A.tube("pinstripe", (*A.polar(C, 11.45, a), 21.33), (*A.polar(C, 6.85, a), 29.25), 0.14, "ab_gilt_b", 6, 0.10))
        if i % 2:
            # Raised flutes in the sloping limestone skirt.
            for da in (4.65, 10.35):
                foot, crest = A.polar(C, 11.25, a + da), A.polar(C, 7.07, a + da)
                main.append(A.tube("flute", (*foot, 21.8), (*crest, 28.89), 0.21, "ab_ivory_a", 7, 0.13))
        if i < 16:
            main.append(
                A.ring("skirt_panel", [(16.6, 2.42), (16.97, 2.42), (16.97, 5.05), (16.6, 5.05)], "ab_stone", 3, (a + 0.5, a + 14.5))
            )
    main.append(A.ring("cincture", [(10.1, 20.86), (11.79, 20.86), (11.51, 21.47), (10.0, 21.47)], "ab_gilt_b", 48))


def cupola(main, moving, anchors):
    # Low, dark observation dome between the shoulders. The brass hoops on
    # the drum continue as thin standing seams across the enamel cap.
    c = (0.38, 32.55)
    rise = 8.82

    def drum(name, r, z0, z1, mat, top=None):
        main.append(K.cyl(name, c, r, z0, z1, mat, 32, top))

    drum("watch_foot", 6.2, 0.0, 2.3, "ab_base_dk", 5.72)
    drum("watch_tower", 5.45, 2.0, 20.35 + rise, "ab_ivory_e", 4.65)
    drum("belt", 5.33, 11.67, 12.56, "ab_trim", 5.29)
    drum("course", 5.56, 2.88, 3.21, "ab_trim")
    start = len(main)
    drum("watch_sill", 5.7, 18.7, 19.8, "ab_trim")
    drum("watch_glass", 5.15, 19.8, 22.45, "ab_lens")
    drum("gallery", 6.25, 22.26, 23.28, "ab_trim_dk", 6.47)
    drum("watch_gutter", 6.56, 23.22, 23.7, "ab_gilt_a")
    for j in range(12):
        az = j * 30
        main.append(A.tube("watch_post", (*A.polar(c, 5.22, az), 19.5), (*A.polar(c, 5.22, az), 22.5), 0.32, "ab_trim", 6))
        if j % 3 != 1 and not (DAMAGED and j in (0, 9)):
            main.append(
                A.ring("clerestory", [(5.0, 20.68), (5.21, 20.68), (5.21, 21.19), (5.0, 21.19)], "win_lit", 4, (az + 5, az + 25), c)
            )
    profile = [(6.26 * math.cos(math.radians(j)), 23.6 + 4.68 * math.sin(math.radians(j))) for j in range(0, 91, 10)]
    main.append(K.house(A.ring("watch_cap", profile + [(0, 23.6)], "HOUSE", 48, c=c), 0.535))
    for j in range(8):
        pts = [(*A.polar(c, r, j * 45 + 22.5), z) for r, z in profile]
        for p, q in itertools.pairwise(pts):
            main.append(A.tube("watch_seam", p, q, 0.095, "ab_trim_dk", 5))
    drum("beacon_socket", 0.87, 28.18, 28.82, "ab_trim")
    drum("beacon", 0.48, 28.78, 29.67, "ab_lens")
    for part in main[start:]:
        for vertex in part.data.vertices:
            vertex.co.z += rise
    for j in range(12):
        az = j * 30
        main.append(A.tube("watch_pier", (*A.polar(c, 5.37, az), 2.2), (*A.polar(c, 4.7, az), 18.99 + rise), 0.34, "ab_stone", 6, 0.23))
    anchors.append(("fx_beacon_0", (*c, 29.84 + rise), 0.64))
    # Service side, with a hooded door and a ladder from the belt to the gallery.
    key = BC.door(main, "tower_hatch", A.polar(c, 5.34, 111), 111, w=3.17, h=6.57)
    anchors.append(("fx_light_3", key, 0.81))
    for s in (-1, 1):
        main.append(A.tube("ladder", (c[0] + 5.99, c[1] + 1.08 * s, 1.76), (c[0] + 5.52, c[1] + 1.08 * s, 27.42), 0.123, "ab_pole", 6))
    for i in range(17):
        x, z = c[0] + 5.96 - 0.026 * i, 2.56 + i * 1.52
        main.append(A.tube("rung", (x, c[1] - 1.12, z), (x, c[1] + 1.12, z), 0.119, "ab_trim_dk", 6))
        if i % 4 == 2:
            for s in (-1, 1):
                main.append(A.tube("stand", (x, c[1] + 1.06 * s, z), (x - 1.11, c[1] + 1.06 * s, z), 0.16, "ab_trim", 6))


def condenser(main, moving, anchors):
    # The cooling ducts leave the hall to the west and turn down into the
    # low centrifugal fan. Only the six blades and hub rotate.
    c = (-22.0, -7.3)
    main.append(K.cyl("vent_base", c, 5.2, 0, 1.4, "ab_base_dk", 20, 4.85))
    main.append(K.cyl("vent_chest", c, 4.65, 1.3, 3.78, "ab_ivory_e", 20))
    main.append(K.cyl("vent_throat", c, 4.16, 3.76, 3.92, "ab_pit", 24))
    lip = [(3.68, 3.5), (4.82, 3.5), (4.82, 4.1), (4.31, 5.25), (3.68, 5.25)]
    main.append(A.ring("vent_lip", lip, "ab_trim", 24, c=c))
    for j in range(10):
        az = j * 36
        main.append(
            A.ring("vent_flute", [(4.42, 1.26), (4.80, 1.3), (4.84, 3.58), (4.42, 3.52)], PLATES[j % 4], 4, (az + 2.71, az + 33.29), c)
        )
        main.append(K.ball("vent_rivet", (*A.polar(c, 4.1, az), 5.24), 0.21, "ab_gilt_a", 6))
        if j % 2:
            main.append(
                A.ring("vent_strap", [(4.46, 1.21), (4.94, 1.24), (4.97, 3.51), (4.62, 3.49)], "ab_trim_dk", 2, (az - 4.9, az + 4.9), c)
            )
            main.append(K.ball("vent_lamp", (*A.polar(c, 4.79, az), 2.87), 0.52, "lamp", 8))
    main.append(A.ring("vent_guard", [(2.15, 5.17), (2.35, 5.17), (2.35, 5.42), (2.15, 5.42)], "ab_trim_dk", 20, c=c))
    for i in range(3):
        main.append(
            A.beam("grille", (*A.polar(c, 4.13, i * 60 + 17), 5.31), (*A.polar(c, 4.13, i * 60 + 197), 5.31), 0.21, 0.19, "ab_gilt_a")
        )
    fan = BC.rotor("fan_0", 6, 0.71, 3.44, 1.01, 1.58, 0.15, 24.0, "blade", hub=(0.8, -0.3, 0.3, 0.74), tips=0.56)
    fan.append(A.HS.ballast("fan_0_ballast", (0, 0, -0.16), (0, 0, 1), 6, 0.4, "duct_dk"))
    moving.append((fan, "fan_0", (*c, 4.52), None))
    anchors.append(("fx_vent_0", (*c, 5.61), 0.62))
    pipe = [(-3.1, 3.6, 7.4), (-11.2, 1.5, 6.2), (-19.6, 1.5, 6.2), (-21.4, 0.6, 5.5), (-22.0, -1.1, 4.2), (-22.0, -4.5, 2.55)]
    for i, (p, q) in enumerate(itertools.pairwise(pipe)):
        main.append(A.tube("duct", p, q, 1.58, "ab_ivory_d", 12))
        d = (Vector(q) - Vector(p)).normalized()
        main.append(A.tube("duct_band", Vector(p) - d * 0.41, Vector(p) + d * 0.41, 1.81, "ab_trim", 12))
    main.append(K.box("duct_cradle", -16.88, -15.36, -0.07, 3.06, 0, 5.2, "ab_stone_b", 0.21))
    main.append(K.ball("duct_lamp", (-16.1, -0.16, 3.25), 0.43, "lamp", 8))
    anchors.append(("fx_light_8", (-16.1, -0.61, 3.25), 0.61))


class Portal(A.Gate):
    """The secondary leaves sit just behind the fascia of the vaulted bay."""

    def __init__(self, i, config):
        super().__init__(i, config)
        self.v0 = 11.0 if self.main else 16.8

    def box(self, name, u0, u1, v0, v1, z0, z1, material):
        # The lunette closes the top. Stop the square backing at the spring
        # line to keep the shoulders of the rounded roof free.
        if not self.main and name.endswith("_back"):
            u0, u1, z1 = -self.ri, self.ri, self.zs
        return super().box(name, u0, u1, v0, v1, z0, z1, material)


def saddle(main, gate):
    """Fan the vault into a solid fluted apron below the circular cornice."""
    def rib(u):
        z = gate.zs + math.sqrt(max(0.0, gate.ro**2 - u**2))
        v = math.sqrt(11.45**2 - u**2)
        return [
            tuple(gate.P(u, 7.9, z - 0.32)),
            tuple(gate.P(u, 12.21, z - 0.32)),
            tuple(gate.P(u, 12.21, z + 0.42)),
            tuple(gate.P(u, v + 0.08, 21.49)),
            tuple(gate.P(u, 7.9, 21.49)),
        ]

    limit = gate.ro - 0.07
    for j in range(11):
        a = limit * (j * 2 / 11 - 1)
        b = limit * ((j + 1) * 2 / 11 - 1)
        mesh = bmesh.new()
        A.rings_solid(mesh, [rib(a), rib((a + b) / 2), rib(b)])
        main.append(A.new_obj("saddle_stone", mesh, PLATES[j % 4]))
        if j:
            seam = rib(a)
            main.append(A.tube("saddle_seam", seam[2], seam[3], 0.112, "ab_gilt_b", 6, 0.066))
    for side in (-1, 1):
        # Small bronze gussets carry the free edges onto the stone drum.
        r = gate.ro
        base = gate.P(side * (r - 0.16), 12.02, gate.zs + 1.41)
        top = gate.P(side * (r - 0.14), 8.67, 21.26)
        main.append(A.tube("gusset", base, top, 0.43, "ab_trim", 8, 0.23))
    main.append(gate.band("vault_collar", 11.97, 12.42, gate.ro + 0.11, gate.ro + 0.58, "ab_gilt_b", 12, 168, 18))


def foundation(main, moving, anchors):
    A.plinth(main, moving, anchors)
    floor = next(part for part in main if part.name.startswith("hall_floor"))
    floor.data.materials[0] = BC.V3.mat(detail.PAVING)


def entrances(main, moving, anchors):
    A.gates(main, moving, anchors)
    # A dark inset floor keeps the open hall legible even with game
    # shadows off. Bronze tracks carry the eye through to the window.
    x, y = A.DOOR["x"], A.DOOR["front"]
    anchors.append(("fx_lintel_0", (x, y - 0.75, A.GATE[0].zs + A.GATE[0].ri - 0.54), A.GATE[0].ri - 0.27))
    for side in (-1, 1):
        u = x + side * 4.28
        main.append(K.box("track", u - 0.12, u + 0.12, y - 0.25, 9.11, 0.21, 0.32, "ab_trim_dk"))
        for j in range(3):
            start = y + 0.55 + j * 3.65
            main.append(K.box("guide", u - 0.16, u + 0.16, start, start + 1.24, 0.24, 0.35, "ab_gilt_b"))
    main.append(K.box("threshold", x - 5.85, x + 5.85, y - 0.63, y - 0.35, 0.2, 0.36, "ab_trim"))
    saddle(main, A.GATE[0])
    for gate in A.GATE:
        if not gate.main:
            # Keep the inner corner of the diagonal barrel behind the
            # main arch lining at the spring line, even with wider vaults.
            v_in = gate.ro + A.GATE[0].ri * math.sqrt(2) + 0.41 if gate.i == 1 else 12.65
            main.append(gate.block("transept", v_in, gate.v0, "ab_stone"))
            main.append(gate.band("transept_tile", v_in - 0.06, gate.v0 + 0.18, gate.ro - 0.05, gate.ro + 0.2, "ab_tile"))
            main.append(gate.band("transept_rib", gate.v0 - 0.28, gate.v0 + 0.28, gate.ro, gate.ro + 0.5, "ab_trim"))
            for start in (24, 116):
                stripe = gate.band("transept_badge", v_in + 0.69, 19.2, gate.ro + 0.12, gate.ro + 0.34, "HOUSE", start, start + 40, 6)
                main.append(K.house(stripe, 0.72))
            main.append(gate.band("transept_seam", v_in + 0.28, v_in + 0.73, gate.ro + 0.11, gate.ro + 0.44, "ab_trim"))
        # Bronze shadow line just inside each voussoir.
        v, r = gate.front, gate.ri
        # The crown is composed of interlocking bronze sheets with small
        # dark catches, visible principally when viewing the roof from above.
        for u in (-1, 1):
            az = 90 + 15.0 * u
            main.append(gate.band("ridge", gate.v0 + 0.8, v - 0.43, gate.ro + 0.10, gate.ro + 0.28, "ab_gilt_b", az - 1.42, az + 1.42, 2))
            for j in range(3 if gate.main else 1):
                t = v - 2.42 - 3.31 * j
                main.append(gate.band("catch", t, t + 0.39, gate.ro + 0.19, gate.ro + 0.4, "ab_trim_dk", az - 2.91, az + 2.91, 2))
        main.append(gate.band("inner_arch", v - 0.49, v + 0.24, r - 0.23, r + 0.04, "ab_trim", legs=gate.floor))
        for j in range(7):
            a = 180 * j / 7
            main.append(gate.band("arch_stone", v + 0.33, v + 0.53, r + 0.11, gate.ro + 0.32, PLATES[j % 4], a + 0.68, a + 25.0, 3))
            if j != 3:
                rad = math.radians(a + 12.85)
                mid = gate.P((r + 0.78) * math.cos(rad), v + 0.53, gate.zs + (r + 0.78) * math.sin(rad))
                main.append(BC.bolt("arch_stud", mid, gate.out, 0.24, 0.17, "ab_gilt_b"))
        for side in (-1, 1):
            # Two narrow inlays catch the light down the reveal and break
            # up the pale outside jamb without taking up the passage.
            u = side * (r + 0.8)
            main.append(gate.box("inlay", u - 0.18, u + 0.18, v + 0.35, v + 0.43, gate.floor + 4.89, gate.zs - 1.41, "ab_trim_dk"))
            main.append(gate.box("edge", u - 0.073, u + 0.073, v + 0.42, v + 0.48, gate.floor + 5.01, gate.zs - 1.53, "ab_gilt_a"))
    for s in (-1, 1):
        x = C[0] + s * (A.GATE[0].ri - 0.37)
        main.append(K.box("strip", x - 0.24, x + 0.24, A.DOOR["path_to"] + 0.3, -11.9, 0.25, 0.293, "ab_base_dk"))
        for i in range(5):
            y = -25.86 + i * 3.1
            main.append(K.box("step_mark", x - 0.15, x + 0.15, y, y + 1.22, 0.29, 0.33, "ab_gilt_b"))
    # The window at the very back of the tunnel is seen between the ribs.
    # All solid members sit behind the soldier clearance plane at y = 9.1.
    for i in range(5):
        x = C[0] + 1.53 * (i - 2)
        main.append(K.box("window_frame", x - 0.16, x + 0.16, 9.13, 9.31, 1.5, 6.25, "ab_pole"))
    for z, h in ((1.38, 1.69), (3.77, 0.35), (5.91, 0.38)):
        main.append(K.box("transom", C[0] - 3.4, C[0] + 3.4, 9.12, 9.34, z, z + h, "ab_gate"))
    A.FLAG.update(z0=15.93, h=3.28, strip=0.96, top=20.12)
    A.flags(main, moving, anchors)
    A.lamps(main, moving, anchors)


def plumage(T, name, kind, ctx, cur, rough, metal, W):
    """Etch the central shaft and the stepped bevel on the bronze quills."""
    if name == detail.PAVING:
        return detail.in_shadow(T, ctx, cur, A.DOOR["front"]), rough, metal
    cur, rough, metal = A.surface_extra(T, name, kind, ctx, cur, rough, metal, W)
    if name in ("ae_white", "ae_white_b"):
        light = T.remap(ctx["nrm"].outputs["Z"], -0.18, 0.75, 0.0, 0.13 if DAMAGED else 0.20)
        cur = T.mix(light, cur, T.rgb((0.71, 0.816, 1.0)), "SCREEN")
    if name in PRIMARIES:
        uv = T.nodes.new("ShaderNodeAttribute")
        uv.attribute_name = "feather_uv"
        sep = T.nodes.new("ShaderNodeSeparateXYZ")
        T.links.new(uv.outputs["Vector"], sep.inputs[0])
        t, x, row = sep.outputs["X"], sep.outputs["Y"], sep.outputs["Z"]
        ax = T.opf("ABSOLUTE", x)
        quill = T.mul(T.remap(row, 0.6, 1.0, 0.0, 1.0), T.remap(row, 2.4, 2.0, 0.0, 1.0))
        length = T.mul(quill, T.remap(t, 0.29, 0.67, 0.0, 0.21 if DAMAGED else 0.39))
        ridge = T.remap(ax, 0.16, 0.04, 0.0, 1.0)
        edge = T.remap(T.opf("MAXIMUM", ax, t), 0.9, 0.99, 0.0, 0.58)
        worn = T.mul(length, T.opf("MAXIMUM", ridge, edge))
        cur = T.mix(worn, cur, T.rgb((0.977, 0.709, 0.335)), "SCREEN")
        rough = T.mixf(worn, rough, 0.255)
    return cur, rough, metal


def crest(main, gate):
    """A blue enamel shield with a stepped bronze wing over the troop entrance."""

    def badge(name, points, base, face, material):
        mesh = bmesh.new()
        rings = []
        for lift in (base, face):
            r = gate.ro + lift
            rings.append([tuple(gate.P(u, gate.front - 3.49 + v, gate.zs + math.sqrt(r * r - u * u))) for u, v in points])
        A.rings_solid(mesh, rings)
        return A.new_obj(name, mesh, material)

    outline = [(-1.85, -1.72), (1.85, -1.72), (1.70, 0.62), (0.0, 2.19), (-1.70, 0.62)]
    main.append(badge("shield_bezel", outline, 0.12, 0.69, "ab_gilt_b"))
    inset = [(0.846 * x, 0.85 * y) for x, y in outline]
    main.append(K.house(badge("shield_field", inset, 0.67, 0.79, "HOUSE"), 0.43))
    for sign in (-1, 1):
        for j in range(2):
            end = 1.28 - 0.32 * j
            v = 0.51 * j
            shape = [(0.08, v), (end, v - 1.06), (end - 0.12, v - 0.47), (0.08, v + 0.42)]
            main.append(badge("shield_wing", [(sign * x, y) for x, y in shape], 0.74, 0.90, "ab_gilt_a"))


def fittings(main, anchors):
    # Twin return pipes from the pedestal. Ferrules keep the open elbow
    # joints legible under the wing and lead the eye down to the intake.
    for j in range(2):
        z = 4.65 - j * 0.79
        pipe = [(-5.4, 3.48, z), (-11.32, 0.38, z), (-19.51, 0.38, z), (-21.07, -0.46, z - 0.52), (-21.54, -3.72, 2.67 - 0.65 * j)]
        for p, q in itertools.pairwise(pipe):
            main.append(A.tube("return", p, q, 0.33, "ab_trim_dk", 7))
        for x in (-11.58, -16.12, -19.23):
            main.append(A.tube("ferrule", (x - 0.24, 0.38, z), (x + 0.24, 0.38, z), 0.42, "ab_gilt_b", 8))
    for x in (-12.13, -17.46, -18.18):
        main.append(A.tube("cuff", (x - 0.21, 1.5, 6.2), (x + 0.21, 1.5, 6.2), 1.73, "ab_trim_dk", 12))

    # Bronze ventilation grilles between the piers of the watchtower.
    for az in (45, 75, 105, 135, 165, 195):

        def panel(name, z, height, radius, width, material, az=az):
            section = [(4.68, z), (radius, z), (radius, z + height), (4.68, z + height)]
            return A.ring(name, section, material, 2, (az - width, az + width), (0.38, 32.55))

        main.append(panel("register", 20.82, 3.24, 5.075, 10.77, "ab_trim"))
        main.append(panel("register_well", 21.08, 2.64, 5.13, 9.0, "ab_pit"))
        for j in range(3):
            main.append(panel("louvre", 21.39 + 0.81 * j, 0.26, 5.29, 9.2, "ab_gilt_b"))
        main.append(K.house(panel("enamel", 13.42, 4.88, 5.24, 8.6, "HOUSE"), 0.57))

    if not DAMAGED:
        crest(main, A.GATE[0])

    # Intake slots follow the roof skin between the transverse hoops.
    for gate in A.GATE:
        v = gate.front
        for sign in (-1, 1):
            az = 90 + sign * 32.7
            for j in range(3 if gate.main else 1):
                y = v - 3.21 - j * 3.31
                main.append(gate.band("vent_slot", y - 0.44, y + 0.47, gate.ro, gate.ro + 0.35, "ab_trim_dk", az - 5.7, az + 5.7, 2))
                main.append(gate.band("vent_lip", y + 0.22, y + 0.52, gate.ro + 0.35, gate.ro + 0.48, "ab_gilt_a", az - 5.7, az + 5.7, 2))

    # The walking surface stays flush with the apron. The small inset
    # lights are set into the bronze edge strips outside the footpath.
    for s in (-1, 1):
        x = C[0] + s * (A.GATE[0].ri - 0.37)
        for i in range(4):
            y = -24.21 + 3.1 * i
            if not (DAMAGED and s == 1 and i == 2):
                main.append(K.box("guide", x - 0.13, x + 0.13, y, y + 0.77, 0.296, 0.34, "lamp"))
        for i in range(4):
            y = -26.03 + 3.65 * i
            for j in range(3):
                x = C[0] + s * (A.GATE[0].ri - 1.23 - 0.38 * j)
                main.append(K.box("grip", x - 0.072, x + 0.072, y, y + 1.77, 0.247, 0.293, "ab_trim_dk"))

    # Two small floodlights tucked beneath the wings illuminate the bird
    # from the shoulder of the roof once the night lighting comes on.
    for i, (az, radius) in enumerate(((-58, 0.35), (-141, 0.26))):
        x, y = A.polar(C, 8.28, az)
        main.append(K.cyl("uplight", (x, y), 0.70, 26.31, 27.61, "ab_trim_dk", 8, 0.86))
        main.append(K.cyl("diffuser", (x, y), 0.66, 27.56, 27.71, "lamp", 8))
        anchors.append((f"fx_light_{9 + i}", (x, y, 27.77), radius))


def lights(main, moving, anchors):
    # The shoulder fixtures have their own radii.
    detail.lamp_radii(anchors, 0.50, 0.69)
    fittings(main, anchors)
    detail.lighting(main, moving, {"lamp": ("GLOW_ivory", (1.0, 0.81, 0.49), 1.06), "win_lit": ("GLOW_watch", (1.0, 0.69, 0.34), 0.83)})
    locations = [(20.67, -0.67, 16.31), (7.5, -11.13, 18.54), (-6.85, 7.13, 12.22), (26.4, 13.18, 16.48)]
    detail.fire_points(main, moving, anchors, locations, DAMAGED, "ab_pit", "ab_dark")
    detail.retain(
        main,
        (
            "shield_",
            "window_frame",
            "transom",
            "strip",
            "step_mark",
            "joint",
            "path",
            "kerb",
            "arch_stone",
            "gate_hz",
            "gate_house",
            "eagle_talons_ab_talon",
            "eagle_head_ae_socket",
            "bill_",
        ),
    )


if __name__ == "__main__":
    RK.strip_images = detail.compact_lod
    RK.export_lod = partial(detail.export_lod, kit_lod)
    if "--" in sys.argv and "--lod" not in sys.argv:
        sys.argv.extend(("--lod", "0.31"))
    A.TIP_DUST = 0.143
    A.WORN = (0.992, 0.738, 0.364)
    A.DUSTING.update(ivory=(0.16, 0.44, 0.81), bronze=(0.04, 0.07, 0.0), plume=(0.22, 0.47, 0.0))
    # Short, broad porches leave room for the bird above the lintels.
    # The whole main passage, including the floor and the recessed jambs,
    # uses the same width all the way to the back wall.
    gates = [dict(g, ri=6.12, spring=10.72) if g["main"] else dict(g, ri=5.32, spring=9.60) for g in A.GATES]
    A.GATE = [Portal(i, p) for i, p in enumerate(gates)]
    A.DOOR.update(width=2 * A.GATE[0].ri, spring=A.GATE[0].zs)
    A.POLES = tuple((C[0] + side * (A.GATE[0].ro + 1.22), C[1] - 23.9) for side in (-1, 1))
    A.SCORCH = (
        (20.67, -0.67, 16.31, 9.16),
        (7.5, -11.13, 18.54, 7.64),
        (-6.85, 7.13, 12.22, 9.5),
        (26.4, 13.18, 16.48, 8.26),
        (2.54, 35.0, 30.4, 7.6),
        (-14.4, -5.81, 25.73, 11.8),
        (21.9, 29.0, 29.3, 10.1),
        (12.2, -11.4, 3.9, 6.42),
    )
    detail.covered_paving()
    BC.setup(
        A.KEY,
        [
            ("plinth", foundation),
            ("hall", hall),
            ("portals", entrances),
            ("watch", cupola),
            ("condenser", condenser),
            ("eagle", eagle),
            ("lights", lights),
            ("rubble", A.rubble),
            ("checks", A.check_plan),
        ],
        col={
            "ae_brown": (0.302, 0.146, 0.064), "ae_brown_mid": (0.51, 0.251, 0.105), "ae_brown_lt": (0.712, 0.436, 0.182),
            "ae_beak": (0.68, 0.387, 0.16), "ab_foot": (0.62, 0.348, 0.143),
            "ab_foot_dk": (0.41, 0.211, 0.084), "ab_talon": (0.745, 0.437, 0.175),
        },
        spec={"ae_beak": (0.70, 0.39, "steel"), "ab_talon": (0.76, 0.33, "steel")},
        kind={"ae_beak": "bronze", "ab_talon": "bronze"},
        SURFACE_EXTRA=plumage,
        NODES=dict(A.NODES, fan_0="the horizontal condenser rotor west of the gates"),
        ANCHOR_DOC=dict(
            A.ANCHOR_DOC,
            fx_lintel_0="half width and last covered step of the main vault",
            fx_light_8="duct light",
            fx_light_9="..10: shoulder uplights",
            fx_vent_0="condenser exhaust",
            fx_fire_0="..3: burning roof joints",
        ),
    )
    if DAMAGED:
        A.run_damaged()
    else:
        BC.main()
