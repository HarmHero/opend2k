"""Reimagined light factories. Independent arched shells over a clear diagonal production lane.

blender -b --factory-startup --python-exit-code 1 --python tools/models/reimagined_light_factory_v3.py -- --house ATREIDES --out DIR
"""

import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from reimagined_factory import Site, digits, louvres, run

PI = math.pi
SQ = math.sqrt(0.5)


def blend(a, b, t):
    return a + (b - a) * t


def strip(b, surface, mat, u0, u1, v0, v1, lower, upper, steps=6, lip=0.0, cuts=1):
    """Sweep a closed, folded panel down a curved bay. The section includes the cut ends."""

    def at(u, v, dz):
        x, y, z = surface(u, v)
        return x, y, z + dz

    rows = []
    edges = [0, 1]
    if lip:
        edges = [0, lip, 1 - lip, 1]
    if cuts > 1:
        edges = sorted(edges + [j / cuts for j in range(1, cuts)])
    for i in range(steps + 1):
        u = blend(u0, u1, i / steps)
        top = [at(u, blend(v0, v1, d), upper - (0.17 if lip and d in (0, 1) else 0)) for d in edges]
        bottom = [at(u, blend(v0, v1, d), lower) for d in reversed(edges)]
        rows.append(top + bottom)
    b.loft(mat, rows)


def flight(u, v):
    """Workshop roof. Four swept ribs fan apart towards the west footing."""
    s = min(2, max(0, int(v)))
    q = v - s
    # local bounds, back and front crown heights, and the overhang above the loading bay
    profiles = [
        (-33.8, -14.6, 8.6, -9.7, 4.1, 21.3, 16.9),
        (-40.1, 2.4, 20.2, 4.1, 5.0, 23.8, 18.6),
        (-41.7, 18.1, 30.1, 18.4, 6.2, 25.0, 19.0),
        (-33.7, 32.5, 39.4, 32.0, 7.6, 22.8, 15.9),
    ]
    west, low, east, high, base, peak, end = [blend(a, b, q) for a, b in zip(profiles[s], profiles[s + 1])]
    x = blend(west, east, u)
    y = blend(low, high, u) + (2.1 - 0.92 * v) * math.sin(PI * u)
    # A compressed arch with a rising spring line over the east entrance.
    z = blend(base, end, u) + (peak - 0.5 * (base + end)) * max(0.0, math.sin(PI * u)) ** 0.91
    # The roof changes pitch at the glazed saddle. Keep the two crowns separate
    # at gameplay scale, without changing the soffit above the launch lane.
    reach = min(1., max(0., v * .72))
    left = max(0., math.sin(PI * min(1., max(0., u / .62))))
    right = max(0., math.sin(PI * min(1., max(0., (u - .69) / .31))))
    z += 4.65 * left ** 2 + reach * 5.84 * right ** 1.36
    return x, y, z


def shell(site):
    b = site.main
    # Three overlapping insulated shells, separate panels with a recessed standing seam.
    for j in range(3):
        lift = (0.10, 0.57, 1.03)[j]

        def bay(u, v, j=j, lift=lift):
            x, y, z = flight(u, v + j)
            return x, y, z + lift + 0.74 * math.sin(PI * v)

        strip(b, bay, "iron", 0, 1, -0.014, 1.012, -2.20, -0.29, 19, cuts=3)
        strip(b, bay, "tarnish", 0.003, 1.007, 0.01, 0.985, -0.63, -0.14, 18, cuts=3)
        panels = [
            (0.008, 0.089, "inlay" if j != 1 else "bone"),
            (0.094, 0.316, "porcelain"),
            (0.321, 0.603, "porcelain"),
            (0.609, 0.730, ("ivory", "enamel", "enamel")[j]),
            (0.737, 0.923, "ivory" if j else "bone"),
            (0.929, 0.993, "porcelain" if j else "bronze"),
        ]
        for k, (a, c, mat) in enumerate(panels):
            strip(
                b,
                bay,
                mat,
                a,
                c,
                -0.014,
                0.966,
                -0.39,
                0.16 + 0.075 * (k % 2),
                max(2, math.ceil((c - a) * 22)),
                0.024,
                3,
            )
        if j == 0:
            strip(b, bay, "enamel", 0.61, 0.729, 0.006, 0.21, 0.075, 0.32, 4)
        for k, v in enumerate([0.001, 0.97]):
            strip(b, bay, "steel" if k else "bronze", 0.002, 1.011, v - 0.015, v + 0.016, -2.42, 0.3, 19)
        strip(b, bay, "brass", 0.994, 1.016, 0.005, 0.96, -2.17, 0.03, 2, cuts=4)
        strip(b, bay, "gap", 0.991, 1.018, 0.10, 0.86, -1.57, -0.52, 1, cuts=4)
        strip(b, bay, "strip", 1.017, 1.02, 0.26, 0.79, -1.25, -0.88, 1, cuts=3)
        # Recessed air-intake cassette with individual fins and flanking retainers.
        for u, v, w in [(0.799, 0.28, 0.4), (0.178, 0.61, 0.21)]:
            du = 0.085
            strip(b, bay, "iron", u - 0.01, u + du + 0.01, v - 0.045, v + w + 0.045, 0.05, 0.39, 3)
            strip(b, bay, "gap", u, u + du, v, v + w, 0.28, 0.47, 2)
            for m in range(5):
                a = u + 0.003 + m * du / 5
                strip(b, bay, "steel" if u > 0.5 else "bone", a, a + 0.008, v + 0.01, v + w - 0.01, 0.36, 0.62, 1)
        for u in (0.305, 0.588, 0.744):
            for v in (0.062, 0.871):
                strip(b, bay, "tarnish", u, u + 0.016, v, v + 0.072, 0.13, 0.43, 1)
        if j != 1:
            for k in range(5):
                u = 0.365 + 0.024 * k
                strip(b, bay, "inlay", u, u + 0.014, 0.134, 0.154 + (5 - k) * 0.031, 0.12, 0.29, 1)
        for u in [0.31, 0.54, 0.725, 0.89]:
            strip(b, bay, "panel", u, u + 0.021, 0.002, 0.986, -2.57, -1.91, 1, cuts=3)
    # Sweep two bright compression rings down through the lower inflection.
    for u in (.594, .708):
        strip(b, flight, "bronze", u, u + .033, .136, 2.954, .03, 1.86, 3, cuts=14)
        strip(b, flight, "ivory", u + .003, u + .027, .141, 2.951, 1.65, 2.24, 3, cuts=14)
    # Rolled ceramic sun hood over the dispatch office. Carry the leading curve
    # lower and farther forward than the inner roof and leave the lane clear.
    def hood(u, v):
        x, y, z = flight(.191 + .803 * u, .043)
        low = 2.08 + u * 13.29 + 7.79 * math.sin(PI * u)
        return blend(-24.13 + 33.26 * u, x, v), blend(-15.73 + 3.53 * u, y, v), blend(low, z - 1.28, v)

    strip(b, hood, "bronze", 0, 1, 0, 1, -1.78, .01, 21, cuts=5)
    strip(b, hood, "porcelain", .01, .998, .013, .986, -.3, .46, 22, .052, cuts=5)
    strip(b, hood, "inlay", .024, .97, .14, .21, .22, .53, 21)
    strip(b, hood, "brass", .004, .995, -.011, .032, -1.34, .57, 21)
    for u in (.11, .33, .55, .77, .98):
        strip(b, hood, "tarnish", u, u + .009, .042, .97, .23, .62, 1, cuts=5)
    for u in (.061, .784):
        x, y, z = hood(u, .34)
        b.box("bronze", x - .67, x + .67, y - .67, y + 1.56, .63, z - .82, .13)
        b.box("bone", x - .77, x + .77, y - .81, y + 1.71, .05, 2.14, .14, .32)
    # A wrapped leading edge with a dark return, seen most clearly at playing elevation.
    strip(b, flight, "bronze", 0.005, 1.01, -0.048, 0.004, -2.57, 0.41, 22)
    strip(b, flight, "brass", 0.018, 0.964, -0.056, -0.045, -1.92, -1.47, 22)
    strip(b, flight, "enamel", 0.081, 0.703, -0.057, -0.044, -1.21, -0.11, 19)


def lane(site, edge, trim, lamp):
    # All three houses use the same diagonal bay. The skids and drainage slots are flat
    # enough to stay under the wheels. Keep moving parts and pillars outside its swept area.
    b, g = site.main, site.base
    with g.pose((16, 16, 0), rot=-PI / 4):
        outline = [(-40, -21), (19, -21), (33, -16), (39, -10), (39, 5), (24, 20), (-24, 20), (-40, 4)]
        g.plate("boot", outline, 0.035, 0.46, bevel=0.12)
        g.plate("deck", [(a * 0.984, c * 0.974) for a, c in outline], 0.23, 0.6, bevel=0.09)
        for i in range(7):
            x = -26 + 8.3 * i
            g.box("apron" if i % 2 else "paving", x, x + 8.14, -10.8, 10.8, 0.52, 0.69, 0.065, 0.29)
        g.plate(
            "apron",
            [(32.14, -10.7), (38.84, -9.6), (38.84, 4.87), (33.0, 10.64), (32.14, 10.64)],
            0.43,
            0.685,
            bevel=0.05,
        )
        for s in (-1, 1):
            with g.pose(rot=PI / 2, mirror=s):
                g.box("deck", 4.55, 8.45, -32, 25.9, 0.65, 0.71)
                g.box("iron", 10.8, 11.6, -31, 26, 0.46, 0.74)
                g.box("steel", 10.89, 11.17, -30.4, 25.4, 0.72, 0.78)
                for i in range(8):
                    y = -24 + i * 6.0
                    g.box("chalk" if i % 2 else "safety", 9.5, 10.2, y, y + 3.1, 0.66, 0.76)
                for i in range(6):
                    y = -16.3 + i * 6.4
                    g.box("gap", 12.02, 14.19, y, y + 6.05, 0.55, 0.74)
                    for j in range(4):
                        lo = y + 0.42 + j * 1.42
                        g.box("steel", 12.14, 14.13, lo, lo + 0.65, 0.64, 0.79)
        for x in (23.5, 27.1):
            for s in (-1, 1):
                with g.pose((x, 0, 0.74), mirror=1, rot=-s * 0.48):
                    g.box("chalk", -0.35, 0.35, min(0, s * 3.1), max(0, s * 3.1), -0.03, 0.04)
    with b.pose((16, 16, 0), rot=-PI / 4):
        # The stock vehicle occupies a 32 px cell. Only low bedding under the lane.
        for s in (-1, 1):
            with b.pose(rot=PI / 2, mirror=s):
                end = -14 if s == 1 else -11
                b.box("boot", 14.9, 20.45, end, 23, 0.34, 1.29, 0.15, 0.55)
                b.box(edge, 15.41, 20.12, end + 0.62, 22.8, 0.8, 3.32, 0.22, 0.39)
                for i in range(5):
                    a = end + 1.23 + i * 6.16
                    b.box("panel", 15.02, 15.53, a, a + 5.52, 1.38, 2.74, 0.092)
                    b.box("silver", 14.85, 15.18, a + 0.34, a + 5.26, 2.34, 2.62)
                    if i % 2 == 0:
                        b.box(lamp, 14.83, 15.13, a + 1.0, a + 3.28, 1.72, 2.2)
                for yy in (end + 4.0, 9.6, 19.2):
                    b.box("iron", 14.4, 18.88, yy - 1.6, yy + 1.6, 0.7, 4.31, 0.24, 0.52)
                    b.box(trim, 14.3, 18.34, yy - 1.37, yy + 1.37, 3.33, 4.45, 0.11, 0.26)
                    b.disc("panel", (16, yy), 0.93, 4.36, 4.68, n=8)
                    b.disc("strip", (16, yy), 0.57, 4.7, 4.86, n=8)
        # Suspended service rails and the lights under the eave.
        for s in (-1, 1):
            y = s * 10
            b.box("iron", -18.2, 3.2, y - 0.46, y + 0.46, 15.15, 16.76, 0.12)
            b.box(trim, -18.35, 3.3, y - 0.71, y + 0.71, 15.02, 15.46, 0.09)
            for x in (-15, -7, 0.33):
                b.box("panel", x, x + 2.55, y - 0.97, y + 0.97, 14.16, 15.1, 0.17, 0.35)
                b.box(lamp, x + 0.28, x + 2.27, y - 0.67, y + 0.67, 14.01, 14.29, 0.08)
    for x, y, z in ((-6, -11.9, 6.3), (-1, 12.6, 5.1), (6.6, -12.85, 4.3), (3.4, 11.8, 9)):
        site.anchor("weld", (16 + (x + y) * SQ, 16 + (y - x) * SQ, z), 0.88)
    site.anchor("light", (19.8, 7.55, 13.82), 0.78)
    site.anchor("light", (26.5, 21.0, 13.77), 0.72)


