"""Reimagined heavy factories. The long assembly floor points SW along the actual rollout.

blender -b --factory-startup --python-exit-code 1 --python tools/models/reimagined_heavy_factory_v3.py -- --house ATREIDES --out DIR
"""

import math
import sys
from itertools import pairwise
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from reimagined_factory import Site, digits, louvres, run
from reimagined_industrial import bilateral, inset, rect

PI = math.pi
SQ = math.sqrt(0.5)
CENTRE = (0, 25.6, 0)
ANGLE = -PI / 4


def xy(x, y):
    return ((x + y) * SQ, 25.6 + (y - x) * SQ)


def pos(x, y, z):
    return (*xy(x, y), z)


# In the bay's frame +X looks down the terrace to the SE, +Y goes into the building.
# Two triangular cuts allow neighbours to use the empty cells at the NW and NE.
SOUTH = [
    (26, -33.4),
    (28.13, -35.28),
    (30.19, -35.28),
    (42.7, -23.01),
    (44.24, -19.86),
    (44.24, 21.11),
    (41.98, 24.03),
    (36.11, 29.24),
    (32.21, 30.81),
    (28.09, 30.81),
    (26, 28.22),
]
WEST = [
    (-26, -33.4),
    (-26, -5.41),
    (-27.46, -5.41),
    (-41.92, -20.3),
    (-42.61, -22.61),
    (-41.82, -24.29),
    (-31.23, -34.88),
    (-28.14, -35.02),
]
NORTH = [
    (-25.96, 5.63),
    (-25.96, 26.26),
    (-11.31, 26.26),
    (-10.93, 29.73),
    (-17.14, 35.86),
    (-26.6, 38.04),
    (-29.22, 37.18),
    (-41.29, 24.17),
    (-41.48, 21.63),
    (-39.79, 19.41),
]


def floor(site, trim, stone):
    g = site.base
    with g.pose(CENTRE, rot=ANGLE):
        # The loading ramp is on the traffic layer, underneath the exiting unit.
        outline = [
            (-26.6, -39.16),
            (-9.13, -57),
            (13.57, -57),
            (27.29, -43.27),
            (27.29, 21.87),
            (-21.54, 21.87),
            (-21.54, -6.31),
            (-26.6, -11.38),
        ]
        g.plate("boot", outline, 0.04, 0.48, bevel=0.13)
        g.plate(
            stone,
            [(-24.32, -39.11), (-8.66, -56.31), (13.09, -56.31), (24.8, -44.11), (24.8, -21.62), (-24.32, -21.62)],
            0.22,
            0.62,
            bevel=0.13,
        )
        for k in range(5):
            y = -20.42 + k * 8.34
            g.box("deck", -21.13, 21.13, y, y + 8.23, 0.29, 0.61)
        g.disc("iron", (0, 0), 18.86, 0.52, 0.67, n=32)
        g.disc(trim, (0, 0), 17.81, 0.61, 0.73, n=32)
        g.disc("deck", (0, 0), 16.7, 0.67, 0.78, n=32)
        g.disc("iron", (0, 0), 8.33, 0.68, 0.81, n=24)
        g.disc("paving", (0, 0), 7.81, 0.75, 0.86, n=24)
        for k in range(16):
            with g.pose(rot=k * PI / 8):
                g.box("steel" if k % 4 else "chalk", 13.1, 14.61, -0.37, 0.37, 0.76, 0.83)
        for s in (-1, 1):
            with g.pose(mirror=s):
                for i in range(5):
                    w = 16.95 if i else 9.79
                    y = -53.7 + 6.46 * i
                    g.box("deck", 0.25, w, y, y + 6.27, 0.55, 0.71)
                    g.box("paving", 0.62, w - 0.45, y + 0.42, y + 5.88, 0.62, 0.75, 0, 0.24)
                g.box("iron", 16.58, 18.16, -45.76, 20.15, 0.42, 0.76)
                g.box("silver", 16.93, 17.33, -45.16, 19.17, 0.73, 0.81)
                g.box(trim, 19.02, 21.34, -41.11, -25.03, 0.44, 0.78, 0.08, 0.56)
                for k in range(13):
                    y = -37.92 + 4.41 * k
                    if s == -1 and -6 < y < 3:
                        continue
                    g.box("gap", 22.13, 24.11, y, y + 4.17, 0.46, 0.74)
                    for j in range(2):
                        g.box("steel", 22.17, 24.06, y + 0.53 + j * 1.91, y + 1.47 + j * 1.91, 0.71, 0.84)
                    if k % 2 == 0:
                        g.box("safety", 18.85, 19.76, y + 0.5, y + 2.67, 0.67, 0.84)
                for y in (-50.71, -44.12):
                    with g.pose((2.53, y, 0.81), rot=0.48):
                        g.box("chalk", -2.81, 2.81, -0.43, 0.43, -0.07, 0.06)