def workshop(site):
    """The dispatch office sits under the southern shell, against the service corridor."""
    b = site.main
    poly = [(-28.5, -8.7), (-25, -13.1), (-7, -12.1), (-2.2, -9.4), (-2.2, 5.75), (-14.6, 18.05), (-28.3, 18)]
    b.plate("boot", poly, 0.03, 2.0, bevel=0.23)
    b.plate("iron", [(x * 0.948, y * 0.957) for x, y in poly], 1.65, 10.63, bevel=0.32)
    # Glass-fronted office, a side entrance and the stair to a low platform.
    with b.pose((-15.5, -12.56, 0), rot=0.058):
        b.box("panel", -9, 8.5, -0.11, 5.32, 0.41, 11.6, 0.32, 0.48)
        b.box("bone", -8.67, 8.46, -0.39, 3.04, 5.7, 11.28, 0.23, 0.42)
        b.box("deep", -8.42, 8.26, -0.68, 0.74, 6.71, 9.91, 0.21, 0.29)
        for i in range(6):
            x = -7.94 + i * 2.7
            b.box(("cool", "glass", "glass", "cool", "glass", "glass")[i], x, x + 2.35, -0.76, -0.4, 7.07, 9.52, 0.13)
            b.box("ice" if i in (0, 3) else "cool", x + 0.22, x + 2.21, -0.78, -0.55, 9.01, 9.25)
        b.box("enamel", -9.05, 8.76, -1.32, 0.61, 9.82, 10.77, 0.09, 0.31)
        b.box("bronze", -8.97, 8.66, -1.24, 0.45, 6.16, 6.74, 0.11)
        b.box("inlay", -8.68, -0.8, -0.37, 0.82, 1.54, 5.74, 0.12)
        louvres(b, -4.88, -0.39, 3.54, 6.83, 2.38, 4)
        b.box("ivory", -0.41, 8.3, -0.41, 1.5, 1.0, 5.76, 0.13)
        b.box("panel", -0.12, 3.65, -0.59, 0.66, 1.01, 5.96, 0.13)
        b.box("steel", 0.22, 3.29, -0.62, 0.46, 1.12, 5.57)
        for x in (0.46, 1.9):
            b.box("tarnish", x, x + 1.18, -0.68, -0.59, 1.43, 4.97)
        b.box("strip", 0.5, 3.02, -0.68, -0.58, 5.51, 5.85)
        digits(b, "02", 5.98, -0.49, 3.36, 0.51, "shade")
        for i in range(3):
            b.box("steel" if i == 2 else "deck", -0.6, 4, -2.35 + 0.53 * i, -0.31, 0.035, 0.37 * (i + 1), 0.065)
        for x in (-8.58, 8.46):
            b.box("bronze", x - 0.32, x + 0.32, -0.87, 0.38, 1.41, 10.25, 0.085)
    site.anchor("light", (-13.42, -13.6, 5.75), 0.54)
    # Prismatic buttresses carry the overhanging tip and border the open launch lane.
    for x, y, h, angle in (
        (2.8, -8, 17.1, -0.14),
        (3.4, 4.2, 17.25, -0.28),
        (-6.2, 15.2, 18.8, -0.52),
        (-29, -7, 6.83, 0.3),
        (-33, 4, 7.42, 0.2),
        (-34, 17, 8.54, 0.2),
        (35.7, 26, 15.86, -0.61),
        (25.6, 34.4, 15.46, -0.74),
        (14.5, 39.6, 14.72, -0.79),
    ):
        with b.pose((x, y, 0), rot=angle):
            b.box("boot", -2.22, 2.22, -2.16, 2.16, 0.08, 1.49, 0.18, 0.27)
            b.plate(
                "iron", [(-1.8, 1), (1.6, 1), (1, h - 4), (2.6, h - 1.6), (2.7, h), (-1.57, h)], -1.53, 1.52, "y", 0.18
            )
            b.plate(
                "ivory",
                [(-1.51, 1.6), (0.98, 1.6), (0.52, h - 3.63), (1.59, h - 1.77), (-1.25, h - 1.77)],
                -1.76,
                -1.34,
                "y",
                0.11,
            )
            b.box("inlay", -1.92, 1.74, -1.94, 1.61, 2.89, 4.11, 0.09, 0.16)
            b.box("brass", -1.91, 1.8, -1.9, 1.69, h - 1.44, h - 0.51, 0.12, 0.19)
    for x in (-27.8, -22, -16.2):
        b.box("ash", x - 2.88, x + 2.88, 12, 25, 0.05, 12.76, 0.29, 0.88)
        b.box("bone", x - 2.64, x + 2.64, 16, 24.74, 4.28, 12.11, 0.27)
    # Northeast service wing. The arch sits clear of every moving vehicle.
    b.box("iron", 17.45, 39.6, 35.44, 45.68, 0.04, 10.38, 0.42, 1.46)
    b.box("ivory", 17.1, 39.12, 35.12, 45.99, 4.01, 9.71, 0.37, 1.71)
    b.box("bronze", 16.98, 39.77, 35.32, 46.21, 9.46, 10.54, 0.21, 1.13)
    for x in (21.17, 30.52):
        site.fan(x, 41.27, 10.46, 3.84, "iron", "steel")
    b.box("enamel", 35.37, 39.32, 36.98, 44.88, 10.17, 11.19, 0.17, 0.61)
    louvres(b, 37.25, 40.89, 11.24, 2.91, 5.38, 7, "bone", True)
    with b.pose((28.21, 45.86, 0), rot=PI):
        for i in range(5):
            x = -9.14 + i * 3.79
            b.box("gap", x, x + 3.44, -0.28, 0.6, 5.51, 8.55, 0.14)
            b.box("glass" if i % 2 else "cool", x + 0.26, x + 3.22, -0.32, 0.22, 5.74, 8.22)
    b.box("panel", 10.9, 37.42, 28.33, 35.62, 14.02, 16.04, 0.21, 1.4)
    b.box("enamel", 11.02, 37.41, 30.01, 35.74, 14.8, 15.74, 0.12, 1.3)
    b.box("iron", 16.32, 36.68, 32.32, 36.94, 8.71, 14.47, 0.24, 0.8)
    for x in (16.6, 23.1, 29.6):
        b.box("gap", x, x + 5.88, 36.81, 37.08, 11.27, 13.58, 0.11)
        b.box("glass", x + 0.27, x + 5.62, 37.01, 37.21, 11.49, 13.39)
    site.mast(36.8, 41.25, 11.16, 10.3, wind=True)


def service(site):
    b = site.main
    # Dark ceramic dome to the north, segmented crown and maintenance rings.
    x, y = (-28.1, 35.8)
    from mathutils import Matrix

    with b.pose():
        b.transform @= (
            Matrix.Translation((x, y, 0)) @ Matrix.Diagonal((0.896, 0.896, 1, 1)) @ Matrix.Translation((-x, -y, 0))
        )
        b.lathe(
            ["boot", "bronze", "bone", "steel", "panel", "inlay", "porcelain", "porcelain", "ivory", "ivory", "steel"],
            (x, y),
            [
                (0, 10.72),
                (2.31, 10.72),
                (2.98, 10.44),
                (6.13, 10.44),
                (6.44, 10.82),
                (7.14, 10.82),
                (10.28, 10.09),
                (12.41, 8.92),
                (14.55, 7.06),
                (16.18, 4.18),
                (16.71, 2.78),
                (17.12, 2.73),
            ],
            n=28,
        )
        for i in range(8):
            with b.pose((x, y, 0), rot=i * PI / 4):
                b.box("iron", 10.12, 10.96, -0.41, 0.41, 2.4, 7.32, 0.09)
                b.rod("bronze", (11.04, 0, 7.21), (10.28, 0, 10.25), 0.22, n=5)
                b.rod("bronze", (10.28, 0, 10.25), (9.08, 0, 12.47), 0.22, n=5)
                b.rod("bronze", (9.08, 0, 12.47), (7.18, 0, 14.63), 0.22, n=5)
                b.rod("bronze", (7.18, 0, 14.63), (4.33, 0, 16.27), 0.22, n=5)
                b.rod("bronze", (4.33, 0, 16.27), (1.97, 0, 17.23), 0.22, n=5)
                b.box("strip", 10.74, 10.95, -0.89, 0.89, 5.52, 5.92)
        b.disc("inlay", (x, y), 2.71, 17.04, 17.9, n=16, bevel=0.22)
        b.disc("steel", (x, y), 1.58, 17.66, 18.22, n=12, bevel=0.13)
    b.box("iron", -45.34, -34.2, 17.42, 41.66, 0.08, 4.49, 0.42, 1.8)
    site.flue(-42.55, 34.65, 24.9, 3.69, 3.3, "porcelain", "inlay")
    site.flue(-40.81, 25.39, 20.25, 3.11, 3.2, "ivory", "enamel")
    for h in range(7):
        z = 5.28 + h * 1.56
        b.rod("steel", (-45.56, 33.48, z), (-46.35, 33.48, z), 0.106, n=5)
        b.rod("steel", (-46.35, 33.48, z), (-46.35, 35.79, z), 0.114, n=5)
        b.rod("steel", (-46.35, 35.79, z), (-45.56, 35.79, z), 0.106, n=5)
    b.lathe(
        ["rubber", "steel", "azure", "azure", "azure", "iron"],
        (-41.92, 12.53),
        [(0.12, 3.62), (2.99, 3.62), (3.23, 3.98), (6.09, 3.98), (7.98, 3.35), (9.3, 1.8), (9.47, 1.78)],
        n=18,
    )
    site.tube(
        "copper",
        [
            (-41.92, 12.53, 9.2),
            (-41.92, 12.53, 10.78),
            (-42.58, 14.24, 11.3),
            (-43.38, 18.78, 11.3),
            (-43.38, 21.79, 11.3),
            (-41.32, 24.03, 11.3),
        ],
        0.46,
    )
    # Braced west footing and the roller shutter over the mezzanine.
    for i, (x0, y0, x1, y1) in enumerate(
        ((-33.8, -14.5, -40.1, 2.4), (-40.1, 2.4, -41.7, 18.1), (-41.7, 18.1, -33.7, 32.5))
    ):
        length = math.hypot(x1 - x0, y1 - y0)
        with b.pose((x0, y0, 0), rot=math.atan2(y1 - y0, x1 - x0)):
            b.box("boot", 0.08, length + 0.18, -4.36, 0.1, 0.02, 1.13, 0.14, 0.3)
            b.box("iron", 0.16, length, -3.36, -0.22, 0.93, 2.97 + i * 1.1, 0.2, 0.29)
            b.box("brass", 0.53, length - 0.6, -1.03, -0.12, 1.33, 1.67, 0.04)
            for k in range(7):
                x = 0.92 + k * 1.97
                b.box("ash", x, x + 0.39, -1.39, -0.08, 1.68, 2.94 + 0.9 * i, 0.05)
    with b.pose((-14.6, -10.51, 0), rot=0.058):
        b.box("panel", -7.7, 9, -0.5, 4.38, 9, 14.61, 0.14)
        louvres(b, 0.46, -0.55, 12.65, 14.6, 3.54, 6, "bronze")
    b.box("bone", -8.52, -2.61, -10.6, -4.42, 6.76, 14.62, 0.26, 0.59)
    for h in range(5):
        b.box("bronze", -7.45, -3.71, -10.81, -10.36, 9.31 + h * 0.84, 9.59 + h * 0.84)
    b.box("iron", -15.98, -6.45, 3.7, 11.18, 10, 19.23, 0.24, 0.71)
    b.box("panel", -20.47, -17.98, 20.54, 40.86, 0, 12.04, 0.34, 0.58)
    b.box("bone", -20.6, -17.42, 22.94, 40.21, 3.03, 9.1, 0.19, 0.52)
    # Inspection ladder, held just above a single roof seam.
    for v in (1.055, 1.195):
        prev = None
        for i in range(13):
            x0, y0, z0 = flight(0.011 + i * 0.029, v)
            p = (x0, y0, z0 + 1.79)
            if prev:
                b.rod("bronze", prev, p, 0.119, n=5)
            if i % 4 == 0:
                b.rod("iron", (x0, y0, z0 + 0.63), p, 0.117, n=5)
            prev = p
    for i in range(12):
        points = []
        for v in (1.055, 1.195):
            x0, y0, z0 = flight(0.024 + i * 0.029, v)
            points.append((x0, y0, z0 + 1.79))
        b.rod("silver", *points, 0.099, n=5)


def service_bay(site):
    """Fixed cross ties over the wheel path. Leave room inside the eave for the exit animation."""
    b = site.main
    with b.pose((16, 16, 0), rot=-PI / 4):
        for x in (-15.31, -7.12, 1.3):
            b.box("panel", x - 0.72, x + 0.72, -14.5, 14.5, 15.95, 16.98, 0.09)
            for s in (-1, 1):
                y = s * 9.98
                b.box("bronze", x - 0.78, x + 0.78, y - 0.85, y + 0.85, 15.84, 18.42, 0.09, 0.19)
            for i in (-1, 1):
                a = i * 4.25
                b.box("boot", x - 0.57, x + 0.69, a - 3.68, a + 3.68, 15.66, 16.57, 0.14, 0.33)
                b.box("strip", x - 0.36, x + 0.46, a - 3.27, a + 3.27, 15.51, 15.7)
        for s in (-1, 1):
            with b.pose(rot=PI / 2, mirror=s):
                for i in range(3):
                    y = -4.5 + i * 8.15
                    b.box("panel", 13.77, 15.64, y - 1.10, y + 1.10, 3.54, 16.76, 0.14, 0.17)
                    b.box("steel", 13.53, 14.49, y - 0.78, y + 0.78, 4.52, 13.91, 0.12, 0.17)
                    b.box("inlay", 13.34, 14.83, y - 0.86, y + 0.86, 7.23, 9.57, 0.09)
                    b.box("strip", 13.32, 13.81, y - 0.4, y + 0.4, 10.5, 12.76)
                    b.plate(
                        "iron",
                        [(13.34, 11.86), (14.91, 13.75), (14.91, 16.91), (9.56, 16.91), (9.56, 15.77), (12.76, 13.97)],
                        y - 0.51,
                        y + 0.51,
                        "y",
                        0.09,
                    )
                for k in range(2):
                    b.rod(
                        "bronze" if k else "silver",
                        (14.27, -4.5, 5.51 + 1.54 * k),
                        (14.27, 15.92, 5.51 + 1.54 * k),
                        0.21,
                        n=6,
                    )
    for x in (-34.0, 32.9):
        r = 1.21 if x < 0 else 0.96
        b.box("bronze", x - r, x + r, 34.49, 34.87, 8.35, 10.01, 0.07)


def gantry(site, metal, paint, glazing, light):
    """High transfer bridge, with a centre hoist parked above the loading lane."""
    b = site.main
    # The north openings remain inside the pad and above the tallest vehicle antenna.
    for x in (-19.85, 15.18):
        b.box("boot", x - 1.94, x + 1.94, 36.75, 41.28, 0.04, 1.52, 0.11, 0.41)
        b.box(metal, x - 1.3, x + 1.3, 36.91, 40.81, 1.11, 14.55, 0.18, 0.36)
        b.box("steel", x - 0.69, x + 0.69, 40.77, 41.03, 1.27, 13.07, 0.08)
        b.box(paint, x - 1.46, x + 1.46, 36.71, 41.09, 7.2, 9.42, 0.09)
    b.box(metal, -21.04, 16.75, 35.87, 41.73, 14.07, 15.1, 0.19, 0.56)
    b.box("panel", -20.23, 16.66, 36.21, 41.38, 15.02, 17.73, 0.19, 0.47)
    b.box(paint, -20.56, 16.87, 36.12, 41.57, 17.44, 18.3, 0.16, 0.47)
    for i in range(7):
        x = -19.49 + i * 5.01
        b.box(glazing, x, x + 4.34, 36.1, 41.54, 15.38, 17.41, 0.14, 0.29)
        b.box(metal, x, x + 4.41, 36.24, 41.56, 16.71, 16.91)
        if i % 2:
            b.box(light, x + 0.39, x + 3.99, 35.76, 35.93, 14.42, 14.78)
    b.box("boot", -6.7, 2.1, 35.2, 41.45, 13.93, 15.05, 0.11, 0.27)
    for i in range(7):
        with b.pose((-5.95 + i * 1.14, 35.11, 14.47), rot=0.4, axis="Y"):
            b.box("safety", -0.24, 0.24, -0.05, 0.16, -0.47, 0.47)
    for i in range(4):
        b.box("iron", -16.3 + i * 8.01, -16.2 + i * 8.01, 36.84, 40.97, 18.2, 18.42)
    site.anchor("light", (-1.6, 35.17, 13.74), 0.65)