def foundation(site, wall, edge, rim, accent, flared=False):
    b = site.main
    # Hold the garage-facing edges vertical. Slope the earthward faces of the piers.
    for shape in ((NORTH,) if flared else (SOUTH, WEST, NORTH)):

        def contour(t, shape=shape):
            inner = inset(shape, t)
            return [(x if abs(x) <= 26.1 else a, y if abs(x) <= 26.1 else c) for (x, y), (a, c) in zip(shape, inner)]

        def band(z, t, contour=contour):
            return [(x, y, z) for x, y in contour(t)]

        b.loft(
            ["boot", edge, wall, wall, "iron", rim],
            [
                band(0.035, 0.05),
                band(1.48, 0.05),
                band(2.12, 0.34),
                band(14.86, 2.39),
                band(15.71, 2.67),
                band(16.29, 2.67),
                band(16.73, 2.36),
            ],
        )
        b.plate(rim, contour(2.01), 16.61, 17.41, bevel=0.19)
        b.plate(wall, contour(2.83), 17.28, 17.63, bevel=0.14)
        # Recessed reveals along each serviceable wall.
        for i, p in enumerate(shape):
            a, c = shape[i - 1]
            dx, dy = p[0] - a, p[1] - c
            width = math.hypot(dx, dy)
            if width < 12 or abs(a) < 26.15 and abs(p[0]) < 26.15:
                continue
            count = max(1, int((width - 4) // 7.11))
            with b.pose((a, c, 0), rot=math.atan2(dy, dx)):
                for j in range(count):
                    x = 3.12 + (width - 6.24) * (j + 0.5) / count
                    with b.pose((x, 0, 0)):
                        b.plate("iron", [(-0.17, 1.39), (0.75, 1.36), (3.1, 15.92), (2.14, 15.86)], -1.11, 1.11, "x")
                        b.plate(edge, [(-0.29, 1.57), (0.14, 1.5), (2.56, 15.66), (1.98, 15.61)], -0.74, 0.74, "x")
                        b.plate(accent, [(1.41, 12.19), (2.17, 12.24), (2.24, 14.38), (1.81, 14.38)], -0.87, 0.87, "x")
                        b.box("tarnish", -1.27, 1.27, -0.11, 1.49, 1.61, 2.56, 0.092, 0.29)
    # Interior rails and the four markers on the gateposts.
    for s in (-1, 1):
        with b.pose(mirror=s):
            start = -28.42 if flared and s < 0 else -29.42
            for k, y in enumerate((start, -20.62, -10.73, 11.44, 20.53)):
                b.box("boot", 25.69, 29.24, y - 1.37, y + 1.37, 0.12, 3.8, 0.14, 0.56)
                b.box("panel", 25.75, 28.54, y - 0.97, y + 0.97, 2.83, 16.98, 0.16)
                b.box(edge, 25.6, 26.83, y - 0.73, y + 0.73, 4.16, 13.68, 0.09)
                b.box("strip", 25.53, 25.86, y - 0.4, y + 0.4, 7.44, 10.43)
            if flared:
                continue  # the loading drums carry their own lights
            # Raised thresholds for the two gate lamps.
            b.box("iron", 25.77, 29.23, -32.43, -27.09, 2.26, 18.01, 0.26, 0.81)
            b.box(rim, 25.61, 29.51, -32.62, -27.02, 10.96, 17.81, 0.22, 0.38)
            b.box(accent, 25.77, 29.37, -32.91, -29.06, 5.88, 10.64, 0.18)
            for i in range(3):
                with b.pose((27.56, -32.95, 6.99 + 1.28 * i), rot=0.0):
                    b.box(edge, -1.34, 1.34, -0.16, 0.41, -0.38, 0.38, 0.081)
            x, y = 27.67, -30.01
            b.lathe(
                ["iron", "bronze", edge, "panel"],
                (x, y),
                [(17.08, 2.47), (17.96, 2.47), (18.68, 2.14), (19.27, 2.14), (19.72, 1.73)],
                n=16,
            )
            b.lathe(["strip", "strip", rim], (x, y), [(19.67, 1.58), (20.59, 1.58), (21.64, 1.07), (21.94, 0.37)], n=12)
            b.disc(edge, (x, y), 0.51, 21.71, 22.26, n=10)
            site.anchor("light", pos(s * x, y, 20.12), 0.52)


def arc_line(house):
    # Room for a wide, low vehicle, and the tall centre of its cab. A higher crown
    # carries cables and strip lights. Each house uses a different lintel section.
    if house in (1, 3):
        return [
            (0, 33.23),
            (11.09, 33.23),
            (20.55, 28.23),
            (21.71, 26.82),
            (24.12, 23.88),
            (25.28, 20.86),
            (25.91, 18.43),
        ]
    if house == 2:
        return [
            (0, 34.41),
            (4.34, 34.01),
            (9.61, 33.28),
            (15.1, 31.72),
            (19.77, 29.56),
            (21.71, 27.34),
            (24.09, 23.98),
            (25.26, 20.56),
            (25.91, 18.43),
        ]
    if house == 4:
        return [(0, 33.62), (15.71, 33.62), (19.47, 30.23), (21.71, 27.71), (25.9, 22.26), (25.91, 18.43)]
    return [
        (0, 34.34),
        (5.4, 34.14),
        (10.21, 33.38),
        (14.61, 31.96),
        (18.65, 29.83),
        (21.71, 27.21),
        (23.73, 24.31),
        (25.1, 21.56),
        (25.91, 18.43),
    ]


def crossing(site, edge, stone, trim, lamp, *, delivery=False):
    """Vault the exit and tie it back to the north pier above both free map cells."""
    line = arc_line(site.house)
    b = site.main

    def shell(points, top=37.42):
        return points + [(points[-1][0], top), (points[0][0], top)]

    def rib(mat, y, low, hi, width=1, span=line):
        face = [(x, z + low) for x, z in span] + [(x, z + hi) for x, z in span[::-1]]
        b.plate(mat, face, y, y + width, "y")

    for s in (-1, 1):
        with b.pose(mirror=s):
            mid = next(i for i, (x, _) in enumerate(line) if x > 21.5)
            b.plate("iron", shell(line[: mid + 1]), -22.21, 21.7, "y")
            # Split the outside buttresses where the footprint has a notch on the left.
            spans = [(-22.21, -8.21), (8.21, 21.7)] if s < 0 else [(-22.21, 21.7)]
            for y0, y1 in spans:
                b.plate(stone, shell(line[mid:]), y0, y1, "y")
                b.box("iron", 25.67, 28.18, y0, y1, 16.79, 31.43, 0.2, 0.6)
                b.box(edge, 25.55, 28.42, y0 - 0.13, y1 + 0.13, 30.74, 33.63, 0.18, 0.51)
                b.plate(
                    stone, [(24.32, 31.19), (28.52, 31.19), (28.52, 32.33), (25.41, 37.26), (24.32, 37.26)], y0, y1, "y"
                )
            for y in (-20.08, -11.01, 10.43, 19.58):
                b.box("panel", 25.61, 30.24, y - 1.11, y + 1.11, 16.85, 26.34, 0.16, 0.41)
                b.plate(
                    edge,
                    [(25.62, 18), (30.96, 18), (30.96, 19.91), (27.48, 30.78), (25.62, 30.78)],
                    y - 0.63,
                    y + 0.63,
                    "y",
                    0.09,
                )
                b.box(trim, 26.44, 30.21, y - 1.21, y + 1.21, 18.13, 19.37, 0.11)
            # Lintel, recessed gasket and edge lights. The three front bands are built
            # with the same samples as the soffit to keep a clean curve at low zoom.
            rib("panel", -24.71, -0.27, 2.37, 3.21)
            rib(edge, -24.86, 0.02, 2.43, 0.62)
            rib(trim, -25.03, 0.47, 1.58, 0.84)
            rib("gunmetal", -25.19, -0.17, 0.23, 0.62)
            for i, ((x, z), (q, h)) in enumerate(pairwise(line)):
                count = max(1, int((q - x) / 3.76))
                for j in range(count):
                    r = (j + 0.5) / count
                    with b.pose((x + r * (q - x), -24.26, z + r * (h - z)), rot=math.atan2(z - h, q - x), axis="Y"):
                        w = 0.336 * math.hypot(q - x, z - h) / count
                        b.box("panel", -w, w, -0.96, 0.14, 0.12, 1.76, 0.08, 0.19)
                        b.box(lamp, -w + 0.22, w - 0.22, -1.06, -0.6, 0.56, 1.29, 0.061)
            for y in (-11.81, 10.63, 19.55):
                if delivery and site.house == 2:
                    # Preserve the shoulder above the cab. An uninterrupted
                    # arch can simplify to a chord through the clearance.
                    rib("gunmetal", y, -0.56, 0.86, 1.23, line[:3])
                    rib("gunmetal", y, -0.56, 0.86, 1.23, line[2:])
                else:
                    rib("gunmetal", y, -0.56, 0.86, 1.23)
            # Overhead service beams, with worklights facing down into the bay.
            b.box("iron", 12.33, 13.7, -21.24, 21, 30.36, 33.07, 0.15)
            b.box(edge, 11.86, 14.1, -21.15, 21, 30.25, 30.76, 0.08, 0.32)
            for k in range(5):
                y = -18.93 + k * 8.15
                b.box("panel", 11.87, 14.21, y, y + 4.71, 29.48, 30.39, 0.17, 0.48)
                b.box("strip", 12.2, 13.88, y + 0.41, y + 4.27, 29.28, 29.71, 0.072)
            # Split service doors at the rear of the bay.
            back = [(3.12, 25.41), (25.98, 25.41), (26.87, 28.72), (21.88, 30.11), (9.74, 30.11), (6.37, 28.63)]
            b.plate("iron", back, 0.05, 30.55, bevel=0.18)
            b.box("gunmetal", 8.24, 23.66, 25.68, 27.56, 27.84, 33.69, 0.13)
            for i in range(5):
                x = 4.31 + i * 4.17
                b.box("panel", x, x + 3.99, 25.22, 26.31, 1.87, 28.91, 0.083, 0.15)
                b.box(stone, x + 0.65, x + 3.49, 25.11, 25.89, 2.46, 12.37, 0.07)
                b.box(trim, x + 0.36, x + 3.68, 25.04, 25.56, 13.66, 15.71)
                b.box("window", x + 0.37, x + 3.76, 25.08, 25.91, 20.25, 23.64)
                b.box("bronze", x + 1.93, x + 2.17, 25.02, 25.84, 19.59, 24.11)
            # Tie the two sections of the rear wall into the roof.
            b.box("bronze", 9.1, 21.36, 18.83, 26.87, 30, 35.42, 0.22, 1.04)
            b.box("iron", 5.44, 21.9, 19.41, 27.62, 33.29, 37.91, 0.29, 0.49)
            b.plate(
                stone,
                [(0.1, 19.61), (21.41, 19.61), (21.41, 28.43), (7.13, 28.43), (0.1, 21.4)],
                35.67,
                38.17,
                bevel=0.11,
            )
            # Keep hydraulic shafts and shields on the walls around the work floor.
            for y in (-16.35, 13.47):
                with b.pose((26.28, y, 0), rot=-PI / 2):
                    b.box("iron", -4.58, 4.58, -0.332, 0.94, 3.54, 16.91)
                    louvres(b, 0, -0.17, 7.26, 7.63, 5.08, 5, "steel")
                    for i in range(3):
                        x = -3.96 + i * 2.71
                        b.box("panel", x, x + 2.42, -0.424, 0.62, 11.02, 14.61)
                        b.box("window", x + 0.27, x + 2.21, -0.51, 0.29, 11.69, 13.82)
            # The moving elbow folds into the old switchgear recess.
            # Mount a shorter bank next to the rear service doors.
            start, end = (13.45, 25.57) if delivery else (-9.6, 9.63)
            low, high = (12.73, 25.44) if delivery else (-12.91, 12.91)
            modules = (13.58, 19.42) if delivery else (-7.86, -1.62, 4.63)
            b.box("panel", 18.02, 21.13, start, end, 16.21, 29.88, 0.14, 0.82)
            for x in (18.72, 20.23):
                b.rod(edge, (x, low, 17.41), (x, high, 17.41), 0.65)
            for y in modules:
                b.box("iron", 17.71, 18.48, y, y + 5.56, 18.54, 26.61, 0.14)
                b.box(trim, 17.56, 18.36, y + 0.31, y + 5.21, 24.14, 25.52)
                b.box("strip", 17.45, 17.89, y + 1.06, y + 4.46, 21.98, 22.64)
    for x, y, z in [(17.08, -12.63, 9.81), (-18.39, -20.56, 6.21), (15.78, -18.41, 5.74), (-17.2, -4.21, 12.64)]:
        site.anchor("weld", pos(x, y, z), 1)
    for x in (-12.94, 12.94):
        site.anchor("light", pos(x, -17.24, 27.21), 0.89)
    site.anchor("light", pos(1.63, -8.1, 11.43), 0.68)


def workshop(site, skin, rib, edge, accent, glass, light, *, delivery=False):
    """Working faces of the gantry. The doors at the back leave a narrow service passage."""
    b = site.main
    # Lower cladding of the spandrels, cut along the actual curve of the roof.
    for s in (-1, 1):
        with b.pose(mirror=s):
            points = [(x, z + 1.79) for x, z in arc_line(site.house)]
            b.plate(skin, points + [(25.92, 36.98), (0, 36.98)], -23.9, -21.76, "y", 0.084)
            b.box("panel", 18.41, 23.53, -24.12, -22.41, 32.18, 36.99, 0.16, 0.71)
            louvres(b, 20.98, -24.13, 34.61, 4.12, 3.54, 4, edge)
            b.plate(
                rib,
                [(23.4, 29.24), (26.87, 24.09), (28.92, 24.97), (28.92, 36.53), (26.24, 38.04), (23.4, 37.18)],
                -23.14,
                -20.71,
                "y",
                0.21,
            )
            b.plate(
                accent,
                [(24.14, 31.21), (26.96, 27.23), (27.87, 28.09), (27.87, 35.81), (24.14, 35.81)],
                -23.29,
                -22.88,
                "y",
                0.09,
            )
            b.box("strip", 25.51, 26.67, -23.48, -23.17, 30.77, 34.38, 0.09)
            # Narrow catwalks and louvers on the two slices of the rear portal.
            with b.pose((0, 30.14, 0), rot=PI):
                b.box(rib, -22.23, -10.03, -0.39, 1.4, 2.14, 27.82, 0.31, 0.89)
                for k in range(2):
                    z = 3.63 + 9.19 * k
                    louvres(b, -16.13, -0.45, z + 3.13, 9.98, 6.91, 7, edge)
                b.box(accent, -21.49, -10.44, -0.92, 1.09, 19.92, 21.21, 0.14, 0.51)
                for k in range(3):
                    x = -21.67 + k * 3.67
                    b.box("iron", x, x + 3.37, -0.71, 1.22, 21.88, 26.94, 0.18, 0.51)
                    b.box(glass, x + 0.34, x + 2.99, -0.92, 1.08, 22.69, 26.11, 0.1, 0.36)
                    b.box("window" if k == 1 else light, x + 0.75, x + 2.55, -1.03, -0.86, 23, 23.55)
                for x in (-22.53, -9.6):
                    b.box(edge, x - 0.63, x + 0.63, -1.01, 1.59, 2.06, 29.63, 0.18)
                    b.box(rib, x - 0.78, x + 0.78, -1.14, 1.1, 10.76, 14.53, 0.1)
                b.box(rib, -22.81, -9.02, -1.36, 1.74, 27.4, 28.68, 0.17, 0.48)
            # The two folds face one another across the opening.
            b.box(rib, 4.83, 6.29, 25.86, 27.19, 1.78, 29.51, 0.19, 0.61)
            b.box("bronze", 4.66, 6.55, 25.91, 27.13, 13.55, 17.41, 0.12)
            b.box("ice", 4.59, 5.22, 26.16, 26.71, 7.23, 11.38, 0.08)
            with b.pose((0, 28.59, 0), rot=PI):
                b.box(skin, -20.94, -7.03, 0.01, 2.73, 34.31, 38.47, 0.15, 0.13)
                louvres(b, -14, -0.132, 36.63, 12.12, 2.48, 3, rib)
                b.box(edge, -21.86, -6.69, -0.38, 1.13, 37.8, 38.93, 0.16, 0.61)
            # Two loading locks on each flank, with pale teeth above the shutters.
            for y in (-15.62, 14.9):
                with b.pose((28.24, y, 0), rot=PI / 2):
                    b.box(rib, -4.32, 4.32, -0.69, 1.11, 18.42, 30.93, 0.17, 0.38)
                    b.box("gunmetal", -3.73, 3.73, -0.84, 1.49, 18.76, 29.52, 0.11, 0.44)
                    for i in range(2):
                        x = -3.37 + i * 3.42
                        b.box(accent if i % 2 else "shade", x, x + 3.29, -1.04, 1.31, 19.14, 29.18, 0.083, 0.46)
                        b.box(glass, x + 0.38, x + 2.87, -1.11, 0.73, 25.35, 28.16, 0.11, 0.21)
                        b.box("strip", x + 0.5, x + 2.63, -1.21, 0.43, 25.67, 26.28)
                        for k in range(3):
                            b.box(edge, x + 0.53, x + 2.72, -1.19, 0.27, 20.71 + k, 21.14 + k)
                    b.box(edge, -4.03, 4.03, -1.39, 1.44, 29.03, 30.49, 0.18)
            # Inner buttresses continue over the notch in the west wall.
            px = 21.93 if s == -1 else 28.41
            with b.pose((px, 0, 0), rot=PI / 2):
                if delivery and s < 0:
                    # Preserve the cut-out over the neighbouring cell. The
                    # original full-height air grille crossed the slideway.
                    b.box("iron", -10.73, 10.73, .03, 3.39, 27.72, 35.34, .14, .38)
                    b.box(rib, -9.92, 9.92, -.19, 1.91, 28.12, 33.65, .13, .43)
                    louvres(b, 0, -.23, 30.76, 14.1, 3.84, 5, edge)
                    for x in (-8.54, 8.54):
                        b.box("panel", x - .79, x + .79, -.63, 1.06, 28.23, 33.32, .11)
                        b.box(light, x - .53, x + .53, -.68, .33, 29.41, 32.21, .16)
                    for z in (28.33, 33.26):
                        b.rod("bronze", (-11.74, -.32, z), (11.74, -.32, z), .38)
                    continue
                b.box("iron", -10.73, 10.73, 0.03, 3.39, 16.76, 35.34, 0.14, 0.38)
                b.box(rib, -9.92, 9.92, -0.19, 1.91, 17.83, 32.97, 0.13, 0.43)
                louvres(b, 0, -0.23, 23.74, 14.1, 7.04, 8, edge)
                for x in [-8.54, -2.61, 2.61, 8.54]:
                    b.box("panel", x - 0.39, x + 0.39, -0.63, 1.06, 20.15, 31.22, 0.11)
                    b.box(accent, x - 0.53, x + 0.53, -0.68, 0.33, 24.41, 26.21, 0.16)
                for k in range(3):
                    x = -7.79 + k * 5.45
                    b.box(glass, x, x + 4.78, -0.31, 1.24, 28.41, 31.14)
                    b.box(light, x + 0.62, x + 4.04, -0.44, -0.26, 29.21, 30.72)
                b.box(edge, -8.84, 8.84, -0.64, 1.28, 30.91, 31.82, 0.16, 0.4)
                for z in (18.23, 32.26):
                    b.rod("bronze", (-11.74, -0.32, z), (11.74, -0.32, z), 0.38)
    b.box(rib, -19.8, 19.8, 19.2, 21.79, 32.89, 37.13, 0.14)
    b.box("panel", -7.11, 7.11, 21.21, 21.91, 33.32, 37.53, 0.11, 0.48)
    b.box(light, -4.22, 4.22, 21.69, 22.11, 34.19, 35.01, 0.066)


def receiver(b, x, y, z, r, paint, metal, tip, n=16):
    b.lathe(
        ["iron", metal, "panel", metal, paint, paint, paint, metal],
        (x, y),
        [
            (z + r * h, r * w)
            for h, w in (
                (-0.13, 1.04),
                (0.13, 1.08),
                (0.24, 1.01),
                (0.27, 0.93),
                (0.41, 0.914),
                (0.62, 0.85),
                (0.91, 0.67),
                (1.15, 0.42),
                (1.21, 0.19),
            )
        ],
        n=n,
    )
    b.disc(tip, (x, y), 0.17 * r, z + 1.18 * r, z + 1.27 * r, n=10)


def terrace(site, skin, trim, rim, bulb, light):
    """Liquid receiver, accumulator and piping on the three detached terraces."""
    b = site.main
    # Gate watch, above the loading lock.
    x, y = -33.12, -23.72
    receiver(b, x, y, 17.58, 4.76, bulb, rim, trim)
    for i in range(8):
        with b.pose((x, y, 0), rot=math.tau * i / 8):
            b.box("bronze", 3.92, 5.27, -0.32, 0.32, 17.32, 19.5)
            b.box(trim, 4.79, 5.39, -0.27, 0.27, 18.05, 19.01)
    # Landing lamps and the serviceable face on the right, with a large inspection number.
    with b.pose((44.16, 0.33, 0), rot=PI / 2):
        b.plate(
            "iron",
            [(-5.76, 2.1), (5.76, 2.1), (5.76, 12.76), (4.07, 15.46), (-3.82, 15.46), (-5.76, 12.72)],
            -0.2,
            3.24,
            "y",
            0.14,
        )
        b.box(skin, -4.96, 4.96, -0.41, 1.17, 2.31, 13.69, 0.29, 0.57)
        b.box(trim, -4.68, 4.68, -0.52, 0.47, 7.61, 12.83, 0.16, 0.3)
        digits(b, "04", 0, -0.58, 10.22, 0.91)
        louvres(b, 0, -0.44, 4.87, 8.17, 3.12, 4, "tarnish")
        b.box("bronze", -5.04, 5.04, -0.73, 0.62, 12.76, 13.92, 0.1, 0.3)
        b.box("strip", -2.67, 2.67, -0.91, -0.16, 12.71, 13.13)
    for j in range(4):
        y = -15.43 + 11.47 * j
        b.disc("iron", (41.28, y), 0.96, 16.71, 17.94, n=10)
        b.disc("gold", (41.28, y), 0.86, 17.7, 18.14, n=10)
        b.disc(light, (41.28, y), 0.64, 18.04, 18.66, n=10)
    x, y = 35.1, -13.21
    receiver(b, x, y, 17.51, 5.47, bulb, trim, "bronze", 20)
    b.disc(trim, (x, y), 5.87, 18.45, 19.38, n=20)
    b.disc("iron", (x, y), 1.44, 24.35, 24.72, n=12)
    b.disc("window", (x, y), 0.92, 24.61, 25.09, n=12)
    # An insulated horizontal receiver seated on two collars.
    with b.pose((35.43, 12.64, 21.64)):
        b.lathe(
            ["bronze", skin, skin, skin, trim, "iron", trim, skin, skin, skin, "bronze"],
            (0, 0),
            [
                (-9.01, 0.89),
                (-8.81, 1.78),
                (-7.3, 3.25),
                (-6.27, 3.63),
                (-1.6, 3.63),
                (-1.17, 3.83),
                (1.17, 3.83),
                (1.6, 3.63),
                (6.27, 3.63),
                (7.3, 3.25),
                (8.81, 1.78),
                (9.01, 0.89),
            ],
            "y",
            18,
        )
        for t in (4.39, -4.39):
            b.disc(rim, (0, 0), 3.89, t - 0.41, t + 0.41, "y", 18)
            b.box("iron", -3.57, 3.57, t - 0.86, t + 0.86, -4.61, -2.16, 0.24, 0.31)
            for s in (-1, 1):
                with b.pose(mirror=s):
                    b.box("tarnish", 3.26, 3.86, t - 0.63, t + 0.63, -1.23, 1.31, 0.11)
                    b.box("brass", 3.58, 4.02, t - 0.27, t + 0.27, -0.62, 0.62)
        b.disc("panel", (0, 0), 1.71, -9.41, -8.53, "y", 14)
        b.disc(trim, (0, 0), 1.34, -9.67, -9.03, "y", 12)
    for i in range(2):
        y = -22.59 - i * 1.72
        site.tube(
            "bronze" if i else "copper",
            [
                (28.86, y, 17.4),
                (28.86, y, 19.11),
                (32.42, y, 19.11),
                (34.13 + i * 1.31, y + 1.43, 19.11),
                (34.13 + i * 1.31, -17.18, 19.11),
            ],
            0.43,
        )
    site.tube("bronze", [(35.43, 3.31, 21.59), (35.43, 1.72, 21.59), (35.43, 0.68, 20.54), (35.43, 0.68, 17.48)], 0.62)
    for i in range(3):
        site.tube(
            "copper" if i == 0 else "tarnish",
            [
                (32.81 + i * 1.71, 18.38, 20.67),
                (32.81 + i * 1.71, 23.96 + i * 1.08, 20.67),
                (29.53 + i * 1.71, 27.28 + i * 1.08, 20.67),
                (20, 27.28 + i * 1.08, 20.67),
            ],
            0.34,
        )
    # The north exciter and its two armoured conduits to the rear wall.
    receiver(b, -29.66, 25.52, 17.61, 5.17, skin, rim, trim)
    for x in (-34.16, -35.89):
        site.tube("tarnish", [(x, 21.4, 17.13), (x, 21.4, 19.71), (x + 3.72, 25, 19.71)], 0.46)
    b.box("iron", -28.74, -21.03, 29.24, 34.06, 17.29, 20.33, 0.18, 0.82)
    louvres(b, -24.99, 31.64, 20.34, 6.37, 3.68, 5, rim, roof=True)


def cylinder_cap(b, x, y, z, r, skin, ring, rib, paint, house, n=28):
    """Segmented ceramic heat shield with a recessed central hatch and retaining collars."""
    a = 1.04 if house == 2 else 0.95 if house == 3 else 0.877

    def profile(h, w):
        return z + h * r * a, r * w

    plates = [
        (0.143, 0.967),
        (0.264, 0.961),
        (0.47, 0.912),
        (0.652, 0.825),
        (0.792, 0.699),
        (0.915, 0.543),
        (0.991, 0.356),
        (1.008, 0.204),
    ]
    b.lathe(
        ["gunmetal", rib, "iron", ring, ring, rib],
        (x, y),
        [
            profile(h, w)
            for h, w in (
                (-0.09, 1.14),
                (0.02, 1.14),
                (0.118, 1.06),
                (0.153, 1.06),
                (0.242, 1.06),
                (0.28, 0.984),
                (0.292, 0.91),
            )
        ],
        n=n,
    )
    b.lathe([skin] * 4 + [paint] * 3, (x, y), [profile(h, w) for h, w in plates], n=n)
    # Broad rebated ribs stop at the retaining ring. The crown has its own dark gasket.
    for i in range(10):
        with b.pose((x, y, z), rot=math.tau * i / 10):
            rings = []
            for h, w in plates[1:]:
                w = w * r
                z0 = h * r * a
                bwidth = 0.19 if house == 0 else 0.312
                rings.append(
                    [
                        (w - 0.24, -bwidth, z0 - 0.12),
                        (w + 0.11, -bwidth, z0 + 0.086),
                        (w + 0.11, bwidth, z0 + 0.086),
                        (w - 0.24, bwidth, z0 - 0.12),
                    ]
                )
            b.loft(rib, rings)
            b.box("panel", 0.96 * r, 1.096 * r, -0.63, 0.63, 0.089 * r, 0.241 * r)
            b.box("silver", 1.074 * r, 1.119 * r, -0.34, 0.34, 0.12 * r, 0.187 * r)
            if house in (1, 3):
                b.box("sodium", 1.106 * r, 1.136 * r, -0.22, 0.22, 0.148 * r, 0.174 * r)
    top = z + r * a
    b.disc(rib, (x, y), 0.338 * r, top - 0.3, top + 0.171, n=18)
    b.disc("panel", (x, y), 0.261 * r, top + 0.063, top + 0.46, n=16)
    b.disc("iron", (x, y), 0.19 * r, top + 0.42, top + 0.68, n=12)
    b.disc(rib, (x, y), 0.116 * r, top + 0.61, top + 0.83, n=12)


def clerestory(site, plinth, metal, skin, trim, glass, lamp, roof):
    """Banded clerestory, with deep bays to either side of the central work floor."""
    b = site.main

    # Stay inside the neck of the building. Only the end piers and the support
    # at the east shoulder project beyond the centre section of the span.
    def level(w, y, a):
        return [(x, d, a) for x, d in rect(-w, w + 2.01, -y, y - 3.31, 2.88)]

    b.loft(
        [plinth, metal, plinth, glass, metal, skin, roof],
        [
            level(21.3, 23.41, 36.16),
            level(21.86, 23.89, 37.31),
            level(21.86, 23.89, 38.01),
            level(20.27, 22.72, 38.41),
            level(20.82, 23.01, 42.84),
            level(21.54, 23.73, 43.31),
            level(21.91, 24.05, 44.34),
            level(21.76, 23.84, 45.21),
        ],
    )
    b.box(roof, -20.71, 22.74, -22.79, 19.36, 44.96, 45.52, 0.17, 2.69)
    for s in (-1, 1):
        with b.pose(mirror=s):
            for i in range(3):
                x = 4.01 + i * 6.43
                b.plate(
                    metal,
                    [(x - 2.91, 37.63), (x + 2.91, 37.63), (x + 2.91, 41.64), (x + 2.11, 43.52), (x - 2.41, 43.52)],
                    -23.62,
                    -21.59,
                    "y",
                    0.14,
                )
                b.box(glass, x - 2.32, x + 2.17, -23.86, -22.44, 38.44, 42.37, 0.11, 0.46)
                b.box(lamp, x - 1.92, x + 1.86, -23.93, -22.62, 38.91, 40.44, 0.084)
                b.box(plinth, x - 2.61, x + 2.38, -24.12, -22.04, 40.38, 40.76)
                b.box(metal, x - 0.18, x + 0.18, -24.16, -21.64, 38.24, 42.79)
                b.box(skin, x + 2.11, x + 3.57, -24.36, -21.96, 37.11, 44.5, 0.14, 0.42)
                b.box(trim, x + 2.27, x + 3.39, -24.44, -21.96, 41.39, 43.18)
            # Deep jamb with an outward leaning face.
            b.plate(
                skin,
                [(19.47, 35.81), (26.87, 34.37), (26.19, 40.31), (22.68, 44.13), (19.27, 44.13)],
                -23.19,
                -17.29,
                "y",
                0.22,
            )
            b.plate(
                trim,
                [(20.43, 36.96), (25.91, 36.18), (25.14, 40.03), (22, 43.46), (20.43, 43.46)],
                -23.41,
                -21.36,
                "y",
                0.12,
            )
            b.plate(
                metal,
                [(20.86, 37.56), (24.65, 37.24), (24.1, 39.46), (21.71, 42.04), (20.86, 42.04)],
                -23.61,
                -22.79,
                "y",
            )
            # The west face is set back at the notch, aligned with the inner wall.
            px = 21.12 if s < 0 else 23.39
            with b.pose((px, -1.47, 0), rot=PI / 2):
                for i in range(6):
                    x = -17.22 + i * 5.8
                    b.box(metal, x, x + 0.83, -0.62, 1.65, 37.6, 43.69)
                    b.box(glass, x + 1.16, x + 5.52, -0.37, 1.64, 38.08, 42.99, 0.1)
                    b.box(lamp if i % 2 else "slate", x + 1.51, x + 5.14, -0.48, 0.67, 39.01, 41.19)
                    b.box(metal, x + 3.04, x + 3.33, -0.59, 0.66, 38.43, 42.57)
                    b.box(trim, x + 1.19, x + 5.56, -0.63, 1.09, 41.79, 42.99)
                b.box(metal, -17.94, 18.42, -0.726, 1.4, 42.87, 44.38, 0.14, 0.66)
    # Upper band over the north loading vents.
    with b.pose((0, 20.37, 0), rot=PI):
        b.box(metal, -20.11, 19.34, -0.53, 1.71, 37.31, 44.39, 0.24, 0.63)
        for k in range(4):
            x = -14.4 + k * 9.52
            b.box(skin, x - 4.32, x + 4.32, -0.91, 1.76, 38.1, 43.59, 0.17, 0.42)
            louvres(b, x, -0.92, 40.89, 7.01, 3.8, 4, plinth)
            b.box(trim, x - 2.42, x + 2.42, -1.08, -0.63, 42.83, 43.68)
    b.box(metal, -20.42, 20.42, -24.93, -21.94, 43.33, 44.64, 0.18, 0.84)
    b.box(trim, -19.81, 19.81, -25.13, -23.04, 43.74, 44.23, 0.1, 0.54)


def stack(site, x, y, base, top, r, clad, rib):
    b = site.main
    b.box("panel", x - 1.37 * r, x + 1.37 * r, y - 1.37 * r, y + 1.37 * r, base - 0.65, base + 1.49, 0.21, 0.76)
    b.box(rib, x - 1.29 * r, x + 1.29 * r, y - 1.29 * r, y + 1.29 * r, base + 1.2, base + 2.53, 0.22, 0.55)
    b.lathe(
        ["iron", rib, clad, "bronze", clad, rib, "gunmetal", "iron", "gap"],
        (x, y),
        [
            (base + 1.72, r * 1.14),
            (base + 3.1, r * 1.14),
            (base + 3.69, r),
            (top - 5.3, 0.878 * r),
            (top - 4.92, 0.938 * r),
            (top - 2.21, 0.946 * r),
            (top - 1.71, 1.069 * r),
            (top, 1.07 * r),
            (top, 0.772 * r),
            (top - 2.33, 0.72 * r),
        ],
        n=20,
        loop=False,
    )
    for z in (base + 4.72, top - 5.09, top - 1.48):
        b.disc("iron", (x, y), r * 1.096, z - 0.35, z + 0.33, n=18)
        b.disc(rib, (x, y), r * 1.136, z - 0.23, z + 0.09, n=18)
    b.lathe("gap", (x, y), [(top - 1.11, r * 0.79), (top - 0.96, r * 0.81)], n=18)
    site.anchor("flue", pos(x, y, top + 0.22), 1)


def upper_works(b, face, rim, belt):
    """High insulated gallery under the two domes, stepped above the machinery roof."""
    b.box(face, -21.74, 1.33, -22.89, 19.91, 44.37, 52.13, .32, 1.66)
    b.box(rim, -21.98, 1.57, -23.11, 20.09, 50.93, 51.82, .13, 1.73)
    with b.pose((1.33, -1.68, 0), rot=PI / 2):
        for i in range(4):
            x = -17.42 + 9.18 * i
            b.box("tarnish", x - .26, x + 8.19, -.46, .74, 45.42, 50.94, .18, .61)
            b.box(belt, x, x + 7.93, -.67, .57, 46, 50.63, .11, .33)
            b.box(rim, x + 1.38, x + 6.62, -.88, .22, 46.14, 46.59)
    for i in range(3):
        x = -19.13 + i * 6.37
        b.box(face, x, x + 5.94, -23.54, -22.52, 44.86, 51.07, .19, .45)
        b.box(belt, x + .24, x + 5.71, -23.73, -23.07, 45.24, 46.59, .08)
        for k in range(3):
            b.box(rim, x + .89, x + 5.08, -23.78, -23.03, 47.18 + .97 * k, 47.79 + .97 * k, .085)
    for y in (-15.46, -5.3, 4.86, 15.02):
        b.box(rim, -22.16, -21.12, y - .61, y + .61, 43.82, 51.33, .13)
        b.box(face, -22.4, -21.29, y - .91, y + .91, 45.17, 49.13, .12)


def duke(site):
    b = site.main
    clerestory(site, "iron", "bronze", "ivory", "enamel", "glass", "window", "ivory")
    # Split the upper floors into a high pale vault block and a lower machine terrace.
    upper_works(b, "porcelain", "ivory", "enamel")
    with b.pose((0, 0, 6.9)):
        b.box("tarnish", -21.84, 0.73, -22.41, 19.41, 44.82, 46.6, 0.24, 2.1)
        b.box("porcelain", -21.78, 0.53, -22.31, 19.21, 46.48, 47.26, 0.19, 2.29)
        b.box("bronze", -1.02, 1.06, -22.67, 18.86, 45.21, 47.72, 0.23, 0.49)
        for i, (y, r) in enumerate(((-11.59, 8.64), (8.44, 9.42))):
            x = -10.89
            cylinder_cap(b, x, y, 47.21, r, "chalk" if i else "porcelain", "enamel", "ivory", "chalk", 0)
            for s in (-1, 1):
                b.box(
                    "iron", x + s * (r - 0.55) - 0.71, x + s * (r - 0.55) + 0.71, y - 4.1, y + 4.1, 46.23, 48.08, 0.14, 0.67
                )
    # Symmetrical keel, with two pairs of wing feathers over the lit shutters.
    b.plate(
        "bronze", [(-4.81, 43.89), (-3.56, 39.43), (0, 35.87), (3.56, 39.43), (4.81, 43.89)], -25.89, -21.72, "y", 0.19
    )
    b.plate(
        "enamel", [(-4.14, 43.26), (-2.87, 39.74), (0, 36.57), (2.87, 39.74), (4.14, 43.26)], -26.19, -25.23, "y", 0.14
    )
    for s in (-1, 1):
        with b.pose(mirror=s):
            for i in range(2):
                z = 42.31 - 1.27 * i
                b.plate(
                    "ivory",
                    [(0.16, z - 1.72), (0.24, z - 0.81), (2.93 - 0.54 * i, z + 0.02), (2.34 - 0.43 * i, z - 0.8)],
                    -26.41,
                    -25.72,
                    "y",
                )
            b.plate("enamel", [(3.43, 36.12), (14.16, 33.96), (18.52, 36.83), (3.86, 37.57)], -25.19, -23.32, "y", 0.06)
            b.box("brass", 5.21, 17.92, -25.46, -24.12, 36.39, 36.93, 0.074)
    # Copper recuperator, two heavy utility pipes and the lift at the uphill corner.
    stack(site, 17.72, 13.71, 45.11, 68.63, 3.06, "copper", "tarnish")
    b.box("tarnish", 1.01, 12.76, 8.74, 19.18, 45.19, 55.83, 0.34, 1.14)
    b.box("bronze", 0.74, 13.19, 8.34, 19.63, 46.18, 48.26, 0.11, 0.73)
    b.box("ivory", 1.11, 12.75, 8.12, 19.84, 52.67, 55.81, 0.26, 0.81)
    b.box("gunmetal", 0.75, 12.94, 7.99, 19.87, 55.53, 56.53, 0.14, 0.44)
    b.box("brass", 0.54, 13.04, 7.64, 20.07, 56.31, 56.98, 0.14, 0.56)
    b.box("panel", 1.48, 12.06, 8.66, 18.98, 56.73, 57.22, 0.11, 0.49)
    b.box("enamel", 1.56, 12.28, 7.98, 10.96, 48.21, 52.72, 0.12, 0.43)
    louvres(b, 6.81, 7.94, 50.51, 7.92, 3.39, 4, "tarnish")
    for x in (2.27, 5.63, 8.96):
        b.box("glass", x, x + 2.68, 7.91, 20.02, 52.92, 55.04, 0.21, 0.23)
        b.box("strip", x + 0.37, x + 2.31, 7.73, 20.07, 53.35, 54.44)
    digits(b, "11", 6.91, 7.54, 50.49, 0.62)
    for x in (3.26, 5.74, 8.16):
        b.box("iron", x - 0.78, x + 0.78, 10.17, 17.67, 57.13, 57.63, 0.19, 0.28)
        b.box("bronze", x - 0.48, x + 0.48, 10.92, 16.91, 57.61, 58.09, 0.12)
    # Ceramic manifold between the dome block and the rotating fans.
    b.box("enamel", 1.61, 12.93, -14.27, 6.05, 45.13, 47.18, .25, 2.24)
    b.box("bronze", 2.37, 12.13, -13.91, 5.21, 46.92, 48.26, .21, 2.34)
    with b.pose((7.27, -4.46, 47.67), rot=-PI / 2, axis="X"):
        b.lathe(
            ["bronze", "enamel", "porcelain", "porcelain", "ivory", "enamel", "ivory", "porcelain", "bronze"],
            (0, 0),
            [(-9.03, 1.23), (-8.96, 2.74), (-8.41, 3.69), (-7.16, 4.23), (-6.14, 4.51),
             (-.42, 4.51), (.42, 4.51), (6.28, 4.51), (7.14, 4.39), (8.44, 3.12)],
            n=24,
        )
        for y in (-5.61, 5.71):
            b.disc("enamel", (0, 0), 4.68, y - .64, y + .64, n=24, bevel=.12)
        b.disc("brass", (0, 0), 1.71, -9.34, -8.67, n=16, bevel=.11)
    b.box("bronze", 1.17, 13.46, -20.71, -14.26, 45.21, 46.44, 0.22, 0.93)
    for i in range(3):
        x = 2.01 + i * 3.71
        b.box("enamel", x, x + 3.19, -20.18, -15.17, 46.33, 46.88, 0.18, 0.55)
        b.box("strip", x + 0.56, x + 2.71, -20.32, -19.23, 46.21, 46.86)
    for r in (0, 1):
        y = -20.71 - 2 * r
        site.tube(
            "copper",
            [
                (16.71 + r * 1.72, 13.31, 49),
                (21.63 + r * 1.77, 13.31, 49),
                (22.66 + r * 1.81, 12.21, 48.16),
                (22.66 + r * 1.81, 10.7, 43.19),
                (22.66 + r * 1.81, 5.64, 43.19),
                (22.66 + r * 1.81, 3.52, 41.01),
                (22.66 + r * 1.81, 3.52, 32.14),
                (27.31, 3.52, 32.14),
            ],
            0.69,
        )
        site.tube(
            "bronze" if r else "copper",
            [
                (18.21, y, 39.69),
                (18.21, y, 45.84),
                (18.21, y + 1.18, 47.14),
                (12.48, y + 1.18, 47.14),
                (10.31, -17.29, 46.51),
            ],
            0.49,
        )
    with b.pose((0, 20.18, 0), rot=PI):
        louvres(b, -6.8, -0.01, 50.43, 8.74, 2.85, 4, "copper")
        b.box("enamel", -11.82, -1.89, -0.29, 1.11, 48.26, 48.91, 0.14)
    b.box("bronze", 11.92, 16.93, 10.64, 15.14, 49.34, 50.03, 0.12)
    for x in (3.04, 7.19, 11.39):
        site.tube("bronze", [(x, 9.27, 47.51), (x, 6.17, 47.51), (x, 5.26, 46.84), (x, 5.26, 44.93)], 0.47)
    site.anchor("light", pos(1.13, -26.44, 40.31), 0.48)


def atreides(site):
    floor(site, "inlay", "apron")
    with site.main.pose(CENTRE, rot=ANGLE):
        foundation(site, "ivory", "tarnish", "chalk", "enamel")
        crossing(site, "bronze", "ivory", "enamel", "strip")
        workshop(site, "ivory", "tarnish", "brass", "enamel", "glass", "cool")
        terrace(site, "ivory", "inlay", "steel", "porcelain", "ice")
        duke(site)
    for y in (-12.87, -2.62):
        site.fan(*pos(17.91, y, 45.56), 4.47, "iron", "bronze")
    site.mast(*pos(11.02, 16.67, 57.26), 9.16, wind=True)


def foundry_top(site, imperial):
    b = site.main
    # The forge has a heavy edge-on heat shield, a double row of service ducts
    # and two large ribbed accumulator bells. The Imperial variant adds a gilt collar.
    frame = "bronze" if imperial else "gunmetal"
    edge = "gold" if imperial else "brass"
    armour = "ivory" if imperial else "smoke"
    light = "ice" if imperial else "sodium"
    clerestory(site, "gunmetal", frame, armour, "enamel", "slate" if imperial else "wine", light, "panel")
    upper_works(b, "quartz" if imperial else "ash", edge, "quartz")
    with b.pose((0, 0, 6.2)):
        b.box(frame, -22.01, 2.11, -23.48, 20.44, 44.31, 46.94, 0.27, 2.09)
        b.box(edge, -21.89, 2.27, -23.27, 20.26, 46.13, 46.96, 0.21, 1.73)
        b.box("panel", -21.61, 1.68, -22.73, 19.74, 46.88, 47.51, 0.27, 1.67)
        for k, (y, r) in enumerate(((-11.98, 9.21), (8.88, 9.57))):
            x = -9.92
            cylinder_cap(
                b,
                x,
                y,
                47.3,
                r,
                "enamel" if imperial else "inlay",
                edge,
                "bronze" if imperial else "iron",
                "enamel",
                site.house,
                30,
            )
            for j in range(5):
                angle = math.tau * j / 5
                with b.pose((x, y, 47.4), rot=angle):
                    b.plate(
                        frame,
                        [
                            (r * 0.98, 0.68),
                            (r * 1.22, 0.31),
                            (r * 1.22, 1.76),
                            (r * 1.08, 3.04),
                            (r * 0.778, 5.86),
                            (r * 0.667, 5.74),
                        ],
                        -0.67,
                        0.67,
                        "y",
                    )
                    b.box(edge, r * 1.1, r * 1.26, -0.37, 0.37, 0.73, 1.41)
    # A saddle projecting over the rear wall, under twin exhaust stacks of different height.
    b.box("iron", 2.14, 22.69, 7.63, 20.71, 44.69, 47.31, 0.27, 1.19)
    b.box(frame, 2.11, 22.71, 7.41, 20.79, 46.33, 48.36, 0.27, 1.01)
    b.box(edge, 2.01, 22.96, 7.22, 20.87, 47.47, 48.45, 0.16, 1.04)
    b.box("enamel", 3.42, 21.91, 7.05, 9.98, 45.83, 47.36, 0.11, 0.73)
    for i, (x, y, r, h) in enumerate(((7.72, 14.18, 3.76, 71.62), (17.31, 14.04, 3.12, 66.87))):
        stack(site, x, y, 48.17, h, r, frame if imperial else "tarnish", edge if imperial else "gunmetal")
        for j in range(5):
            with b.pose((x, y, 0), rot=math.tau * j / 5):
                b.box("gunmetal", r * 0.76, r * 1.03, -0.44, 0.44, 51.42, h - 2.37)
                b.box(edge, r * 0.99, r * 1.08, -0.24, 0.24, 53.42, h - 3.22)
        site.tube(edge, [(x, 10.36, 51.42), (x, 8.51, 51.42), (x, 6.74, 49.74), (x, 6.74, 44.93)], 0.62)
    b.box("iron", 2.57, 22.53, -21.21, 6.97, 44.68, 46.53, 0.29, 1.48)
    b.box("quartz", 3, 22, -20.71, 6.58, 46.47, 47.02, 0.16, 1.21)
    # Three diagonal chevrons break up the heat exchanger beside the pair of impellers.
    for j in range(3):
        y = -16.72 + j * 8.01
        b.box("gunmetal", 3.78, 10.54, y - 3.69, y + 3.69, 46.71, 47.59, 0.18, 0.58)
        louvres(b, 7.09, y, 47.58, 5.44, 5.87, 5, "bronze" if imperial else "steel", roof=True)
        for sign in (-1, 1):
            with b.pose((7.13, y, 0), mirror=sign):
                b.plate("enamel", [(0, -2.36), (2.93, -0.62), (2.91, 1.03), (0, -0.59)], 47.77, 48.48, bevel=0.069)
    for s in (-1, 1):
        with b.pose(mirror=s):
            for i in range(3):
                x = 2.28 + i * 6.37
                # Suspended shields, angled into the work lights.
                b.plate(
                    "gunmetal",
                    [(x, 42.22), (x + 0.27, 41.4), (x + 3.39, 41.4), (x + 3.85, 42.21), (x + 3.85, 46.19), (x, 46.19)],
                    -25.93,
                    -22.48,
                    "y",
                    0.14,
                )
                b.box("inlay", x + 0.27, x + 3.55, -26.02, -23.21, 41.87, 46.14, 0.11, 0.23)
                b.box("shade", x + 0.65, x + 3.19, -26.16, -25.34, 42.66, 44.22, 0.11, 0.26)
                b.box(edge, x + 0.42, x + 3.44, -26.13, -24.12, 45.16, 45.69)
            b.box("enamel", 0.16, 17.26, -25.23, -22.09, 36.57, 38.17, 0.23, 0.49)
            b.box(edge, 0.37, 16.38, -25.47, -22.56, 36.71, 37.14, 0.08)
            b.plate(
                frame,
                [(19.61, 36.97), (20.51, 34.21), (26.87, 30.96), (27.79, 38.86), (23.16, 45.02), (19.61, 45.02)],
                -24.08,
                -20.11,
                "y",
                0.17,
            )
            b.plate(
                "enamel",
                [(20.71, 37.42), (24.89, 34.82), (25.93, 38.02), (22.81, 43.72), (20.71, 43.72)],
                -24.31,
                -22.14,
                "y",
                0.14,
            )
            for i in range(3):
                b.box("iron", 21.17, 23.98 - i * 0.32, -24.56, -22.79, 37.49 + 1.26 * i, 38.13 + 1.26 * i)
            # Hanging skirt, visible from the back and the sides.
            with b.pose((21.03 if s < 0 else 24.36, 0, 0), rot=PI / 2):
                for i in range(4):
                    x = -15.82 + i * 8.57
                    b.plate(
                        frame,
                        [(x, 36.42), (x + 2.86, 33.23), (x + 5.73, 36.42), (x + 5.73, 43.61), (x, 43.61)],
                        -0.91,
                        1.91,
                        "y",
                        0.19,
                    )
                    b.box("enamel", x + 0.47, x + 5.14, -1.06, 1.46, 36.77, 42.83, 0.12, 0.43)
                    b.box(light, x + 1.19, x + 4.49, -1.14, -0.46, 37.45, 38.11, 0.07, 0.17)
                    for k in range(3):
                        b.box("shade", x + 1.08, x + 4.44, -1.18, 0.81, 39.16 + k, 39.65 + k)
            # A plated abutment at either side of the door.
            b.box(frame, 26.01, 30.43, -35.49, -29.22, 2.46, 15.77, 0.27, 0.68)
            b.box("enamel", 26.39, 29.92, -35.74, -32.19, 4.27, 14.71, 0.16, 0.51)
            for k in range(3):
                b.box(edge if imperial else "panel", 26.69, 29.55, -35.93, -33.76, 6.1 + 2.02 * k, 6.97 + 2.02 * k)
            b.box(light, 26.79, 29.48, -36.04, -34.54, 12.76, 13.43)
    b.box(edge, 21.94, 24.21, -18.54, 14.42, 43.72, 44.82, 0.12, 0.43)
    for k in range(3):
        y = -13.21 + k * 10.48
        b.box("enamel", 22.01, 25.61, y - 3.97, y + 3.97, 44.38, 45.21, 0.11, 0.73)
    if not imperial:
        # A low cast keystone between two sweeping horns.
        b.plate(
            "panel",
            [(-3.62, 42.27), (-1.6, 36.35), (1.6, 36.35), (3.62, 42.27), (3.08, 44.03), (-3.08, 44.03)],
            -26.44,
            -22.01,
            "y",
            0.17,
        )
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.plate(
                    edge,
                    [(0.24, 40.34), (1.71, 40.38), (3.92, 42.09), (4.36, 44.93), (2.54, 42.71), (0.68, 42.48)],
                    -26.69,
                    -26.04,
                    "y",
                )
                b.plate("sodium", [(0.54, 39.95), (2.02, 40.16), (1.48, 39.21), (0.49, 39.33)], -26.91, -26.23, "y")
        b.box("enamel", -0.95, 0.95, -26.76, -26.01, 37.41, 39.43, 0.18)
        b.box("tarnish", -1.27, 1.27, -26.94, -26.42, 37.33, 37.95, 0.11)
    site.anchor("light", pos(1.71, -25.71, 37.81), 0.41)


def forge(site):
    imperial = site.house == 3
    floor(site, "enamel", "paving")
    with site.main.pose(CENTRE, rot=ANGLE):
        foundation(site, "ash", "ivory" if imperial else "bone", "brass" if imperial else "steel", "enamel")
        crossing(site, "bronze" if imperial else "iron", "quartz", "enamel", "strip" if imperial else "sodium")
        workshop(
            site,
            "quartz",
            "gunmetal",
            "brass" if imperial else "steel",
            "enamel",
            "slate" if imperial else "wine",
            "strip" if imperial else "sodium",
        )
        terrace(site, "bone", "brass" if imperial else "inlay", "tarnish", "ivory" if imperial else "quartz", "strip")
        foundry_top(site, imperial)
        if imperial:
            regalia(site)
    for y in (-14.24, -3.48):
        site.fan(*pos(16.27, y, 47.03), 4.86, "smoke", "brass" if imperial else "bronze")
    site.mast(*pos(20.64, 8.37, 48.39), 8.36)


def regalia(site):
    """The mobile court uses the forge chassis. Put its heraldry above the bay, clear of the road."""
    b = site.main
    # A shallow sculpted lion boss, flanked by fluted inlays.
    with b.pose((0, -26.49, 41.49)):
        shield = bilateral([(0.62, -5.7), (4.63, -3.01), (5.92, 1.81), (5, 5.17), (1.72, 6.11)])
        b.plate("bronze", shield, -0.63, 3.54, "y", 0.22)
        b.plate("gold", inset(shield, 0.27), -0.81, 0.29, "y", 0.11)
        b.plate("smoke", inset(shield, 0.59), -0.95, 0.29, "y", 0.11)
        b.plate("enamel", inset(shield, 0.87), -1.11, 0.29, "y", 0.11)
        for s in (-1, 1):
            with b.pose(mirror=s):
                for i in range(3):
                    x = 1.04 + i * 1.04
                    z = 3.87 - 0.68 * i
                    b.plate(
                        "brass" if i == 1 else "gold",
                        [
                            (x - 0.52, -2.16),
                            (x - 0.56, z),
                            (x + 0.54, z + 1.11),
                            (x + 1.13, z - 0.97),
                            (x + 0.33, -3.27),
                        ],
                        -1.54 - i * 0.13,
                        -0.42,
                        "y",
                        0.098,
                    )
                b.plate(
                    "gold",
                    [(1.94, 1.43), (2.19, 3.27), (3.62, 3.91), (3.81, 2.38), (3.07, 0.59)],
                    -2.01,
                    -1.13,
                    "y",
                    0.14,
                )
                b.plate("bronze", [(2.42, 2.13), (3.36, 3.16), (3.29, 1.67)], -2.14, -1.63, "y")
        b.loft(
            ["brass", "gold", "brass"],
            [
                [
                    (x * w, y, z * h + shift)
                    for x, z in bilateral([(0.36, -2.67), (1.84, -1.26), (2.76, 0.46), (2.31, 2.42), (0.91, 3.04)])
                ]
                for w, h, y, shift in [
                    (1, 1, -1.33, 0),
                    (0.91, 1, -2.08, 0.14),
                    (0.76, 0.71, -2.62, 0.21),
                    (0.36, 0.43, -3.02, -0.31),
                ]
            ],
        )
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.plate("ebony", [(0.47, 0.56), (1.96, 1.18), (1.75, 0.41), (0.84, 0.13)], -2.83, -2.29, "y")
                b.plate("strip", [(0.66, 0.48), (1.68, 0.93), (1.37, 0.43), (0.91, 0.34)], -2.94, -2.63, "y")
                b.plate(
                    "gold",
                    [(0.19, 0.71), (0.52, 1.42), (2.13, 1.72), (2.38, 1.27), (0.84, 0.76)],
                    -2.91,
                    -2.36,
                    "y",
                    0.068,
                )
                b.disc("gold", (0.67, -1.18), 0.79, -3.32, -2.36, "y", n=9, bevel=0.22)
                b.plate("porcelain", [(0.69, -1.81), (1.06, -1.81), (0.86, -2.51)], -3.08, -2.39, "y")
        b.plate("iron", [(-0.78, -0.46), (0.78, -0.46), (0, -1.27)], -3.51, -2.57, "y", 0.08)
        b.plate("brass", [(-1.19, -2.34), (-0.56, -3.66), (0.56, -3.66), (1.19, -2.34)], -2.87, -1.13, "y", 0.07)
        b.plate("gold", [(-0.42, 2.61), (-0.49, 3.71), (0, 4.78), (0.48, 3.71), (0.42, 2.61)], -2.21, -0.74, "y")
        for s in (-1, 1):
            with b.pose(mirror=s):
                for k in range(3):
                    z = 3.91 - 1.73 * k
                    w = 16.48 - 2.64 * k
                    b.plate(
                        "brass",
                        [(4.33, z - 1.21), (w - 2.06, z - 1.21), (w, z + 0.61), (4.31, z + 0.19)],
                        -0.52,
                        2.53,
                        "y",
                        0.11,
                    )
                    b.plate(
                        "gold",
                        [(4.94, z - 0.67), (w - 1.91, z - 0.67), (w - 0.6, z + 0.21), (4.96, z + 0.11)],
                        -0.73,
                        0.07,
                        "y",
                    )
    for s in (-1, 1):
        with b.pose(mirror=s):
            for i in range(3):
                x = 26.53 + i * 1.21
                b.box("gold", x, x + 0.61, -36.22, -35.36, 6.77, 11.38, 0.074)
        # A chain of short strips gives the existing wind solver a free tail.
        x, y = s * 18.61, -22.19
        b.lathe(
            ["bronze", "gold", "bronze", "gold"],
            (x, y),
            [(43.17, 1.53), (45.83, 1.61), (46.86, 1.26), (47.53, 0.81), (48.44, 0.69)],
            n=12,
        )
        b.rod("brass", (x, y, 46.94), (x, y, 61.27), 0.31, 0.23)
        b.disc("gold", (x, y), 0.51, 60.89, 61.73, n=9, bevel=0.18)
        origin = pos(x, y, 58.06)
        parent = None
        w = 1.58
        for j in range(5):
            name = f"flag_{0 if s < 0 else 1}_{j}"
            at = (origin[0] + w * j, origin[1], origin[2])
            part = site.part(name, at, parent=parent)
            with part.pose(at):
                cloth = [(-0.046, -2.32), (w + 0.046, -2.32)]
                if j == 4:
                    cloth.append((w * 0.24, 0))
                cloth.extend(((w + 0.046, 2.32), (-0.046, 2.32)))
                part.plate("enamel", cloth, -0.071, 0.071, "y")
                if j < 4:
                    for z in (-2.23, 1.97):
                        part.box("gold", 0, w, -0.088, 0.088, z, z + 0.26)
                if j == 2:
                    part.plate(
                        "gold", [(w * 0.5, 1.19), (w - 0.06, 0), (w * 0.5, -1.26), (0.06, 0)], -0.108, 0.108, "y"
                    )
            parent = name


def regent(site):
    """Ordos. Spun brass vessels, a glazed deckhouse and swept eaves with deep sunshades."""
    b = site.main
    clerestory(site, "tarnish", "bronze", "brass", "inlay", "aquamarine", "turquoise", "ebony")
    # Twin plated domes on a raised bed. The green caps stand proud of their rings.
    upper_works(b, "ochre", "gold", "enamel")
    with b.pose((0, 0, 7.7)):
        b.box("tarnish", -21.82, 1.56, -22.92, 20.02, 44.38, 46.84, 0.33, 1.42)
        b.box("gold", -21.91, 1.83, -23.24, 20.37, 46.47, 47.41, 0.14, 1.51)
        for i, (y, r) in enumerate(((-11.82, 9.43), (9.05, 9.56))):
            x = -9.92
            cylinder_cap(b, x, y, 47.28, r, "gold", "bronze", "brass", "enamel", 2, 30)
            lift = (r - 9.43) * 1.04 + 0.115
            b.lathe(
                ["bronze", "gold", "bronze"],
                (x, y),
                [(55.14 + lift, 0.706 * r), (55.34 + lift, 0.71 * r), (55.89 + lift, 0.667 * r), (56 + lift, 0.623 * r)],
                n=30,
            )
            b.lathe(
                ["enamel", "enamel", "aquamarine"],
                (x, y),
                [(55.93 + lift, 0.612 * r), (56.4 + lift, 0.559 * r), (57.13 + lift, 0.393 * r), (57.52 + lift, 0.251 * r)],
                n=30,
            )
            b.disc("gold", (x, y), 0.258 * r, 57.43 + lift, 57.99 + lift, n=16)
            b.disc("turquoise", (x, y), 0.164 * r, 57.91 + lift, 58.27 + lift, n=16)
            for k in range(5):
                with b.pose((x, y, 47.44), rot=k * 0.4 * PI):
                    b.box("brass", r - 0.33, r + 1.31, -0.91, 0.91, 0.11, 1.89, 0.16, 0.42)
                    b.box("inlay", r + 0.34, r + 1.47, -0.79, 0.79, 0.69, 1.37)
    # Quenched bronze cap over a recessed cooling gallery.
    b.box("bronze", 1.56, 22.64, -21.52, 20.01, 44.27, 46.52, 0.38, 1.47)
    b.box("brass", 2.01, 22.14, -20.94, 19.71, 46.35, 47.11, 0.16, 1.33)
    b.box("ochre", 2.28, 21.73, -20.53, 7.88, 46.93, 47.53, 0.1, 1.11)
    b.box("tarnish", 2.16, 12.67, -20.44, 6.65, 47.21, 48.69, 0.13, 1.17)
    for j in range(5):
        y = -18.62 + j * 5.01
        b.plate("brass", [(3.27, y), (10.77, y + 0.68), (11.31, y + 4.89), (3.86, y + 4.07)], 48.16, 49.19, bevel=0.13)
        b.plate(
            "aquamarine" if j % 2 else "inlay",
            [(4.02, y + 0.61), (10.04, y + 1.17), (10.59, y + 4.24), (4.5, y + 3.46)],
            49.06,
            49.37,
        )
        for i in range(3):
            x = 4.83 + i * 1.76
            b.plate(
                "gold" if j % 2 == 0 else "cool",
                [(x, y + 1.22), (x + 0.47, y + 1.27), (x + 1.41, y + 3.46), (x + 0.91, y + 3.42)],
                49.24,
                49.58,
            )
    # Lift station and gilded flue. An offset jewel of green glass at the crown.
    stack(site, 18.43, 14.61, 46.22, 68.16, 2.95, "bronze", "gold")
    b.disc("enamel", (18.43, 14.61), 3.03, 54.29, 57.91, n=18)
    for k in range(6):
        with b.pose((18.43, 14.61, 0), rot=k * PI / 3):
            b.plate("brass", [(2.44, 49.12), (3.38, 49.97), (3.27, 57.61), (2.47, 60.07)], -0.26, 0.26, "y")
            b.box("gunmetal", 2.63, 3.52, -0.54, 0.54, 51.13, 52.61, 0.14)
    b.disc("brass", (18.43, 14.61), 3.27, 54.09, 54.61, n=18)
    b.disc("brass", (18.43, 14.61), 3.18, 57.64, 58.05, n=18)
    b.box("tarnish", 1.23, 13.07, 5.01, 20.72, 46.19, 52.39, 0.31, 1.76)
    b.box("bronze", 1.11, 13.46, 4.27, 21.31, 50.61, 53.79, 0.19, 2.51)
    b.box("gold", 0.81, 13.7, 3.98, 21.62, 52.88, 53.74, 0.19, 2.63)
    b.box("aquamarine", 1.77, 12.91, 4.76, 20.91, 53.37, 57.23, 0.16, 2.51)
    b.box("gold", 1.13, 13.62, 4.35, 21.39, 56.84, 57.8, 0.14, 2.66)
    b.box("enamel", 1.51, 13.16, 4.83, 20.91, 57.56, 58.21, 0.17, 2.21)
    b.box("iron", 2.54, 12.16, 6.63, 19.61, 58.02, 58.78, 0.18, 2.27)
    louvres(b, 7.35, 13.24, 58.81, 6.46, 10.72, 8, "brass", roof=True)
    for k in range(3):
        x = 4.36 + k * 2.91
        b.box("brass", x - 0.23, x + 0.23, 4.32, 21.31, 52.35, 57.42)
        b.box("turquoise", x - 0.82, x + 0.82, 4.24, 21.39, 55.14, 55.59)
    for k in range(4):
        y = 7.65 + 3.39 * k
        b.box("bronze", 1.32, 13.49, y - 0.23, y + 0.23, 53.22, 57.39)
    b.box("enamel", 3.99, 10.71, 3.91, 5.44, 49.13, 52.41, 0.17, 0.81)
    digits(b, "09", 7.31, 3.79, 50.78, 0.53, "gold")
    for s in (-1, 1):
        with b.pose((7.42, 12.9, 0), mirror=s):
            for i in range(3):
                y = -5.66 + i * 4.08
                b.box("gunmetal", 5.61, 6.17, y, y + 3.46, 47.51, 52.36, 0.1)
                b.box("enamel", 5.94, 6.27, y + 0.24, y + 3.21, 48.37, 51.73, 0.11)
                b.box("gold", 6.13, 6.44, y + 0.54, y + 2.9, 49.28, 50.43)
    for x in (4.11, 10.62):
        site.tube("copper", [(x, 5.73, 49.42), (x, 4.09, 49.42), (x, 2.99, 48.51), (x, 2.99, 47.42)], 0.44)
    for y in (11.64, 15.08):
        site.tube(
            "gold",
            [
                (12.14, y, 50.29),
                (14.26, y, 50.29),
                (15.32, y, 51.25),
                (15.32, y, 54.05),
                (16.57, y + 0.73, 55.09),
                (18.46, y + 0.73, 55.09),
            ],
            0.6,
        )


def regent_entry(site):
    b = site.main
    # Folded eaves and long rake over each set of side shutters.
    for sign in (-1, 1):
        with b.pose(mirror=sign):
            for i in range(3):
                x = 4.09 + i * 6.37
                h = 46.43 - 0.78 * i
                b.plate(
                    "bronze",
                    [(x - 3.43, 41.71), (x + 3.16, 41.71), (x + 3.51, h - 0.38), (x - 2.46, h + 0.76)],
                    -25.31,
                    -22.37,
                    "y",
                    0.14,
                )
                b.plate(
                    "enamel",
                    [(x - 2.94, 42.33), (x + 2.68, 42.33), (x + 2.88, h - 0.82), (x - 2.18, h + 0.14)],
                    -25.52,
                    -23.41,
                    "y",
                    0.09,
                )
                for k in range(2):
                    z = 42.62 + 1.12 * k
                    b.box("gold", x - 1.96, x + 2.33, -25.72, -24.86, z, z + 0.43)
            b.plate(
                "bronze",
                [(0.24, 36.57), (17.16, 33.51), (18.93, 34.91), (18.54, 37.88), (0.53, 38.94)],
                -25.31,
                -22.78,
                "y",
                0.13,
            )
            b.plate(
                "enamel",
                [(0.37, 36.95), (16.88, 34.15), (18.06, 35.27), (17.94, 37.22), (0.64, 38.21)],
                -25.53,
                -23.74,
                "y",
            )
            b.plate("gold", [(0.52, 36.98), (17.14, 34.19), (16.99, 34.84), (0.55, 37.68)], -25.64, -23, "y")
            for j in range(3):
                p = 2.31 * j
                b.plate(
                    "bronze",
                    [
                        (19 + p, 33.28 - 0.38 * j),
                        (21.72 + p, 30.05 - 0.57 * j),
                        (22.81 + p, 39.46 - 0.11 * j),
                        (20.51 + p, 43.32 - j * 1.57),
                    ],
                    -24.44 - 0.34 * j,
                    -21.76,
                    "y",
                    0.089,
                )
                b.plate(
                    "brass" if j != 1 else "enamel",
                    [
                        (19.72 + p, 34.29 - 0.38 * j),
                        (21.41 + p, 32.01 - 0.57 * j),
                        (22.47 + p, 39.16 - 0.11 * j),
                        (20.82 + p, 42.34 - j * 1.57),
                    ],
                    -24.76 - 0.34 * j,
                    -22.86,
                    "y",
                    0.071,
                )
            # Build the sun screens as one connected frame with staggered plates.
            x = 20.58 if sign == -1 else 24.3
            with b.pose((x, 0, 0), rot=PI / 2):
                for i in range(5):
                    y = -18.96 + 7.61 * i
                    b.plate(
                        "bronze",
                        [(y + 0.38, 36.51), (y + 5.33, 33.32), (y + 6.46, 35.61), (y + 6.83, 43.37), (y, 43.37)],
                        -1.39,
                        1.66,
                        "y",
                        0.11,
                    )
                    b.plate(
                        "inlay",
                        [(y + 0.99, 36.74), (y + 5.21, 34.17), (y + 5.89, 36.39), (y + 6.26, 42.86), (y + 0.41, 42.86)],
                        -1.51,
                        0.49,
                        "y",
                        0.073,
                    )
                    b.box("gold", y + 1.21, y + 5.61, -1.69, 0.13, 39.49, 40.31, 0.1)
                    b.box("turquoise", y + 1.36, y + 5.38, -1.76, -0.07, 38.61, 39.22, 0.087)
            # Raised strips carry the shoulder markings around the front corners.
            for j in range(3):
                y = -16.83 + j * 12.98
                x = 21.6 if sign < 0 else 25.71
                b.box("bronze", x - 1.42, x + 0.61, y, y + 9.22, 43.46, 44.88, 0.17, 0.51)
                b.box("gold", x - 1.27, x + 0.52, y + 0.73, y + 8.41, 44.64, 45.21, 0.11, 0.73)
            for k in range(2):
                x = 20.56 + k * 2.39
                b.plate(
                    "bronze", [(x, 37.83), (x + 1.85, 36.16), (x + 2.21, 36.87), (x + 0.46, 38.52)], -25.19, -24.12, "y"
                )
            # Brass shoes protect the foot of the gate.
            b.box("bronze", 25.96, 30.43, -35.55, -29.47, 2.01, 13.89, 0.16, 0.79)
            b.box("inlay", 26.39, 29.88, -35.72, -32.12, 2.66, 13.17, 0.14, 0.56)
            b.box("turquoise", 27.13, 29.08, -35.89, -33.16, 5.34, 11.86, 0.13, 0.26)
            b.box("gold", 27.76, 28.46, -36.04, -32.12, 4.27, 12.41, 0.06)
    jewel = [(0, 35.4), (4.68, 42.61), (3.68, 45.46), (0, 48.47), (-3.68, 45.46), (-4.68, 42.61)]
    b.plate("bronze", jewel, -25.93, -21.56, "y", 0.18)
    b.plate("gold", inset(jewel, 0.43), -26.19, -24.08, "y", 0.16)
    b.plate("tarnish", inset(jewel, 0.89), -26.44, -24.91, "y", 0.13)
    b.loft(
        ["inlay", "enamel", "aquamarine"],
        [
            [(x * w, d, z * w + 42.36) for x, z in [(0, -4.41), (3, 0), (0, 4.4), (-3, 0)]]
            for w, d in [(1.13, -26.09), (0.99, -26.84), (0.67, -27.58), (0.31, -27.73)]
        ],
    )
    b.plate("turquoise", [(0, 40.32), (0.68, 42.41), (0, 44.22), (-0.68, 42.41)], -27.87, -27.37, "y")
    site.anchor("light", pos(1.13, -27.98, 39.11), 0.47)


def ordos(site):
    floor(site, "enamel", "bone")
    with site.main.pose(CENTRE, rot=ANGLE):
        foundation(site, "sand", "bronze", "gold", "enamel")
        crossing(site, "bronze", "brass", "enamel", "turquoise")
        workshop(site, "ochre", "bronze", "brass", "enamel", "aquamarine", "turquoise")
        terrace(site, "ochre", "enamel", "bronze", "gold", "turquoise")
        regent(site)
        regent_entry(site)
    for y in (-15.36, -6.18, 2.84):
        site.fan(*pos(16.91, y, 47.51), 4.03, "bronze", "brass", 9)
    site.mast(*pos(4.29, 18.14, 58.37), 7.51, wind=True)


def exchange(site):
    """Freight shed. The two gable ends carry a crown vent and the contractor's chevron."""
    b = site.main
    # Corrugated walls bridging the gantry with a light steel truss below the eaves.
    section = [(-23.19, 36.16), (20.5, 36.16), (20.5, 44.38), (-1.51, 54.53), (-23.19, 44.42)]
    b.plate("tarnish", section, -20.71, 23.1, "x", 0.17)
    b.box("iron", -21.11, 23.69, -24.12, 21.32, 36.92, 38.38, 0.14, 0.81)
    b.box("enamel", -21.33, 23.83, -24.36, 21.43, 37.28, 38.1, 0.07, 0.87)
    for s in (-1, 1):
        with b.pose(mirror=s):
            for xend in (-23.17, 20.49):
                # Window and vertical sun shades either side of the main bridge.
                with b.pose((0, xend, 0), rot=PI if xend > 0 else 0):
                    b.box("iron", 0.06, 22.72, -0.55, 1.42, 38.18, 43.72, 0.13, 0.43)
                    for i in range(5):
                        x = 0.07 + 4.24 * i
                        b.box("slate", x + 0.09, x + 4.11, -0.68, 1.26, 38.63, 43.26, 0.092, 0.35)
                        b.box("window" if i % 3 == 1 else "strip", x + 0.51, x + 3.62, -0.79, 0.26, 39.14, 40.44, 0.053)
                        b.box("bronze", x + 0.31, x + 3.93, -0.9, 0.27, 40.17, 40.56)
                        b.plate(
                            "ivory" if i % 3 else "bone",
                            [(x + 0.18, 40.79), (x + 3.99, 40.79), (x + 4.13, 44.63), (x + 0.11, 44.63)],
                            lambda u, z: -0.91 - (44.63 - z) * 0.12,
                            0.73,
                            "y",
                            0.087,
                        )
                        if i == 0:
                            # The centre seam is under the number plate on the front.
                            if s == 1:
                                b.box("ochre", -0.32, 0.32, -1.23, 0.71, 38.12, 44.22, 0.079)
                            continue
                        b.box("ochre", x - 0.29, x + 0.27, -1.23, 0.71, 38.12, 44.22, 0.079)
                        b.box("bronze", x - 0.24, x + 0.23, -1.29, -1.03, 39.33, 41.28)
                    b.plate(
                        "sand",
                        [(20.22, 35.88), (27.1, 34.71), (26.42, 40.11), (23.31, 44.33), (20.22, 44.33)],
                        -0.92,
                        4.14,
                        "y",
                        0.23,
                    )
                    b.plate(
                        "enamel",
                        [(21.13, 36.82), (25.93, 36.45), (25.43, 40.21), (22.81, 43.41), (21.13, 43.41)],
                        -1.11,
                        1.62,
                        "y",
                        0.086,
                    )
                    b.box("iron", 21.77, 23.14, -1.28, 1.72, 37.54, 41.38, 0.15)
                    b.box("strip", 22.13, 22.86, -1.47, -1.04, 38.06, 40.81, 0.071)
            gx = 20.29 if s < 0 else 23.16
            with b.pose((gx, -1.48, 0), rot=PI / 2):
                front = bilateral([(20.97, 37.18), (20.97, 43.62), (1.2, 54.16)])
                b.plate("bronze", front, -0.72, 1.26, "y", 0.19)
                b.plate("iron", inset(front, 1.01), -0.81, 0.56, "y")
                for i in range(-4, 5):
                    x = 4.46 * i
                    b.box(
                        "shade" if i % 3 == 0 else "enamel", x - 1.98, x + 1.98, -0.99, 0.53, 38.31, 43.24, 0.15, 0.41
                    )
                    b.box("copper", x - 2.36, x - 1.94, -1.18, 0.81, 37.87, 43.91)
                    b.box("tarnish", x - 1.49, x + 1.49, -1.22, -0.86, 39.08, 42.31, 0.1, 0.42)
                    b.box("slate", x - 1.18, x + 1.18, -1.31, -0.77, 39.47, 41.89, 0.1, 0.37)
                    if i % 3 != 0:
                        b.box("sodium", x - 0.81, x + 0.81, -1.43, -0.89, 40.91, 41.63)
                b.box("brass", -20.23, 20.23, -1.43, 1.24, 43.18, 44.31, 0.21, 0.6)
                louvres(b, 0, -0.87, 47.79, 11.76, 5.51, 6, "quartz")
                for p in (-1, 1):
                    with b.pose(mirror=p):
                        b.plate("sand", [(6.27, 44.91), (16.21, 44.91), (6.27, 50.09)], -1.03, -0.74, "y")
                        b.plate("ivory", [(7.09, 45.68), (12.71, 45.68), (7.09, 48.56)], -1.21, -0.67, "y")
                        b.box("iron", 6.26, 7.02, -1.42, 1.64, 44.18, 49.65, 0.085)
    # A bent sheet cap rides above the bolted ridge. Each batten casts its own
    # shadow on the two roof slopes. The saddles have independent level tops.
    ridge = -1.52

    def pitch(y):
        return 55.01 - abs(y - ridge) * 0.457

    def sheet(finish, x0, x1, y0, y1, lo, hi, bevel=0.051, clip=0.0):
        b.plate(finish, rect(x0, x1, y0, y1, clip), lambda x, y: pitch(y) + lo, lambda x, y: pitch(y) + hi, bevel=bevel)

    for y0, y1 in ((-25.38, ridge), (ridge, 22.24)):
        sheet("panel", -22.27, 25.61, y0, y1, -1.11, 0.16, 0.12, 0.44)
        for i in range(10):
            x = -22.14 + i * 4.74
            sheet(
                ("ochre", "gold", "ochre", "sand", "ochre")[i % 5],
                x + 0.04,
                x + 4.71,
                y0 + 0.11,
                y1 - 0.11,
                0.07,
                0.48,
                0.088,
                0.54,
            )
            sheet("tarnish", x - 0.057, x + 0.33, y0, y1, -0.53, 0.81)
            sheet("brass", x - 0.03, x + 0.29, y0 + 0.04, y1 - 0.04, 0.64, 0.94)
        for x in (-22.44, 24.21):
            sheet("bronze", x, x + 1.48, y0, y1, -1.32, 0.98, 0.14)
            sheet("gold", x + 0.39, x + 1.18, y0, y1, 0.87, 1.14)
        for y in (y0 + 0.4, y1 - 0.4):
            z = pitch(y)
            b.box("bronze", -22.28, 25.64, y - 0.37, y + 0.37, z - 1.2, z + 0.76, 0.085)
    # Narrow lines of high windows keep the sloping roof legible from a distance.
    for x in (-20.46, 10.96):
        sheet("iron", x, x + 9.18, -14.65, -5.24, 0.23, 1.12, 0.088, 0.68)
        for i in range(2):
            u = x + 0.46 + i * 4.23
            sheet("steel", u, u + 3.89, -14.18, -5.91, 1.01, 1.36, 0.1, 0.38)
            sheet("slate", u + 0.21, u + 3.64, -14.02, -6.14, 1.26, 1.49, 0.051, 0.23)
            for k in range(2):
                y = -13.57 + k * 3.59
                sheet("window" if k != i else "strip", u + 0.52, u + 3.34, y, y + 0.82, 1.45, 1.57, 0.013)
                sheet("bronze", u + 0.08, u + 3.71, y + 2.86, y + 3.26, 1.28, 1.77)
    b.box("iron", -22.43, 25.82, -2.62, -0.39, 53.42, 56.04, 0.21)
    b.plate("ivory", [(-3.23, 55.01), (-2.16, 56.79), (-0.83, 56.79), (0.28, 55.01)], -22.34, 25.76, "x", 0.11)
    for i in range(6):
        x = -20 + i * 8.46
        b.box("tarnish", x - 0.49, x + 0.47, -3.22, 0.15, 54.16, 56.54, 0.12)
        b.box("copper", x - 0.39, x + 0.39, -2.87, -0.16, 56.29, 57.02, 0.16)
    # Drum cooler, reinforced sockets and the flue plinth behind the roof line.
    b.disc("iron", (0.42, -13.21), 6.74, 46.21, 53.43, n=12)
    b.lathe(
        ["bronze", "inlay", "brass", "panel"],
        (0.42, -13.21),
        [(51.18, 6.83), (51.47, 6.94), (52.83, 6.94), (53.71, 6.14), (53.87, 6.14)],
        n=16,
    )
    b.box("tarnish", 3.17, 21.57, 3.8, 15.46, 46.17, 54.16, 0.19, 1.22)
    b.box("iron", 3.07, 21.67, 3.67, 15.64, 53.28, 54.48, 0.21, 0.93)
    b.box("brass", 3.13, 21.61, 3.73, 15.52, 53.78, 54.68, 0.17, 1.08)
    for i in range(2):
        x = 8.09 + 8.48 * i
        stack(site, x, 9.82, 54.69, 72.51 - 2.22 * i, 2.77, "copper", "steel")
        with b.pose((x, 15.44, 0), rot=PI):
            louvres(b, 0, 0, 51.47, 6.87, 3.11, 4, "steel")
        b.disc("inlay", (x, 9.82), 2.74, 63.14, 64.68, n=20)
        b.disc("brass", (x, 9.82), 2.82, 62.94, 63.32, n=20)
    # Extraction grille on the leeward pitch, painted reinforced access frame.
    sheet("iron", -18.71, -0.88, 3.33, 16.98, 0.31, 1.31, 0.12, 0.94)
    sheet("shade", -18.16, -1.39, 3.93, 16.48, 1.1, 1.44, 0.093, 0.82)
    sheet("gap", -17.54, -2.03, 4.44, 15.91, 1.34, 1.62, 0.08, 0.56)
    for i in range(8):
        y = 4.83 + i * 1.34
        sheet("quartz", -17.11, -2.46, y, y + 0.83, 1.49, 2.21)
    sheet("brass", -10.11, -9.43, 4.01, 16.34, 1.11, 2.46)
    b.box("bronze", -4.37, 4.37, -25.23, -23.41, 37.02, 44.17, 0.23, 0.74)
    b.box("iron", -3.82, 3.82, -25.51, -24.24, 37.53, 43.61, 0.12, 0.64)
    digits(b, "47", 0, -25.54, 40.56, 1.03)
    b.box("enamel", -18.6, 18.6, -25.79, -24.21, 43.79, 44.82, 0.17, 0.39)
    for sign in (-1, 1):
        with b.pose(mirror=sign):
            for i in range(3):
                x = 12.11 + 2.06 * i
                b.plate(
                    "chalk", [(x, 43.92), (x + 1, 43.92), (x + 1.87, 44.69), (x + 0.87, 44.69)], -25.86, -25.71, "y"
                )


def freight_piers(b):
    # Recessed tie points face the loading area on the two sloped gate piers.
    for shape, k in ((SOUTH, 2), (WEST, 5), (NORTH, 6)):
        a, c = shape[k : k + 2]
        yaw = math.atan2(c[1] - a[1], c[0] - a[0])
        reach = math.dist(a, c) * 0.253
        with b.pose(((a[0] + c[0]) * 0.5, (a[1] + c[1]) * 0.5, 0), rot=yaw), b.pose(rot=-0.16, axis="X"):
            for sign in (-1, 1):
                with b.pose((reach * sign, 0, 0)):
                    b.box("tarnish", -2.34, 2.34, -0.24, 0.56, 3.77, 14.18, 0.13, 0.42)
                    b.box("iron", -1.92, 1.92, -0.37, 0.19, 4.21, 13.67, 0.17, 0.23)
                    b.box("inlay", -1.52, 1.52, -0.53, 0.28, 4.84, 11.67, 0.14, 0.34)
                    b.box("ivory", -1.17, 1.17, -0.62, 0.29, 5.06, 5.93)
                    b.box("brass", -1.63, 1.63, -0.69, 0.13, 11.41, 12.1, 0.11)
                    b.box("strip", -1.08, 1.08, -0.54, -0.27, 12.42, 13.04, 0.061)
                    b.box("tarnish", -0.46, 0.46, -0.64, -0.34, 6.69, 10.64, 0.071)
                    b.rod("bronze", (0, -0.81, 7.11), (0, -0.81, 10.27), 0.21, n=6)
                    for z in (7.14, 10.14):
                        b.box("steel", -0.51, 0.51, -1.05, -0.27, z - 0.33, z + 0.33, 0.09)


def mercenary(site):
    floor(site, "enamel", "apron")
    with site.main.pose(CENTRE, rot=ANGLE):
        foundation(site, "sand", "tarnish", "ivory", "enamel")
        crossing(site, "bronze", "sand", "enamel", "strip")
        workshop(site, "bone", "tarnish", "brass", "enamel", "slate", "strip")
        terrace(site, "ochre", "inlay", "bronze", "brass", "strip")
        exchange(site)
        freight_piers(site.main)
    site.fan(*pos(0.42, -13.21, 53.87), 5.41, "iron", "steel", 10)
    site.mast(*pos(-20.03, -1.54, 56.79), 9.24)


def design(house=0, tint=(0.062, 0.194, 0.46, 1)):
    site = Site(house, "HEAVY", tint)
    (atreides, forge, ordos, forge, mercenary)[house](site)
    site.build()
    return site


def preview(house=0, tint=(0.062, 0.194, 0.46, 1)):
    return design(house, tint).root


if __name__ == "__main__":
    run(design, heavy=True)