def a_details(site):
    b = site.main
    # Deep reveal above the dispatch office. Fins protect the crew's windows from the western sun.
    with b.pose((-12.55, -8.81, 0), rot=0.058):
        b.box("panel", -7, 7, -0.14, 6.65, 7, 17.4, 0.34, 0.64)
        b.box("gap", -7.46, 7.46, -0.44, 0.27, 14.52, 17.42, 0.12, 0.21)
        for i in range(7):
            x = -6.93 + i * 2.00
            b.box("glass" if i % 3 else "cool", x, x + 1.72, -0.57, -0.03, 14.53, 17.08, 0.085)
        b.box("tarnish", -7.53, 7.66, -0.86, 1.67, 16.83, 17.57, 0.14)
    b.box("panel", -2.91, 1.1, -8.48, -4.14, 0.42, 15.41, 0.2, 0.39)
    for x in (-2.72, -1.7, -0.68, 0.34):
        b.box("steel", x, x + 0.39, -8.87, -6.27, 2.1, 13.72, 0.091)
    # Tapered end plates under the eave tie the narrow fascia to the pillars.
    for x, y, z in [(2.6, -7.66, 16.61), (34.31, 26.01, 15.8), (24.4, 32.38, 15.34), (-6.18, 15.11, 18.21)]:
        b.box("iron", x - 1.88, x + 1.92, y - 1.74, y + 1.68, z - 1.73, z + 1.76, 0.13, 0.27)
    # An inclined rear truss connects the elevated cooling gallery to a roof rib.
    for x in (15.08, 24.82, 33.85):
        b.box("bronze", x - 0.73, x + 0.73, 30.22, 31.9, 14.8, 17.1 if x < 30 else 16.02, 0.08)
        b.rod("iron", (x, 34.13, 15.26), (x - 2.36, 29.57, 18.97 if x < 30 else 16.49), 0.42, n=6)
    with b.pose((39.48, 40.32, 0), rot=PI / 2):
        b.box("iron", -3.31, 3.31, -0.23, 1.85, 1.06, 9.78, 0.34, 0.42)
        louvres(b, 0, -0.31, 6.03, 5.26, 4.88, 6, "bronze")
        digits(b, "02", 0, -0.33, 2.4, 0.33)
    for i in range(5):
        x = 17.98 + i * 4.41
        b.box("steel", x, x + 0.41, 45.68, 46.24, 0.02, 5.56)
    with b.pose((-18.02, 33.21, 0), rot=PI / 2):
        b.box("panel", -5.7, 5.7, -0.15, 0.82, 8.29, 12.3, 0.28, 0.53)
        louvres(b, 0, -0.15, 10.27, 10.55, 3.65, 4, "steel")

    # A low copper extraction box behind the saddle. The paired flues stay
    # clear of the service antenna at the eastern corner.
    with b.pose((6.38, 31.19, 0), rot=-.116):
        b.box("tarnish", -7.52, 7.52, -4.01, 4.34, 17.73, 26.48, .54, 1.48)
        b.box("enamel", -7.21, 7.21, -4.34, 4.42, 23.57, 26.43, .22, 1.56)
        b.box("bronze", -7.55, 7.55, -4.46, 4.41, 26.19, 27.01, .19, 1.79)
        for x, h in ((-3.63, 35.42), (3.63, 32.68)):
            b.lathe(
                ["iron", "bronze", "copper", "bronze", "steel", "bronze", "gap"], (x, 0),
                [(26.81, 3.18), (27.83, 3.18), (28.39, 2.47), (h - 1.42, 2.32),
                 (h - 1.19, 2.86), (h, 2.86), (h, 2.03), (h - 2.17, 1.92)],
                n=16,
            )
            b.disc("deep", (x, 0), 2.07, h - 2.31, h - 2.12, n=16)
    # Broad swept crest, inlaid on the centre shell.
    def mark(u, v):
        x, y, z = flight(u, v + 1)
        return x, y, z + 0.57 + 0.74 * math.sin(PI * v)

    for s in (-1, 1):
        for i in range(3):
            start = 0.614 - 0.117 * i

            def feather(u, v, i=i, s=s, start=start):
                t = 0.012 + (0.103 - 0.018 * i) * u
                return mark(0.465 + s * t, start + 0.216 * u - (0.091 - 0.058 * u) * v)

            strip(b, feather, "enamel" if i == 0 else "inlay", 0, 1, 0, 1, 0.185, 0.366, 5)
    b.loft(
        "bronze",
        [
            [
                (x, y, z + h)
                for x, y, z in [mark(0.455, 0.56), mark(0.465, 0.665), mark(0.475, 0.56), mark(0.465, 0.269)]
            ]
            for h in (0.18, 0.44)
        ],
    )


def atreides(site):
    lane(site, "iron", "copper", "ice")
    service_bay(site)
    gantry(site, "iron", "inlay", "glass", "strip")
    shell(site)
    workshop(site)
    service(site)
    a_details(site)


def vault(b, origin, r, length, metal, band, fill, count=16):
    """Ribbed clerestory with recessed, glazed ends. The barrel runs along the local Y axis."""
    with b.pose(origin):

        def arc(radius, depth, angle=0):
            return [
                (radius * math.cos(a), depth, radius * math.sin(a))
                for a in [angle + (PI - 2 * angle) * i / count for i in range(count + 1)]
            ]

        a, c = -length / 2, length / 2
        b.loft(metal, [arc(r, a + 0.2), arc(r, c - 0.2)])
        for end in (-1, 1):
            t = end * length / 2

            def span(mat, outer, inner, lo, hi, t=t, end=end):
                def ring(d):
                    return arc(outer, d) + list(reversed(arc(inner, d)))

                b.loft(mat, [ring(t + lo * end), ring(t + hi * end)])

            span("iron", r + 0.24, r * 0.72, -3.3, 0.12)
            span(band, r + 0.67, r * 0.86, -2.62, 0.56)
            span("silver", r + 0.35, r * 0.904, 0.46, 0.74)
            span("panel", r * 0.845, r * 0.708, 0.055, 0.33)
            b.loft(fill, [arc(r * 0.713, t - 0.22 * end), arc(r * 0.713, t + 0.18 * end)])
            for j in range(-2, 3):
                x = j * r * 0.226
                h = math.sqrt((0.704 * r) ** 2 - x * x)
                b.box("panel", x - 0.17, x + 0.17, t - 0.465, t + 0.465, -0.2, h + 0.14)
                b.box("bronze", x - 0.073, x + 0.073, t - 0.52, t + 0.52, 0.16, h - 0.08)
            for j in range(7):
                angle = PI * (j + 1) / 8
                with b.pose(rot=-angle, axis="Y"):
                    b.box("steel", r + 0.14, r + 0.78, t - 0.65, t + 0.65, -0.23, 0.23)
                    b.box("bronze", r * 0.78, r * 0.89, t - 0.73, t + 0.73, -0.24, 0.24)
            for x1, z in [(0.69, 0.17), (0.57, 0.4)]:
                b.box("bronze", -r * x1, r * x1, t - 0.38, t + 0.38, r * z, r * z + 0.24)
        for t in (a + 0.28 * length, c - 0.28 * length):
            b.loft("tarnish", [arc(r + 0.24, t - 0.30), arc(r + 0.24, t + 0.30)])
        for sign in (-1, 1):
            with b.pose(mirror=sign):
                b.box("panel", r - 0.57, r + 0.8, a - 0.49, c + 0.49, -1.34, 0.86, 0.19)
                b.box("inlay", r + 0.64, r + 0.94, a + 1.6, c - 1.6, -0.81, 0.38, 0.09)
                for y in (a + 2, c - 2):
                    b.box("ash", r + 0.46, r + 1.16, y - 0.64, y + 0.64, -1.67, 1.26, 0.08)


def forge_shell(site):
    b = site.main
    # The bands share a ridge line. The front band carries deep bronze expansion joints,
    # while the broader northern bands have bolted graphite shells.
    profiles = [
        (-30, -15.0, 7.8, -7.2, 4.1, 18.3, 17.42),
        (-39, -0.6, 18.6, 6.6, 4.78, 22.94, 18.51),
        (-44.12, 12.85, 32.6, 20.2, 5.38, 23.5, 18.91),
        (-39.32, 27.23, 42.38, 31.11, 6.17, 20.6, 14.93),
    ]
    for j in range(3):

        def bay(u, v, j=j):
            west, low, east, high, base, peak, end = [blend(a, c, v) for a, c in zip(profiles[j], profiles[j + 1])]
            x = blend(west, east, u)
            y = blend(low, high, u) + (5.5 - j * 1.6) * math.sin(PI * u)
            arch = max(0, math.sin(PI * u)) ** 0.87
            z = blend(base, end, u) + (peak - 0.5 * (base + end)) * arch + 1.18 * math.sin(PI * v)
            return x, y, z

        strip(b, bay, "gunmetal", 0, 1, -0.027, 1.027, -2.44, -0.13, 18, cuts=3)
        count = (10, 15, 16)[j]
        for i in range(count):
            u = i / count
            panel = ("ash" if i % 3 else "quartz") if j == 0 else ("smoke" if i % 3 else "panel")
            if i >= count - 3:
                panel = "steel" if j == 0 else "gunmetal"
            strip(b, bay, panel, u + 0.003, (i + 1) / count - 0.003, 0.013, 0.987, -0.35, 0.17, 2, cuts=3)
            trim = "brass" if j == 0 else "gunmetal"
            strip(b, bay, trim, u - 0.007, u + 0.007, 0.004, 0.994, -0.22, 0.51, 1, cuts=4)
            if i % 2 == 0:
                strip(b, bay, "silver" if j == 0 else "steel", u - 0.009, u + 0.009, 0.05, 0.144, 0.23, 0.69, 1)
        for v in (0.0, 1.0):
            strip(b, bay, "bronze", 0, 1, v - 0.018, v + 0.017, -2.63, 0.32, 19)
            strip(b, bay, "brass" if j == 0 else "steel", 0, 1, v - 0.025, v + 0.024, 0.06, 0.43, 19)
        strip(b, bay, "iron", 0.977, 1.007, -0.009, 1.009, -2.79, 0.49, 2, cuts=4)
        strip(b, bay, "enamel", 0.996, 1.013, 0.071, 0.933, -2.18, 0.32, 2, cuts=4)
        strip(b, bay, "gap", 1.01, 1.02, 0.16, 0.84, -1.91, -0.44, 1, cuts=3)
        for v in (0.26, 0.45, 0.64):
            strip(b, bay, "sodium", 1.016, 1.025, v, v + 0.102, -1.6, -0.71, 1)
        if j == 0:
            strip(b, bay, "enamel", .491, .701, .032, .167, .01, .64, 5)
        for i in range(2 if j else 1):
            u = 0.18 if i == 0 else 0.831
            if j == 0:
                u = 0.356

            # The badges follow the local curvature, including the shallow bow
            # across each panel. A layered folded rim covers the standing seam.
            def diamond(mat, size, base, cap, u=u):
                def conform(t, d):
                    dv = size * (0.008 + 0.21 * (1 - abs(2 * t - 1))) * (2 * d - 1)
                    du = size * (0.054 * (2 * t - 1) - 0.035 * dv)
                    return bay(u + du, 0.49 + dv)

                strip(b, conform, mat, 0, 1, 0, 1, base, cap, 4, cuts=2)

            diamond("panel", 1.20, -0.26, 0.58)
            diamond("brass" if j == 0 else "steel", 1.064, 0.39, 0.66)
            diamond("enamel", 0.92, 0.49, 0.79)
            diamond("shade", 0.37, 0.68, 0.86)
    # A long dark central shed, set crosswise over the three arches.
    with b.pose((-3.75, 13.3, 0), rot=0.425):
        b.box("iron", -10.49, 10.48, -17.85, 15.46, 17.04, 23.15, 0.42, 1.12)
        b.box("ash", -10.35, 10.34, -17.94, 15.55, 21.64, 24.09, 0.29, 0.88)
        b.box("enamel", -9.9, 9.9, -18.46, -16.64, 20.06, 22.44, 0.15, 0.28)
        b.box("iron", -5.3, 5.3, -18.86, -17.46, 21.21, 23.64, 0.14, 0.26)
        louvres(b, 0, -18.87, 22.37, 9.93, 1.78, 3, "gunmetal")
        for s in (-1, 1):
            with b.pose(mirror=s):
                for i in range(3):
                    x = 1.44 + i * 0.98
                    b.box("brass", x, x + 0.39, -19.35, -18.3, 21.52, 23.43)
                    b.box("panel", x - 0.11, x + 0.42, -19.48, -18.4, 22.53, 22.87)
        b.box("enamel", -0.85, 0.85, -19.52, -18.64, 20.99, 23.67, 0.08)
        b.box("strip", -0.42, 0.42, -19.63, -18.66, 22.71, 23.08)
        b.box("bronze", -9.42, 9.42, -18.66, -17.22, 23.33, 23.94, 0.09)
        vault(b, (0, -1.0, 24), 9.48, 33.94, "panel", "bone", "wine", 18)
        # Lacquered transverse bridge cap, with bright steel ribs at the joints.
        for mat, w, r in [("gunmetal", 5.04, 9.81), ("inlay", 4.72, 10.02), ("enamel", 3.9, 10.16)]:
            rings = []
            for y in (-1 - w, -1 + w):
                rim = [
                    (r * math.cos(a), y, 24 + r * math.sin(a)) for a in [PI * (0.305 + i * 0.039) for i in range(11)]
                ]
                rings.append(rim + [(-4, y, 31.31), (4, y, 31.31)])
            b.loft(mat, rings)
        for i in range(3):
            x = -1.38 + 1.38 * i
            b.box("iron", x - 0.32, x + 0.32, -3.21, 1.21, 33.76, 34.34, 0.07, 0.17)
        for y in (-18.52, 16.53):
            for x in (-7.22, 7.22):
                b.box("panel", x - 1.66, x + 1.66, y - 0.78, y + 0.78, 20.94, 23.06, 0.22, 0.46)
                b.box("sodium", x - 1.18, x + 1.18, y - 0.82, y + 0.82, 21.54, 22.51, 0.15)
        for s in (-1, 1):
            with b.pose(rot=PI / 2 * s):
                louvres(b, -1, -10.51, 22.58, 18.2, 2.52, 3, "tarnish")
    site.anchor("light", (3.61, -4.31, 23.18), 0.48)


def furnace(site):
    b = site.main
    # The low crimson breather at the south edge and its intake cowling.
    x, y = -5.4, -9.24
    b.lathe(
        ["boot", "iron", "gunmetal", "ash", "brass", "iron", "panel"],
        (x, y),
        [
            (0.02, 6.52),
            (0.75, 6.61),
            (1.21, 6.36),
            (4.34, 6.36),
            (4.72, 6.52),
            (5.68, 6.42),
            (6.16, 6.01),
            (6.23, 5.87),
        ],
        n=24,
    )
    b.lathe(
        ["inlay", "enamel", "enamel", "enamel"],
        (x, y),
        [(6.13, 4.87), (6.71, 4.92), (7.81, 4.26), (8.44, 2.86), (8.63, 1.72)],
        n=20,
    )
    b.disc("panel", (x, y), 1.37, 8.52, 8.91, n=12)
    b.disc("sodium", (x, y), 0.86, 8.93, 9.12, n=12)
    for i in range(16):
        with b.pose((x, y, 0), rot=math.tau * i / 16):
            b.box("iron", 5.86, 6.29, -0.23, 0.23, 5.86, 6.42)
            b.box("steel", 6.13, 6.51, -0.14, 0.14, 0.91, 4.39)
    # A banded base supports the furnace floor. The front yard has its own personnel lock.
    b.box("boot", -31.34, -11.1, -11.32, 21.23, 0.025, 2.39, 0.24, 1.42)
    b.box("gunmetal", -27.48, -10.54, -10.92, 21, 1.32, 7.99, 0.31, 1.78)
    b.box("iron", -20.28, -1.4, -4.04, 13.62, 3.54, 14.01, 0.42, 1.17)
    b.box("panel", -26.19, -13.7, -12.1, -7.92, 0.1, 7.92, 0.27, 1.18)
    b.plate(
        "steel",
        [(-25.9, 0.51), (-25.9, 6.29), (-23.66, 8.18), (-16.29, 8.18), (-14.63, 6.16), (-14.63, 0.51)],
        -12.72,
        -11.72,
        "y",
        0.13,
    )
    b.box("gap", -23.45, -17.2, -12.83, -11.43, 0.44, 6.94, 0.08)
    for x in (-22.99, -20.3):
        b.box("iron", x, x + 2.55, -13, -12.53, 0.61, 6.31, 0.08)
        b.box("window", x + 0.27, x + 2.22, -13.11, -12.77, 4.21, 5.73)
        for j in range(3):
            b.box("steel", x + 0.42, x + 2.13, -13.18, -12.82, 1.13 + j * 0.78, 1.47 + j * 0.78)
    b.box("enamel", -24.39, -16.53, -13.53, -12.61, 6.41, 7.82, 0.11, 0.38)
    b.box("strip", -23.62, -17.58, -13.68, -13.08, 6.48, 6.83)
    for i in range(3):
        b.box("steel" if i == 2 else "deck", -25.37, -15.77, -15.71 + 0.85 * i, -12.14, 0.03, 0.29 * (i + 1), 0.06)
    digits(b, "03", -15.84, -12.83, 3.61, 0.33)
    site.anchor("light", (-20.3, -13.73, 6.04), 0.47)
    # A row of workshop lights recessed into the cutaway behind the round intake.
    b.box("gunmetal", -20, -2.16, -5.3, -3.61, 8.1, 13.77, 0.27, 0.54)
    b.box("gap", -18.94, -2.67, -5.6, -4.44, 9.58, 12.76)
    for k in range(6):
        x = -18.37 + 2.55 * k
        b.box("window" if k % 3 else "wine", x, x + 2.16, -5.73, -5.24, 10.33, 12.26)
    b.box("ash", -19.84, -2, -6.18, -4.21, 12.68, 13.21, 0.1)
    b.box("enamel", -18.62, -2.29, -6.25, -5.82, 12.84, 13.34)
    for k in range(3):
        site.tube(
            "bronze",
            [
                (-2.51, -9.0 - k * 0.78, 6),
                (-1.35, -9.0 - k * 0.78, 8),
                (-1.35, -6.87, 9 + k * 0.88),
                (-1.35, -3.39, 9 + k * 0.88),
            ],
            0.28,
        )
    for i in range(8):
        with b.pose((-5.4, -9.24, 0), rot=math.tau * i / 8):
            b.box("panel", 4.34, 5.62, -0.51, 0.51, 5.71, 6.77, 0.057)
            b.box("brass", 4.55, 5.23, -0.27, 0.27, 6.43, 6.93)
            b.box("smoke", 6.23, 6.51, -1.76, 1.76, 1.42, 3.64)
    b.box("iron", -38.69, -19.05, -1.39, 28.33, 0.06, 5.22, 0.27, 1)
    b.box("boot", -43.96, -23.28, 7.31, 27.47, 0.026, 1.82, 0.24, 0.63)
    for x, y, z in [
        (2.6, -6.6, 15.71),
        (3.1, 3.13, 18.91),
        (-7, 10.6, 19.7),
        (37.06, 25.79, 16.05),
        (27.66, 31.26, 16.18),
        (16.47, 36.78, 17),
    ]:
        with b.pose((x, y, 0), rot=0.56):
            b.box("boot", -2.48, 2.48, -2.28, 2.28, 0.01, 1.99, 0.23, 0.67)
            b.plate(
                "gunmetal",
                [(-2.27, 1.36), (2.27, 1.36), (1.77, z - 5.01), (3.62, z - 1.2), (3.62, z), (-2.18, z)],
                -1.73,
                1.73,
                "y",
                0.17,
            )
            b.box("enamel", -2.09, 1.84, -2, -1.34, 1.62, 4.81, 0.16)
            for k in range(3):
                b.box("steel", -2.03, 1.78, -2.24, -1.31, 5.71 + k * 1.07, 5.98 + k * 1.07)
            b.box("iron", -2.58, 2.21, -1.97, 1.97, z - 2.7, z + 0.58, 0.14, 0.61)
            b.box("bronze", -2.1, 2.08, -2.14, 1.15, z - 2.51, z - 2)
            b.box("gunmetal", -1.27, 1.27, -2.28, 1.34, z - 1.93, z + 0.33, 0.09, 0.38)
            b.box("sodium", -0.84, 0.84, -2.33, -2.16, z - 1.18, z - 0.71)
            b.plate(
                "iron", [(-1.86, z - 0.52), (1.85, z - 0.52), (2.36, z + 1.23), (-1.82, z + 1.52)], -1.72, 1.77, "y"
            )
    # A trio of pressure vessels, nested inside trussed collars.
    for j, (x, y, r) in enumerate(((-41.22, 27.4, 5.07), (-37.27, 38, 5.67), (-26.1, 37.5, 5.36))):
        b.lathe(
            ["boot", "smoke", "iron", "inlay"],
            (x, y),
            [(0, r), (2, r), (2.84, 0.86 * r), (6.37, 0.86 * r), (7.18, r)],
            n=16,
        )
        arc = [(9.68 + r * math.sin(a), r * math.cos(a)) for a in [-0.58 + i * 0.245 for i in range(9)]]
        b.lathe("ash" if j == 0 else "tarnish", (x, y), arc, n=16)
        b.disc("iron", (x, y), r * 1.03, 9.21, 10.12, n=20)
        if j != 2:
            tip = 19.82 + j * 3.14
            b.lathe(
                ["smoke", "bronze", "iron", "gunmetal", "steel", "panel", "gap"], (x, y),
                [(12.19, 3.34), (15.08, 3.36), (15.52, 2.66), (tip - 2.17, 2.45),
                 (tip - 1.95, 2.93), (tip, 2.97), (tip, 2.14), (tip - 2.37, 2.12)],
                n=16,
            )
            b.disc("gap", (x, y), 2.18, tip - 2.46, tip - 2.19, n=16)
            b.disc("enamel", (x, y), 2.61, tip - 3.38, tip - 2.57, n=16)
        b.disc("brass", (x, y), r * 0.3, 9.46 + r, 10.1 + r, n=10)
        b.disc("gunmetal", (x, y), r * 0.19, 9.96 + r, 10.51 + r, n=10)
        b.disc("iron", (x, y), r * 0.12, 10.34 + r, 10.77 + r, n=10)
        b.disc("brass", (x, y), r * 1.04, 9.81, 10.05, n=20)
        b.disc("gunmetal", (x, y), r * 0.982, 7.51, 7.97, n=16)
        for k in range(6):
            with b.pose((x, y, 9.68), rot=math.tau * k / 6):
                rings = []
                for u in (-0.05, 0.05):
                    rings.append(
                        [
                            ((r + d) * math.cos(a), r * u, (r + d) * math.sin(a))
                            for d, angles in [(0.14, range(-1, 6)), (-0.2, range(5, -2, -1))]
                            for a in [k * 0.256 for k in angles]
                        ]
                    )
                b.loft("steel" if k % 2 else "iron", rings)
                b.box("panel", r - 0.28, r + 0.36, -0.4, 0.4, -0.79, 0.71, 0.057)
                b.box("enamel", r + 0.27, r + 0.47, -0.28, 0.28, -0.49, 0.34)
                b.box("iron", r - 0.87, r + 0.06, -0.32, 0.32, -6.68, -1.79)
    for k in (0, 1):
        site.tube(
            "copper" if k else "tarnish",
            [
                (-37.82 + k * 1.39, 39.61, 13.54),
                (-37.82 + k * 1.39, 41.28, 15.48),
                (-37.82 + k * 1.39, 44.31, 15.48),
                (-37.82 + k * 1.39, 45.31, 14.48),
                (-37.82 + k * 1.39, 45.31, 4.7),
                (-37.82 + k * 1.39, 41.66, 4.7),
            ],
            0.41,
        )
    for y in (26.12, 28.66):
        b.rod("bronze", (-46.93, y, 1.61), (-46.93, y, 10.85), 0.18)
        for z in (2.12, 9.68):
            b.rod("gunmetal", (-46.98, y, z), (-45.04, y, z), 0.19)
    for i in range(8):
        z = 2.21 + i * 1.11
        b.rod("silver", (-46.86, 26.06, z), (-46.86, 28.79, z), 0.121)
    site.tube(
        "copper",
        [(-42.28, 29.3, 4.7), (-42.28, 38.44, 4.7), (-38.14, 42.59, 4.7), (-26.29, 42.59, 4.7), (-25.4, 39.23, 4.7)],
        0.56,
    )
    # Pierced cap and a staggered edge on the back gantry.
    for index in range(3):
        x = -12.32 + 8.01 * index
        b.box("shade", x - 3.32, x + 3.32, 36.31, 41.39, 18.16, 18.54, 0.08, 0.56)
        louvres(b, x, 38.87, 18.57, 5.52, 3.55, 5, "smoke", roof=True)
        for side in (-1, 1):
            b.box("brass", x + side * 2.88 - 0.28, x + side * 2.88 + 0.28, 36.92, 40.86, 18.41, 18.91)
    b.box("gunmetal", 16.68, 42.12, 32.59, 46.84, 0.01, 10.73, 0.33, 1.91)
    b.box("iron", 16.23, 42.36, 33.47, 46.88, 9.12, 11.31, 0.23, 1.2)
    for k in range(3):
        x = 21.14 + 8.07 * k
        site.fan(x, 41.08, 11.28, 3.61, "smoke", "bronze")
        with b.pose((x, 46.91, 0), rot=PI):
            louvres(b, 0, -0.04, 5.65, 7, 5.16, 7, "steel")
            for z in (2, 9):
                b.box("enamel", -3.63, 3.63, -0.17, 1.28, z, z + 0.78, 0.095)
    b.box("panel", 23.16, 40.86, 28.14, 36.52, 11.12, 15.18, 0.36, 1.19)
    site.mast(39.15, 34.02, 14.91, 7.23)
    for i in range(4):
        b.box("brass", 39.05, 42.33, 30.23 + i * 1.61, 30.74 + i * 1.61, 6.74, 10.92, 0.13)


def harkonnen(site):
    lane(site, "gunmetal", "brass", "sodium")
    service_bay(site)
    gantry(site, "smoke", "enamel", "wine", "sodium")
    forge_shell(site)
    furnace(site)


def regent(u, v):
    """Ordos. A haunched roof falls away to a beaked east end over the track."""
    x = -38.64 + u * 80.07 + (v - 0.5) * (-2.87 - 2.55 * math.sin(PI * u))
    # The east end is much narrower and higher than the shell on the service side.
    front = -7.94 + 21.3 * max(u, 0) ** 1.5
    # Recess the western eave over the lower canopy. Its ribs meet the rear
    # edge of the canopy instead of cutting through the copper sheets.
    left = min(1., max(0., (.52 - u) * 7.8))
    front += (14.63 - 8.82 * u) * left * left * (3 - 2 * left)
    rear = 38.5 - 4.65 * u + 2.85 * math.sin(PI * u)
    y = blend(front, rear, v)
    arch = max(0, math.sin(PI * v)) ** 0.81
    heel = 12.22 + 5.68 * min(1, u * 2.08)
    crown = 23.88 + 3.04 * math.sin(PI * u) - 3.83 * u
    spring = blend(heel, 15.86 + 1.23 * u, v)
    z = spring + (crown - 0.5 * (heel + 15.86 + 1.23 * u)) * arch
    # The bronze roofs dip towards the green bridge from either side.
    sweep = math.sin(PI * (2 * u - .07))
    z += 5.72 * sweep * sweep * (.65 + .35 * arch)
    return x, y, z


def regent_shell(site):
    b = site.main

    # Lay the sheets in courses like a folded wing. Each rib carries a narrow service rail.
    def surface(v, u):
        return regent(u, v)

    strip(b, surface, "iron", 0, 1, -0.005, 1.005, -2.36, -0.14, 18, cuts=13)
    for i in range(13):
        u = i / 13
        t = (i + 1) / 13
        for a, c, mat in [(0.001, 0.236, "tarnish"), (0.248, 0.66, "bronze"), (0.673, 0.992, "tarnish")]:
            panel = ("copper" if c < 0.9 else "tarnish") if i < 7 else mat
            if (i % 4 == 0 and a > 0.5) or (i > 9 and a < 0.08):
                panel = "bronze"
            strip(b, surface, panel, a, c, u + 0.001, t - 0.002, -0.31, 0.24, 7 if a == 0.248 else 4)
        strip(b, surface, "bronze", 0, 1, u - 0.0077, u + 0.0077, -0.34, 0.53, 15)
        strip(b, surface, "brass" if i % 4 == 0 else "steel", 0.036, 0.92, u - 0.0042, u + 0.0042, 0.39, 0.66, 14)
        for v in (0.048, 0.965):
            strip(b, surface, "iron", v - 0.018, v + 0.019, u - 0.011, u + 0.011, 0.06, 0.71, 1)
    for v in (0, 0.244, 0.665, 1):
        strip(b, regent, "gunmetal", 0, 1, v - 0.014, v + 0.012, -2.64, 0.58, 16)
        strip(b, regent, "brass" if v in (0, 1) else "copper", 0.003, 0.994, v - 0.018, v + 0.017, 0.17, 0.76, 17)
        if v == 0:
            strip(b, regent, "enamel", 0.034, 0.962, -0.023, 0.008, -1.82, -0.45, 17)
            for i in range(10):
                u = 0.038 + 0.093 * i
                strip(b, regent, "panel", u, u + 0.087, -0.031, -0.018, -2.13, -0.32, 2)
                for k in range(3):
                    a = u + 0.009 + k * 0.024
                    strip(b, regent, "window" if i < 6 else "strip", a, a + 0.018, -0.033, -0.027, -1.71, -0.81, 1)
    # A cantilevered crescent in pale ceramic at the western end.
    for u, clad, r in [(0, "porcelain", 0.022), (1, "bronze", 0.014)]:
        strip(b, surface, "smoke", -0.008, 1.008, u - r, u + r, -3.29, 0.19, 21)
        strip(b, surface, clad, -0.011, 1.011, u - r - 0.004, u + r + 0.004, -2.62, 0.73, 22)
        strip(b, surface, "gold", -0.012, 1.012, u - r - 0.006, u - r + 0.002, -2.76, 0.86, 23)
        for v in (0.19, 0.48, 0.75):
            strip(b, surface, "bronze", v, v + 0.027, u - r - 0.007, u + r + 0.006, -2.8, 0.93, 2)
    # Curved inspection strip follows the outside of the east end.
    strip(b, surface, "iron", -0.003, 1.003, 1.012, 1.027, -2.46, 0.21, 19)
    strip(b, surface, "brass", 0.003, 0.994, 1.02, 1.03, -0.21, 0.23, 18)
    for i in range(6):
        v = 0.049 + i * 0.157
        strip(b, surface, "enamel" if i % 2 else "bronze", v, v + 0.13, 1.018, 1.034, -2.22, -0.41, 3)
        strip(b, surface, "turquoise", v + 0.02, v + 0.11, 1.023, 1.038, -1.63, -1.16, 2)
    # Four curved, green louvres step down the sunward side.
    for i in range(4):
        u = 0.098 + i * 0.0769
        v = 0.553 - i * 0.085

        def tab(t, d, u=u, v=v):
            return regent(u + t * 0.069 + (d - 0.5) * 0.021, v + d * 0.152 - t * 0.08)

        strip(b, tab, "gunmetal", 0, 1, 0, 1, -0.15, 0.85, 3, cuts=3)
        strip(b, tab, "bronze", 0.018, 0.982, 0.033, 0.974, 0.67, 1.04, 3, cuts=3)
        strip(b, tab, "enamel", 0.055, 0.95, 0.064, 0.911, 0.86, 1.24, 2, cuts=3)
        for j in range(3):
            strip(b, tab, "shade", 0.11, 0.88, 0.18 + 0.21 * j, 0.25 + 0.21 * j, 1.03, 1.36, 2)
    # Kick back the south struts from their armoured feet. Frame the diagonal vehicle door.
    for i in range(4):
        u = 0.323 + 0.079 * i
        x, y, z = regent(u, 0)
        with b.pose((x, y, 0), rot=math.atan(0.398)):
            b.box("boot", -2.24, 2.24, -7.01, 2.36, 0.018, 1.36, 0.15, 1.29)
            b.box("bronze", -1.92, 1.92, -6.27, 1.93, 0.89, 2.09, 0.15, 1.06)
            b.plate("iron", [(-5.65, 1.21), (-3.3, 1.21), (2.44, z - 0.71), (-0.49, z - 0.78)], -1.42, 1.42, "x", 0.17)
            b.plate("gold", [(-5.4, 1.36), (-4.11, 1.46), (1.54, z - 0.79), (-0.22, z - 0.93)], -1.57, 1.57, "x", 0.066)
            b.plate("bronze", [(-6.01, 1.44), (-5.29, 1.21), (0, z - 1.52), (-0.69, z - 1.74)], -0.93, 0.93, "x")
            b.box("tarnish", -2.15, 2.15, -1.43, 2.4, z - 4.11, z - 0.91, 0.18, 0.49)
            b.box("enamel", -1.77, 1.77, -1.63, 0.69, z - 3.69, z - 2.44, 0.07, 0.29)
            b.box("turquoise", -0.97, 0.97, -6.37, -5.81, 1.82, 2.46, 0.06)
            for k in range(3):
                v = 4.66 + 3.26 * k
                a = -5.85 + (v - 1.42) * 0.388
                b.box("iron", -0.94, 0.94, a - 0.49, a + 1.12, v - 0.29, v + 0.29, 0.054)
                b.box("enamel" if k == 1 else "brass", -0.62, 0.62, a - 0.56, a + 0.46, v - 0.16, v + 0.16)


def regent_bridge(site):
    """Observation cabin. A lozenge of gold ribs around the jade sun screens."""
    b = site.main
    # The long axis of the cabin runs north-west to south-east across the production lane.
    with b.pose((2.26, 18.55, 0), rot=0.56):

        def deck(w, rear, front, cut, h):
            outline = [
                (-w, -front + 2.35 * cut),
                (-w + 0.66 * cut, -front + 0.96 * cut),
                (0, -front),
                (w - 0.66 * cut, -front + 0.96 * cut),
                (w, -front + 2.35 * cut),
                (w, rear - cut),
                (w - cut * 0.9, rear),
                (-w + cut * 0.9, rear),
                (-w, rear - cut),
            ]
            return [(x, y, h) for x, y in outline]

        b.loft(
            ["gunmetal", "bronze", "gold", "bronze", "tarnish"],
            [
                deck(5.85, 20.46, 21.04, 1.3, 17.29),
                deck(6.41, 21.34, 22.64, 1.56, 18.12),
                deck(6.68, 21.48, 22.99, 1.56, 20.39),
                deck(6.63, 21.48, 22.93, 1.55, 21.09),
                deck(5.84, 20.88, 21.92, 1.48, 24.55),
                deck(6.84, 21.27, 22.68, 1.32, 26.67),
            ],
        )
        b.loft(
            ["gold", "iron", "aquamarine", "brass", "gold", "ochre"],
            [
                deck(6.96, 21.52, 23, 1.55, 25.74),
                deck(7.21, 21.94, 23.36, 1.72, 26.55),
                deck(6.42, 21.63, 22.64, 1.71, 26.88),
                deck(6.87, 21.91, 23.06, 1.76, 29.33),
                deck(7.32, 22.14, 23.39, 1.8, 29.56),
                deck(6.96, 21.93, 22.74, 1.6, 30.21),
                deck(5.77, 20.7, 21.81, 1.54, 31.12),
            ],
        )
        b.loft(
            ["bronze", "enamel", "inlay"],
            [
                deck(5.67, 20.63, 21.72, 1.48, 30.95),
                deck(5.71, 20.78, 21.79, 1.49, 31.34),
                deck(5.38, 20.26, 21.51, 1.42, 31.79),
                deck(5.07, 20, 20.96, 1.37, 31.88),
            ],
        )
        b.loft("tarnish", [deck(4.44, 19, 19.83, 1.46, 31.69), deck(4.22, 18.43, 19.57, 1.36, 32.28)])
        for s in (-1, 1):
            with b.pose(mirror=s):
                for i in range(7):
                    y = -18.43 + i * 6.01
                    b.box("bronze", 5.86, 7.05, y - 0.27, y + 0.27, 26.61, 29.47)
                    b.box("brass", 6.39, 7.34, y - 0.12, y + 0.12, 26.47, 29.68)
                    b.box("enamel", 6.87, 7.57, y + 0.61, y + 3.99, 29.51, 30.05, 0.08, 0.19)
                    if i % 2 == 0:
                        b.box("gold", 5.74, 6.91, y - 0.67, y + 0.79, 21.36, 26.34, 0.09)
                        b.box("inlay", 6.73, 7.18, y - 0.4, y + 0.54, 22.81, 24.92, 0.1)
                        b.box("turquoise", 6.89, 7.22, y - 0.38, y + 0.51, 23.76, 24.16)
                for i in range(3):
                    y = -12.94 + i * 11.01
                    b.box("iron", 0.41, 4.59, y - 4.89, y + 4.89, 31.82, 32.66, 0.19, 0.61)
                    b.plate(
                        "aquamarine" if s == -1 else "slate",
                        [(1.01, 32.38), (4.36, 32.28), (4.11, 32.98), (1.05, 33.72)],
                        y - 4.39,
                        y + 4.38,
                        "y",
                        0.071,
                    )
                    b.plate(
                        "ice" if s == 1 else "cool",
                        [(1.1, 33.28), (3.83, 32.72), (3.77, 33.14), (1.14, 33.79)],
                        y - 3.98,
                        y + 3.99,
                        "y",
                    )
                    for dy in (-2.11, 0, 2.11):
                        b.plate(
                            "bronze",
                            [(0.89, 32.91), (4.16, 32.45), (3.94, 33.22), (0.94, 33.92)],
                            y + dy - 0.11,
                            y + dy + 0.11,
                            "y",
                        )
                # Chevron windows facing the exit.
                with b.pose((3, -22.19, 0), rot=0.258):
                    b.box("iron", -3.14, 2.84, -0.58, 0.69, 21.42, 25.41, 0.2, 0.4)
                    b.box("window", -2.82, 2.53, -0.76, -0.34, 22.1, 24.64, 0.1, 0.18)
                    for i in range(3):
                        x = -1.52 + 1.35 * i
                        b.box("bronze", x - 0.13, x + 0.13, -0.98, -0.38, 21.99, 24.82)
                    b.box("brass", -3.26, 3.01, -1.05, 0.45, 24.72, 25.35, 0.17, 0.42)
                    b.box("bronze", -2.85, 2.75, -1.04, 0.36, 26.22, 27.18, 0.15, 0.41)
                    b.box("turquoise", -2.34, 2.14, -1.11, -0.33, 26.64, 26.98)
        b.box("gold", -0.72, 0.72, -19.49, 18.95, 32.07, 33.95, 0.19, 0.53)
        b.box("ivory", -0.44, 0.44, -17.29, 14.24, 33.76, 34.21, 0.13)
        b.box("enamel", -0.95, 0.95, -23.36, -21.04, 20.73, 29.83, 0.24, 0.31)
        b.box("brass", -0.59, 0.58, -23.58, -21.56, 21.38, 29.44, 0.14)
        b.box("turquoise", -0.26, 0.26, -23.78, -22.33, 26.64, 28.92)
        for side in (-1, 1):
            x = side * 3.13
            b.disc("bronze", (x, 16.91), 1.69, 32.11, 32.63, n=12)
            b.disc("inlay", (x, 16.91), 1.21, 32.54, 32.95, n=12)
        with b.pose((0, 21.43, 0), rot=PI):
            b.plate(
                "bronze",
                [(-5.41, 19.28), (5.41, 19.28), (5.92, 23.61), (4.59, 25.54), (-4.59, 25.54), (-5.92, 23.61)],
                -1.11,
                1.24,
                "y",
                0.13,
            )
            louvres(b, 0, -1.21, 22.58, 8.52, 4.03, 5, "tarnish")
            for x in (-4.31, 4.31):
                b.box("gold", x - 0.23, x + 0.23, -1.81, -0.44, 20.06, 25.15, 0.079)
                b.box("turquoise", x - 0.34, x + 0.34, -1.82, -0.68, 27.04, 29.03)
            for i in range(3):
                x = -3.27 + i * 3.23
                b.box("bronze", x - 0.12, x + 0.12, -0.84, 0.51, 26.57, 29.57)
                b.box("enamel", x - 0.84, x + 0.84, -0.93, 0.36, 29.44, 30.19)
    site.mast(-4.07, 34.54, 32.93, 7.65, wind=True)
    site.anchor("light", (14.52, -1.53, 23.46), 0.56)


def regent_yard(site):
    b = site.main

    # The control block under the low western end, with capsule tanks under its bright rim.
    def podium(x, y, south, north):
        return [
            (x + 1.6, south),
            (y - 1.6, south),
            (y, south + 1.6),
            (y, 14.4 - y),
            (14.4 - north, north),
            (x + 1.6, north),
            (x, north - 1.6),
            (x, south + 1.6),
        ]

    b.plate("boot", podium(-40.21, -11.89, -7.32, 38.71), 0.02, 3.04, bevel=0.42)
    b.plate("iron", podium(-38.23, -12.97, -6.47, 37.93), 2.34, 11.04, bevel=0.41)
    b.plate("bronze", podium(-38.36, -14.21, -5.27, 37.11), 9.76, 14.18, bevel=0.27)
    outline = [(-6, 8.11), (37.79, 8.11), (37.79, 14.31)]
    outline.extend(
        [
            (-6.31 + 43.61 * i / 14, 11.14 + 3.68 * i / 14 + 9.34 * math.sin(PI * i / 14) ** 0.81)
            for i in reversed(range(14))
        ]
    )
    b.plate("tarnish", outline, -39.62, -32.06, "x", 0.22)
    with b.pose((-39.59, 14.26, 0), rot=-PI / 2):
        b.box("bronze", -15.53, 15.53, -0.42, 3.73, 9.87, 14.11, 0.16, 0.51)
        b.box("iron", -11.82, 11.82, -0.68, 1.88, 14.16, 18.62, 0.16, 0.57)
        louvres(b, 0, -0.72, 16.38, 21.13, 3.9, 5, "bronze")
        for i in range(7):
            x = -15.11 + i * 4.36
            b.box("gunmetal", x, x + 3.92, -0.65, 1.66, 10.32, 13.63, 0.18, 0.55)
            b.box("aquamarine" if i % 2 else "cool", x + 0.37, x + 3.56, -0.88, 1.39, 10.86, 13.22, 0.11, 0.41)
        for k in (-1, 1):
            b.box("brass", -16, 16, -0.95, 2.1, 11.92 + k * 1.86, 12.34 + k * 1.86)
    for i in range(3):
        x, y = (-42.26 + i * 0.59, 6.42 + 8.81 * i)
        b.lathe(
            ["boot", "brass", "iron", "bronze", "gold", "bronze", "brass", "ochre", "gold"],
            (x, y),
            [
                (0.02, 4.27),
                (1.32, 4.27),
                (1.73, 3.67),
                (7.13, 3.67),
                (7.43, 4.08),
                (8.21, 4.08),
                (8.53, 3.72),
                (9.71, 3.49),
                (10.82, 2.59),
                (11.52, 1.21),
            ],
            n=18,
        )
        b.disc("inlay", (x, y), 3.88, 5.17, 6.38, n=18)
        b.disc("gunmetal", (x, y), 1.27, 11.25, 11.86, n=12)
        b.disc("turquoise", (x, y), 0.76, 11.69, 12.04, n=12)
        for k in range(6):
            with b.pose((x, y, 0), rot=math.tau * k / 6):
                b.box("tarnish", 3.42, 3.92, -0.27, 0.27, 1.09, 7.24)
    # Flared copper canopy over the southern access lock.
    with b.pose((-24.12, -4.26, 0), rot=-0.23):
        b.box("boot", -8.86, 8.86, -9.41, 12.34, 0, 2.03, 0.22, 1.16)
        b.box("bronze", -8.16, 8.16, -9.31, 11.4, 1.55, 7.22, 0.21, 0.78)
        b.box("iron", -8.46, 8.46, -9.56, 11.16, 6.27, 7.46, 0.14, 0.67)
        b.box("gunmetal", -6.74, 6.74, -9.65, 6.36, 1.27, 6.41, 0.2, 1.34)
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.box("inlay", 0.13, 4.1, -9.88, -9.03, 1.03, 6.16, 0.11)
                b.box("aquamarine", 0.41, 3.81, -10.03, -9.45, 3.94, 5.42, 0.19)
                b.box("brass", 0.63, 3.5, -10.21, -9.37, 2.56, 2.93)
                b.box("strip", 4.48, 5.05, -9.82, -9.06, 2.44, 5.64)
                b.box("bronze", 5.09, 6.27, -9.92, -9.41, 1.3, 6.62, 0.12)
        b.box("enamel", -6.44, 6.44, -10.04, -8.71, 5.92, 7.13, 0.14, 0.31)

        def wing(u, v):
            # Each blade climbs east from the low western boot, turning into
            # the ribs over the yard. Splay the ends to shade the service lock.
            bow = math.sin(PI * u)
            return (
                blend(-6.43 - 9.16 * v, 21.76 + 1.53 * v, u),
                blend(-9.46 + 22.38 * v, -3.49 + 18.11 * v, u) + 1.87 * bow,
                blend(7.81 + 8.04 * v, 20.82 + 5.34 * v, u) + (5.17 + 3.13 * v) * bow,
            )

        strip(b, wing, "ebony", 0, 1, 0, 1, -2.37, .1, 16, cuts=5)
        for i, mat in enumerate(("brass", "tarnish", "bronze", "tarnish", "bronze")):
            v = i * .2
            strip(b, wing, mat, .014, .994, v + .005, v + .198, -.26, .77, 16, .052, cuts=2)
            strip(b, wing, "bronze", -.012, 1, v - .019, v + .021, -1.3, .92, 17)
            strip(b, wing, "gold", -.005, .997, v - .009, v + .008, .67, 1.06, 16)
            strip(b, wing, "inlay", .016, .212, v + .024, v + .174, .52, .94, 3)
            strip(b, wing, "gold", -.008, .037, v + .003, v + .193, -1.38, 1.02, 2)
            for x in (.184, .818):
                strip(b, wing, "bronze", x, x + .016, v + .031, v + .161, .46, .92, 1)
        strip(b, wing, "gold", .016, 1.01, -.036, .01, -1.82, .98, 16)
        strip(b, wing, "enamel", .41, .98, -.042, -.034, -1.35, -.31, 12)
        strip(b, wing, "bronze", 0, 1, .95, 1.04, -4.11, 1.04, 18)
        strip(b, wing, "brass", 0, 1.01, .986, 1.014, .77, 1.24, 18)
        # Recessed inspection covers sit flush with the sloping sheets.
        for i in (1, 3):
            v = .2 * i
            strip(b, wing, "bronze", .557, .757, v + .019, v + .188, .26, .86, 4)
            strip(b, wing, "panel", .581, .731, v + .048, v + .158, .53, .92, 3)
            for k in range(5):
                x = .584 + k * .031
                strip(b, wing, "brass", x, x + .012, v + .048, v + .158, .68, 1.08, 1)
        # Chamfered piers and a thin arch in the shadow below the leading edge.
        for u in (.07, .471):
            x, y, z = wing(u, .09)
            b.box("bronze", x - .67, x + .67, y - .74, y + .84, 6.82, z - 1.69, .12, .32)
        strip(b, wing, "bronze", .05, .96, .07, .117, -3.79, -1.48, 16)
        for i in range(2):
            b.box("tarnish", -5.61, 5.61, -11.64 + i * 0.79, -9.26, 0.035, 0.56 + i * 0.46, 0.065)
            b.box("gold", -5.23, 5.23, -11.71 + i * 0.79, -11.43 + i * 0.79, 0.28 + i * 0.45, 0.45 + i * 0.45)
        b.box("ice", -2.23, 2.23, -10.23, -9.72, 6.23, 6.71)
    # An aquamarine sight glass above a pale spherical receiver.
    x, y = -10.89, -9.11
    b.lathe(
        ["boot", "iron", "brass", "ochre", "gold", "inlay", "brass", "panel"],
        (x, y),
        [
            (0.02, 5.31),
            (0.91, 5.51),
            (1.86, 4.23),
            (3.91, 5),
            (5.16, 4.78),
            (6.21, 4.29),
            (6.48, 4.31),
            (7.73, 3.51),
            (8.32, 2.81),
        ],
        n=20,
    )
    b.lathe(
        ["bronze", "glass", "aquamarine", "aquamarine", "aquamarine", "cool"],
        (x, y),
        [(8, 2.21), (8.52, 2.91), (9.34, 3.1), (10.13, 2.96), (11.41, 2.61), (12.48, 1.63), (12.86, 0.52)],
        n=20,
    )
    b.disc("gold", (x, y), 0.88, 12.68, 13.21, n=12)
    b.disc("turquoise", (x, y), 3.22, 8.87, 9.31, n=20)
    b.disc("bronze", (x, y), 5.08, 3.54, 4.19, n=20)
    b.disc("enamel", (x, y), 5.16, 3.81, 4.11, n=20)
    for i in range(5):
        with b.pose((x, y, 0), rot=math.tau * i / 5):
            b.plate(
                "tarnish", [(3.76, 0.7), (5.38, 0.7), (5.43, 4.09), (4.55, 6.54), (4, 6.54)], -0.44, 0.44, "y", 0.103
            )
            b.box("gold", 5.04, 5.49, -0.29, 0.29, 1.33, 3.66)
            b.box("shade", 4.81, 5.56, -0.52, 0.52, 3.17, 4.39, 0.11)
            b.rod("bronze", (3, 0, 7.58), (3, 0, 11.39), 0.16)
            b.rod("gold", (3, 0, 11.39), (0.5, 0, 13.06), 0.17)
    site.anchor("light", (x, y - 3.13, 9.12), 0.52)
    # Rear cooling ducts and inspection bridge.
    b.plate(
        "boot",
        [
            (17.1, 32.39),
            (25.92, 23.61),
            (39.11, 23.61),
            (41.63, 26.24),
            (41.63, 44.22),
            (39.01, 46.6),
            (19.31, 46.6),
            (17.1, 44.2),
        ],
        0.02,
        2.43,
        bevel=0.31,
    )
    b.box("bronze", 24.36, 41.1, 28.32, 46.26, 1.93, 12.36, 0.41, 2.24)
    b.box("iron", 16.56, 41.21, 33.21, 46.78, 10.13, 14.11, 0.28, 2.27)
    for i in range(2):
        x = 22.53 + 12.13 * i
        site.fan(x, 40.86, 14.09, 5.04, "tarnish", "brass", 9)
        with b.pose((x, 46.78, 0), rot=PI):
            louvres(b, 0, -0.03, 11.92, 9.72, 3.22, 4, "bronze")
    for x in (29.37, 37.08):
        with b.pose((x, 46.3, 0), rot=PI):
            louvres(b, 0, -0.03, 6.09, 6.08, 6.52, 8, "brass")
    with b.pose((41.15, 36.69, 0), rot=PI / 2):
        b.box("iron", -7.28, 7.71, -0.35, 1.07, 3.01, 11.86, 0.19, 0.28)
        louvres(b, 0.23, -0.39, 7.14, 12.34, 6.51, 8, "bronze")
        for i in range(3):
            x = -5.4 + 5.62 * i
            b.box("gold", x - 0.31, x + 0.31, -0.87, 1.15, 3.27, 10.93)
            b.box("enamel", x - 0.56, x + 0.56, -0.92, 0.26, 6.26, 9.43, 0.09)
        b.box("enamel", -6.27, 6.89, -0.64, 1.47, 11.03, 12.1, 0.12)
        b.box("turquoise", -2.24, 2.26, -0.77, 1.29, 11.15, 11.72)
    with b.pose((-30.61, 38.09, 0), rot=PI):
        b.box("bronze", -7.92, 7.92, -0.61, 2.14, 2.62, 10.51, 0.27, 0.87)
        louvres(b, -0.32, -0.81, 5.31, 13.07, 3.72, 5, "iron")
        for i in range(3):
            x = -6.93 + i * 4.68
            b.box("gunmetal", x, x + 4.03, -0.85, 0.29, 7.34, 10.28, 0.13)
            b.box("aquamarine", x + 0.37, x + 3.68, -0.91, 0.16, 7.61, 9.46)
            b.box("strip", x + 0.71, x + 3.35, -1.04, -0.37, 9.53, 9.99)
        b.box("brass", -7.74, 7.76, -1.16, 2.17, 10.06, 10.61)
    for x in (-15.59, -8.32, -1.08, 6.16, 13.4):
        b.box("bronze", x - 1.16, x + 1.16, 36.59, 41.53, 17.92, 18.76, 0.14, 0.41)
        b.box("gunmetal", x - 0.84, x + 0.84, 37.13, 40.86, 18.42, 19.11, 0.12)
    for i in range(3):
        x = 38.74 + i * 0.92
        site.tube(
            "brass",
            [
                (x, 37.62, 13.54),
                (x, 33.39, 16.71),
                (x, 24.78, 16.71),
                (x, 22.17, 12.35),
                (x, 22.17, 3.31),
                (x, 28.98, 3.31),
            ],
            0.36,
        )


def ordos(site):
    lane(site, "iron", "bronze", "turquoise")
    service_bay(site)
    gantry(site, "tarnish", "inlay", "aquamarine", "turquoise")
    regent_shell(site)
    regent_bridge(site)
    regent_yard(site)


def design(house=0, tint=(0.062, 0.194, 0.46, 1)):
    site = Site(house, "LIGHT", tint)
    (atreides, harkonnen, ordos)[house](site)
    site.build()
    return site


def preview(house=0, tint=(0.062, 0.194, 0.46, 1)):
    return design(house, tint).root


if __name__ == "__main__":
    run(design)
