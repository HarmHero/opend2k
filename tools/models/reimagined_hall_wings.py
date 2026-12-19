"""Retaining walls and service galleries in the heavy factory's local frame."""

import math
from itertools import pairwise

import reimagined_heavy_factory_v3 as bay
from reimagined_factory import louvres


def loading_drum(site, finish, shade, cap, trim):
    b = site.main
    # Leave the two folding jambs their full reach in front of the drum.
    x, y = (35.61, -22.87) if site.house == 4 else (34.68, -24.68)
    c = x, y
    b.lathe(
        ["boot", "steel", shade, finish, shade, trim, "panel", cap],
        c,
        [
            (0.08, 3.91),
            (1.24, 3.91),
            (1.79, 3.82),
            (2.12, 3.78),
            (15.24, 3.62),
            (15.77, 3.92),
            (16.71, 3.92),
            (17.18, 3.52),
            (17.82, 3.52),
        ],
        n=24,
    )
    b.lathe(
        [cap, cap, cap, cap, cap, trim],
        c,
        [(17.65, 3.5), (18.48, 3.41), (19.57, 2.96), (20.28, 2.23), (20.73, 1.49), (21.04, 0.69), (21.06, 0.23)],
        n=28,
    )
    for k in range(12):
        with b.pose((x, y, 0), rot=k * math.pi / 6):
            b.box(shade, -0.39, 0.39, -3.89, -3.39, 2.07, 15.26, 0.13)
            b.box("bronze", -0.29, 0.29, -3.93, -3.53, 12.19, 14.33, 0.093)
    b.lathe([trim, "strip", trim], c, [(15.23, 3.79), (15.64, 4), (16.05, 4), (16.24, 3.89)], n=24)
    site.anchor("light", bay.pos(x, y - 3.82, 15.84), 0.42)


def west_slope(b, skin, iron, edge, inset=0, delivery=False):
    # This side ends at two live neighbouring cells. A clear return under the
    # hall gives the corner room while the toe rests on the outer row.
    b.plate(
        iron,
        [(-25.89, -6.01), (-25.89, -27.33), (-28.08, -27.84), (-35.05, -18.41), (-34.28, -15.44)],
        0.04,
        17.45,
        bevel=0.17,
    )
    # Inset the toe on the trade hall so the short bevels survive
    # reduction near the edge of the occupied lot.
    with b.pose((inset, inset, 0), rot=math.pi / 4):
        b.plate(
            iron,
            [(-47.5, 0.04), (-37.45, 0.04), (-37.42, 15.58), (-29.94, 21.67), (-35.71, 21.67), (-47.5, 2.23)],
            5.69,
            14.76,
            "y",
            0.14,
        )
        for k in range(2):
            y = 5.64 + k * 5.13
            b.plate(
                skin,
                [(-47.9, 1.43), (-45.52, 1.43), (-33.26, 22.27), (-36.13, 22.27), (-47.88, 3.47)],
                y + 0.07,
                y + 5,
                "y",
                0.29,
                2,
            )
            b.plate(
                edge, [(-47.83, 3.72), (-46.31, 4.86), (-36.19, 21.86), (-36.57, 22.12)], y + 0.29, y + 0.88, "y", 0.052
            )
            b.box("bronze", -47.82, -45.97, y + 0.51, y + 4.23, 0.42, 3.52, 0.21)
            b.box("boot", -47.97, -46.41, y + 1.01, y + 3.74, 1.07, 2.47, 0.12)
        if delivery:
            # Cut back the two inner corners parallel to the arm rail.
            # The diagonal garage wall is at x - y = -35 in this frame.
            b.plate(edge, [(-36.15, -.51), (-35.51, -.51), (-29.63, 5.37),
                           (-29.63, 15.43), (-36.15, 15.43)], 21.05, 22.73, bevel=.17)
            b.plate(skin, [(-35.72, .19), (-34.81, .19), (-28.49, 6.51),
                           (-28.49, 14.94), (-35.72, 14.94)], 22.28, 23.45, bevel=.15)
        else:
            b.box(edge, -36.15, -29.63, -0.51, 15.43, 21.05, 22.73, 0.24, 0.38)
            b.box(skin, -35.72, -28.49, 0.19, 14.94, 22.28, 23.45, 0.16, 0.78)


def freight_wing(b, skin, edge):
    # Splayed, folded plates around the toe of the west wall. Only the toe
    # is allowed to widen. Two adjacent cells are open on its north side.
    def span(k):
        a = k / 4
        return [
            (-26.37, -30.13 + 18.28 * a, 20.36),
            (-31.43, -30.32 + 16.19 * a, 17.94),
            (-38.78, -27.74 + 10.98 * a, 6.12),
            (-42.14, -24.76 + 4.03 * a, 2.1),
        ]

    def rib(k):
        row = span(k)
        return row + [(x, y, h - 1.11) for x, y, h in reversed(row)]

    for i in range(4):
        b.loft(skin, [rib(i + 0.03), rib(i + 0.98)], bevel=0.16)
        for p, q in pairwise(span(i + 0.04)):
            b.rod(edge, p, q, 0.31, n=7)
    b.box(edge, -29.47, -25.92, -30.36, -13.02, 19.41, 21.32, 0.37, 0.45)


def service_pier(b, skin, edge):
    # Low radiator cover, fluted underneath. Cut across the return of the north wall.
    with b.pose((-24.86, 27.39, 17.59), rot=math.pi / 4):
        b.box(edge, -9.41, 9.41, -5.47, 5.46, -0.51, 1.08, 0.32, 1.73)
        b.box(skin, -9.16, 9.16, -5.19, 5.24, 0.23, 1.59, 0.23, 1.44)
        b.box("boot", -6.91, 6.91, -3.11, 3.54, 1.14, 1.89, 0.12, 0.87)
        for j in range(9):
            x = -6.04 + j * 1.5
            b.plate(
                "iron", [(x - 0.46, 1.61), (x + 0.07, 1.61), (x + 0.61, 2.43), (x + 0.12, 2.43)], -2.91, 3.38, "y", 0.06
            )
        for s in (-1, 1):
            b.disc("brass", (7.91 * s, 1.8), 0.64, 1.31, 1.83, n=10)
        # Seal and drain pipe on the outer face.
        for x in (-7.23, -4.26, 3.42, 6.72):
            b.plate(edge, [(8.18, -15.52), (8.64, -15.52), (6.37, -2), (5.16, -2.14)], x, x + 0.91, "x", 0.11)
    with b.pose((20.73, 28.11, 0), rot=math.pi):
        b.box("panel", -8.56, 8.52, -2.33, 0.41, 3.04, 21.68, 0.37, 1.12)
        for i in range(3):
            x = -4.89 + 4.87 * i
            b.box(skin, x - 2.36, x + 2.36, -2.69, -1.46, 4.14, 20.83, 0.24)
            b.box("boot", x - 1.73, x + 1.73, -2.84, -1.87, 9.86, 19.11, 0.22)
            louvres(b, x, -2.91, 14.61, 3.08, 8.29, 7, edge)
            b.box("sodium", x - 1.32, x + 1.31, -2.98, -1.87, 7.99, 8.56, 0.11)


def colonnade(site):
    """A low terraced skirt beneath two groups of tall emerald lights."""
    b = site.main
    # The sunken plinth runs under the side of the hall. Narrow terraces
    # below the lights turn with it, then drop to the sand in separate steps.
    path = [
        (26.01, -29.44),
        (31.49, -29.44),
        (38.27, -25.34),
        (45.72, -17.29),
        (45.61, 18.19),
        (39.74, 24.84),
        (32.29, 30.27),
        (25.91, 27.46),
    ]
    lip = [
        (26.01, -28.64),
        (30.64, -28.64),
        (35.42, -25.28),
        (38.93, -19.41),
        (38.94, 19.74),
        (34.74, 25.61),
        (31.04, 27.37),
        (25.91, 26.49),
    ]

    def row(z, t):
        return [(x + t * (u - x), y + t * (v - y), z) for (x, y), (u, v) in zip(path, lip)]

    b.loft(
        ["boot", "iron", "bronze", "tarnish", "tarnish", "bronze", "brass", "tarnish", "earth"],
        [
            row(0.05, 0),
            row(1.42, 0),
            row(2.26, 0.04),
            row(4.3, 0.19),
            row(9.89, 0.83),
            row(11.57, 1.08),
            row(12.12, 0.99),
            row(12.96, 0.97),
            row(13.71, 1.13),
            row(14.03, 1.36),
        ],
    )
    for i in range(7):
        y = -18.01 + i * 5.31
        b.plate(
            "earth",
            [(36.28, 1.41), (46.67, 1.41), (46.67, 3.57), (39.42, 12.31), (36.08, 12.09)],
            y,
            y + 5.22,
            "y",
            0.19,
        )
        b.plate(
            "bronze",
            [(43.37, 2.38), (46.86, 3.17), (46.71, 4.43), (39.83, 12.71), (38.77, 12.36)],
            y + 0.23,
            y + 4.99,
            "y",
            0.25,
        )
        b.plate("iron", [(44.31, 5.67), (45.49, 6.17), (41.36, 11.46), (40.71, 11.14)], y + 0.94, y + 4.27, "y", 0.17)
        b.plate("tarnish", [(44.5, 6.14), (45.3, 6.66), (41.57, 11.17), (41.16, 10.89)], y + 1.41, y + 3.8, "y", 0.063)
        b.plate("brass", [(45.37, 5.77), (45.81, 5.96), (39.81, 13.07), (39.41, 12.64)], y + 0.18, y + 0.87, "y", 0.13)
        b.box("tarnish", 43.66, 47.02, y + 0.28, y + 4.53, 1.57, 3.87, 0.17, 0.48)
    b.box("bronze", 25.92, 31.59, -28.96, 24.61, 1.43, 38.12, 0.49, 3.83)
    b.box("tarnish", 28.14, 36.11, -25.62, 24.31, 12.17, 15.72, 0.38, 1.93)
    b.box("bronze", 28.11, 36.14, -23.41, 23.71, 15.61, 16.31, 0.13, 1.91)
    loading_drum(site, "bronze", "earth", "gold", "brass")
    with b.pose((34.68, -24.68, 0), rot=math.pi / 4):
        b.box("tarnish", -1.32, 1.32, -4.18, -3.09, 4.26, 13.94, 0.17, 0.54)
        b.box("enamel", -0.97, 0.97, -4.26, -3.39, 5.13, 13.16, 0.13, 0.36)
    with b.pose((31.51, 0, 0), rot=math.pi / 2):
        b.box("iron", -24.52, 20.74, -0.48, 4.21, 16.17, 36.91, 0.37, 1.79)
        for k, t in enumerate((-20.41, -12.56, -4.76, 3.17, 11.18)):
            b.box("bronze", t - 3.84, t + 3.84, -1.07, 1.51, 16.21, 37.46, 0.17, 0.56)
            b.box("tarnish", t - 3.42, t + 3.42, -1.29, 0.17, 16.72, 36.71, 0.19, 0.59)
            if k != 2:
                opening = [
                    (t - 2.97, 19.47),
                    (t + 2.97, 19.47),
                    (t + 2.97, 30.31),
                    (t + 1.66, 32.27),
                    (t - 1.66, 32.27),
                    (t - 2.97, 30.31),
                ]
                b.plate("aquamarine", opening, -1.54, -1.06, "y", 0.18)
                b.plate("enamel", [(t + (u - t) * 0.89, h * 0.91 + 2.53) for u, h in opening], -1.64, -1.31, "y", 0.11)
                b.box("brass", t - 3.07, t + 3.01, -2.19, -1.04, 18.34, 19.87, 0.17, 0.37)
                b.box("turquoise", t - 2.63, t + 2.61, -1.81, -1.26, 30.11, 30.67, 0.094)
            else:
                b.box("bronze", t - 3.92, t + 3.92, -3.19, 0.28, 14.49, 38.77, 0.41, 1.73)
                b.box("brass", t - 3.31, t + 3.31, -3.41, -0.12, 26.37, 38.97, 0.18, 0.79)
                b.box("earth", t - 2.69, t + 2.69, -3.55, -2.41, 16.44, 35.88, 0.21, 0.76)
                b.rod("tarnish", (t, -3.64, 17.81), (t, -3.64, 35.77), 1.34, n=14)
                for z in (18.16, 22.72, 33.91):
                    b.disc("brass", (t, -3.64), 1.56, z, z + 0.79, n=16)
            b.box("brass", t - 4.37, t - 3.17, -2.07, 1.54, 16.09, 36.35, 0.17)
        b.box("bronze", -25.38, 18.97, -2.76, 3.14, 32.74, 36.34, 0.26, 1.21)
        b.box("gold", -25.47, 18.96, -2.87, 3.41, 35.84, 37.26, 0.24, 1.41)
        b.box("brass", -25.48, 18.51, -2.41, 3.59, 37.24, 38.92, 0.17, 0.86)
        for k in range(4):
            t = 11.44 + 2.19 * k
            b.rod("bronze", (t, -2.21, 33.27), (t, -5.12, 13.56), 0.74, n=10)


def freight_skirt(site):
    """Low cast flutes and separate cheeks on a deeply inset boiler wall."""
    b = site.main
    # The upper row stops behind the chimney chest, leaving space for the
    # service hatch and for sand to collect along the feet of the ribs.
    b.plate(
        "earth",
        [
            (25.92, -32.83),
            (28.51, -33.16),
            (30.61, -26.44),
            (33.01, -20.47),
            (44.67, -18.48),
            (44.64, 18.79),
            (41.23, 23.72),
            (34.83, 29.24),
            (26.42, 28.87),
        ],
        0.04,
        3.21,
        bevel=0.29,
    )
    b.plate(
        "ebony",
        [
            (26.08, -30.51),
            (28.67, -31.12),
            (31.27, -21.57),
            (39.69, -19.11),
            (39.69, 21.43),
            (33.79, 27.56),
            (26.04, 27.96),
        ],
        0.82,
        7.39,
        bevel=0.41,
    )
    b.box("earth", 25.87, 31.09, -26.14, 25.72, 1.14, 38.46, 0.56, 4.27)
    # A rib softens into a round foot rather than a planar slab. The toe
    # fans out slightly at either end of the bank to follow the plinth.
    for j in range(8):
        offset = j - 3.5
        root = -16.77 + j * 4.86
        t = abs(offset) / 3.5

        def row(x, h, w, root=root, offset=offset):
            k = (x - 29.1) / 17.6
            q = root + k * offset * 0.34
            return [
                (x + dx, q + w * s, z)
                for dx, s, z in (
                    (0, -1, 0.21),
                    (0, -1, h * 0.61),
                    (0.04, -0.96, h * 0.82),
                    (0.07, -0.67, h * 0.964),
                    (0.09, -0.36, h),
                    (0.09, 0.31, h),
                    (0.07, 0.67, h * 0.964),
                    (0.04, 0.96, h * 0.82),
                    (0, 1, h * 0.61),
                    (0, 1, 0.21),
                )
            ]

        profiles = [
            (28.74, 16.49, 2.38),
            (31.19, 16.31, 2.41),
            (33.67, 15.77, 2.44),
            (37.84, 12.41, 2.54),
            (42.73 - t * 0.21, 9.21, 2.65),
            (45.31 - t * 0.37, 7.11, 2.67),
            (46.66 - t * 0.77, 4.67, 2.58),
            (46.92 - t * 0.83, 2.74, 2.41),
            (46.98 - t * 0.87, 0.51, 2.07),
        ]
        b.loft(
            ["panel", "earth", "clay" if j in (1, 5) else "flint", "flint", "flint", "earth", "earth", "earth"],
            [row(*v) for v in profiles],
        )
        # Each cast has one iron fillet cresting the rib and a separate half-buried toe.
        line = [(x, root + (x - 29.1) * offset * 0.019, h - 0.14) for x, h, w in profiles]
        for (x, y, z), (u, v, w) in pairwise(line[1:-1]):
            b.rod("tarnish", (x, y - 0.68, z), (u, v - 0.68, w), 0.31, n=7)
        if j in (0, 3, 7):
            b.box("bronze", 43.13, 46.13 - t * 0.48, root - 1.42, root + 1.42, 0.34, 4.33, 0.39, 0.66)
    # Lower cladding continues around the building at the room behind the boilers.
    for k in range(3):
        x = 32.11 + 3.46 * k
        b.rod("earth", (x, 29.03 - k * 2.39, 1.33), (30.16 + k * 1.78, 26.41 - k * 2.14, 14.31), 2.49, 1.87, n=10)
        b.rod("bronze", (x, 31.22 - k * 2.39, 1.72), (30.16 + k * 1.78, 28.03 - k * 2.14, 14.31), 0.44, 0.38, n=7)
    with b.pose((31.01, 0, 0), rot=math.pi / 2):
        b.box("boot", -21.11, 21.98, -0.38, 1.81, 10.22, 38.84, 0.21, 0.76)
        # Recessed ducting runs to the fan. In front, a single projecting
        # service room with a gilded cornice and tall, narrow signs.
        b.box("tarnish", -22.74, -3.46, -1.24, 2.73, 15.21, 37.83, 0.24, 1.26)
        b.box("brass", -23.19, -3.04, -1.54, 1.92, 36.16, 38.67, 0.26, 1.17)
        for k in range(3):
            y = -19.41 + 5.88 * k
            b.box("sand" if k != 1 else "earth", y - 2.85, y + 2.85, -1.61, 0.71, 16.32, 36.62, 0.19, 0.53)
            b.box("bronze", y - 2.13, y + 2.13, -1.78, -0.91, 17.29, 35.28, 0.21, 0.49)
            b.box("enamel" if k == 1 else "earth", y - 1.68, y + 1.68, -1.91, -0.74, 19.34, 33.34, 0.16, 0.42)
            if k != 1:
                b.box("slate", y - 1.21, y + 1.21, -2.16, -1.67, 26.41, 32.81, 0.073)
                b.box("window", y - 0.86, y + 0.86, -2.29, -1.88, 27.11, 28.61, 0.07)
        for k in range(2):
            x = 4.37 + 10.41 * k
            b.box("earth", x - 5.01, x + 5.01, -0.81, 1.69, 14.91, 36.67, 0.29, 0.72)
            b.box("boot", x - 4.19, x + 4.19, -1.11, 1.28, 16.77, 33.98, 0.22, 0.71)
            louvres(b, x, -1.36, 26.77, 7.02, 12.78, 9, "iron")
            b.box("brass", x - 3.43, x + 3.43, -1.29, -0.89, 18.21, 19.27, 0.1)
        b.box("tarnish", -0.41, 20.72, -1.71, 1.83, 34.41, 37.12, 0.24, 0.63)
        for x in (-1.71, 10, 20.32):
            b.box("bronze", x - 1.01, x + 1.01, -2.03, -0.39, 15.74, 38.31, 0.27, 0.39)
            b.box("earth", x - 0.69, x + 0.69, -2.22, -0.74, 17.61, 35.21, 0.19)
    b.box("bronze", 25.74, 30.23, -30.27, -23.93, 2.21, 35.86, 0.29, 1.3)
    b.box("ochre", 26.18, 30.46, -30.61, -24.86, 17.38, 36.82, 0.33, 1.22)
    loading_drum(site, "sand", "earth", "burnished", "bronze")


def foundry_side(b, armour, trim):
    """Continuous house-colour return and heavy eaves on the foundry."""
    b.box("boot", -23.27, 20.39, -0.64, 1.08, 13.69, 37.46, 0.34, 1.72)
    b.box(armour, -22.87, 19.82, -1.34, 0.62, 14.23, 36.98, 0.33, 1.63)
    # A recessed loading hatch lies below the band.
    for i in range(3):
        x = -18.92 + i * 8.01
        b.box("gunmetal", x - 3.74, x + 3.74, -1.83, -0.64, 14.29, 27.34, 0.21, 0.56)
        b.box("panel", x - 2.67, x + 2.67, -2.16, -1.32, 15.08, 26.21, 0.15, 0.46)
        b.box("boot", x - 2.17, x + 2.17, -2.33, -1.48, 20.73, 25.39, 0.12, 0.43)
        b.box("wine", x - 1.74, x + 1.74, -2.47, -1.73, 21.14, 24.93, 0.11)
        b.box("window", x - 1.56, x + 1.56, -2.56, -1.82, 21.41, 21.94, 0.09)
    b.plate(
        "iron",
        [(-24.88, 26.37), (-4.64, 26.37), (12.48, 36.42), (12.48, 38.04), (-24.88, 38.04)],
        -2.37,
        1.47,
        "y",
        0.26,
    )
    b.plate("enamel", [(-24.71, 26.93), (-4.47, 26.93), (10.36, 35.86), (-24.71, 35.86)], -2.79, -1.73, "y", 0.16)
    b.box(armour, -24.86, 14.93, -3.04, 1.81, 35.76, 38.69, 0.33, 1.48)
    b.box(trim, -24.69, 14.81, -3.16, 1.54, 37.94, 38.89, 0.16, 1.39)
    # Deep radiator vanes rake down at the rear of the roof.
    for i in range(4):
        x = 4.72 + i * 3.93
        b.plate(
            "panel",
            [(x - 1.86, 14.72), (x + 1.86, 14.72), (x + 1.86, 36.41), (x - 1.86, 33.42)],
            -1.87,
            0.81,
            "y",
            0.23,
        )
        b.plate(
            armour,
            [(-6.64, 14.41), (-5.41, 14.41), (-1.47, 34.41), (-0.58, 34.61), (-0.58, 22.17)],
            x - 0.48,
            x + 0.48,
            "x",
            0.17,
        )
        b.plate(
            "bronze", [(-5.87, 16.91), (-5.53, 16.81), (-2.39, 31.61), (-2.73, 31.72)], x - 0.14, x + 0.14, "x", 0.074
        )
    for x in (-21.77, -15.86, -9.94, -4.04):
        b.box("shade", x - 0.17, x + 0.17, -2.91, -2.41, 27.41, 35.91, 0.073)
    b.box("gunmetal", -21.69, -19.77, -3.04, -0.61, 14.84, 37.96, 0.21, 0.57)
    b.box(trim, -21.39, -20.71, -3.26, -1.98, 15.25, 36.44, 0.11)
    b.rod(trim, (17.68, -2.67, 16.36), (17.68, -2.67, 37.21), 0.89, n=10)


def horseshoe(site):
    """The retaining wall sweeps around a recessed court, below the boiler deck."""
    b = site.main
    pale = site.house == 0
    imperial = site.house == 3
    armour = "blue_steel" if pale else "graphite"
    curb = "ice_glaze" if pale else "chalk"
    return_edge = "silver" if pale else "brass" if imperial else "steel"

    # The outer skirt is flared in section. Carry its rim around two quarter
    # circles to the surviving corners of the apron and the north pier.
    def sweep(radius, z):
        pts = [(26.08, -12.89 - radius, z)]
        for y, alpha in ((-12.89, -math.pi / 2), (12.47, 0)):
            pts.extend(
                (
                    28.28 + radius * math.cos(alpha + j * math.pi / 32),
                    y + radius * math.sin(alpha + j * math.pi / 32),
                    z,
                )
                for j in range(17)
            )
        return pts + [(26.08, 12.47 + radius, z)]

    b.loft(
        ["boot", "bronze", armour, armour, armour, "steel", "slate_trim"],
        [
            sweep(17.16, 0.06),
            sweep(17.16, 1.26),
            sweep(17.06, 2.1),
            sweep(16.48, 3.56),
            sweep(13.71, 8.3),
            sweep(12.54, 11.44),
            sweep(12.43, 12.47),
            sweep(12.43, 13.07),
        ],
    )
    b.loft(
        ["iron", return_edge, curb, curb, curb, "silver", "gunmetal"],
        [
            sweep(12.23, 11.92),
            sweep(12.71, 12.39),
            sweep(12.77, 12.96),
            sweep(12.61, 14.54),
            sweep(12.32, 14.89),
            sweep(10.47, 14.89),
            sweep(10.21, 14.52),
            sweep(10.16, 13.04),
        ],
        loop=True,
    )
    b.loft(["boot", "slate_trim"], [sweep(10.72, 12.23), sweep(10.54, 13.22), sweep(9.38, 13.36)])
    for j in range(3 if pale else 2):
        x = 33.26 + j * 1.76
        b.rod(armour if not j else "gunmetal", (x, -12.72, 13.46), (x, 14.42, 13.46), 0.42, n=8)
        for y in (-10.37, 0.96, 12.27):
            b.rod("bronze", (x, y, 13.46), (x, y + 0.58, 13.46), 0.54, n=8)
    # Parallel retaining lugs follow the curve, with the longer lugs on
    # the exposed flank. Each lug is bevelled into the toe of the skirt.
    for sign in (-1, 1):
        for j in range(1, 5):
            phi = sign * j * math.pi / 11
            with b.pose((28.28, -12.89 if sign < 0 else 12.47, 0), rot=phi):
                b.plate(
                    armour,
                    [(11.81, 10.83), (12.97, 12.41), (17.36, 3.28), (17.73, 1.34), (15.11, 1.34)],
                    -0.31,
                    0.31,
                    "y",
                    0.14,
                )
    for k in range(6 if pale else 4):
        y = -10.89 + (4.42 if pale else 7.08) * k
        b.plate(
            "gunmetal",
            [(39.93, 10.76), (41.36, 11.67), (45.99, 3.23), (46.39, 1.44), (44.71, 1.21)],
            y - 0.55,
            y + 0.55,
            "y",
            0.18,
        )
        b.plate(
            return_edge, [(40.43, 10.24), (41.7, 11.31), (42.81, 9.21), (41.93, 8.47)], y - 0.34, y + 0.34, "y", 0.11
        )
    # Front and rear ends of the upper wall are set back from the lip.
    b.box("iron", 25.69, 30.23, -27.32, 22.43, 8.72, 37.76, 0.36, 1.79)
    b.box(armour, 25.86, 29.06, -29.12, -19.24, 2.38, 27.78, 0.41, 1.44)
    b.box("boot", 25.92, 28.77, -29.89, -21.19, 0.47, 7.37, 0.29, 0.86)
    with b.pose((30.13, 0, 0), rot=math.pi / 2):
        if pale:
            # Slim vertical porcelain fins, interrupted by a separate copper
            # expansion joint. Glazing is set well back between the fins.
            b.box("steel", -23.76, 16.58, -0.54, 1.21, 13.51, 37.36, 0.24, 1.78)
            for i in range(6):
                x = -20.42 + i * 6.49
                b.box("slate", x - 3.18, x + 3.18, -0.9, 1.16, 14.46, 36.73, 0.19, 0.53)
                b.box("azure", x - 2.78, x + 2.78, -1.04, -0.11, 15.57, 35.87, 0.17, 0.46)
                if i not in (2, 5):
                    b.box("ice_glaze", x - 2.63, x + 2.22, -1.61, 0.03, 14.41, 36.34, 0.27, 0.54)
                    b.box("chalk", x - 2.36, x + 1.57, -1.76, -0.43, 15.71, 35.22, 0.19, 0.46)
                    b.box("steel", x + 1.76, x + 2.51, -1.91, -0.64, 16.41, 34.41, 0.11)
                else:
                    b.box("iron", x - 2.51, x + 2.54, -1.96, 0.21, 14.19, 38.17, 0.23, 0.41)
                    b.rod("copper", (x, -1.96, 15.41), (x, -1.96, 37.91), 1.58, n=12)
                    for z in (16.76, 28.44, 36.26):
                        b.disc("silver", (x, -1.96), 1.86, z, z + 0.84, n=12)
                b.box("ice", x - 1.86, x + 0.46, -1.94, -1.16, 34.61, 35.11, 0.1)
            b.box("porcelain", -24.52, 17.42, -2.36, 2.21, 35.94, 38.84, 0.32, 1.43)
            b.box("silver", -24.61, 17.81, -2.61, 2.26, 38.39, 39.12, 0.14, 1.41)
            b.box("ice_glaze", -24.31, 17.44, -2.47, 1.46, 39, 39.72, 0.13, 1.46)
        else:
            foundry_side(b, armour, return_edge)
    corner_pier(site, pale, armour, curb, return_edge)


def corner_pier(site, pale, armour, curb, edge):
    """A low cap integrated into the sweep of the surrounding wall."""
    b = site.main
    c = (33.51, -26.91)
    pillar = curb if pale else "graphite"
    b.lathe(
        ["boot", armour, "iron", pillar, pillar, edge, armour],
        c,
        [
            (0.11, 5.08),
            (1.41, 5.08),
            (2.14, 4.91),
            (3.46, 4.82),
            (6.31, 4.71),
            (11.81, 4.33),
            (12.68, 4.51),
            (13.07, 4.27),
        ],
        n=32,
    )
    for j in range(8):
        with b.pose((*c, 0), rot=j * math.pi / 4):
            b.box("iron", -0.21, 0.21, -4.88, -4.06, 3.67, 11.17, 0.084)
    colour = "alabaster" if pale else "steel"
    b.lathe(
        [edge, colour, colour, colour, colour, colour, colour],
        c,
        [
            (12.89, 4.18),
            (13.47, 4.21),
            (14.42, 4.02),
            (15.84, 3.5),
            (16.89, 2.67),
            (17.46, 1.84),
            (17.97, 0.91),
            (18.04, 0.27),
        ],
        n=32,
    )
    if pale:
        b.lathe(["silver", "ice", "silver"], c, [(10.71, 4.42), (11.13, 4.67), (11.83, 4.67), (12.22, 4.42)], n=28)
    site.anchor("light", bay.pos(c[0], c[1] - 3.77, 13.31), 0.48)


def arc_shoulder(site, skin, curb):
    """The west return sweeps behind the rail, where the lot narrows."""
    b = site.main
    # In the ground plane the curved cheek converges on the front roller.
    # Keep the south face open as the jamb parks here.
    base = [
        (-26.01, -29.89),
        (-34.27, -29.89),
        (-41.92, -24.29),
        (-42.28, -21.91),
        (-39.76, -18.54),
        (-30.87, -9.41),
        (-26.18, -5.51),
    ]
    upper = [
        (-26.01, -29.21),
        (-30.77, -29.46),
        (-34.14, -26.91),
        (-35.41, -23.11),
        (-34.86, -19.74),
        (-30.81, -12.49),
        (-26.17, -10.81),
    ]

    def row(z, t):
        return [(x * (1 - t) + a * t, y * (1 - t) + c * t, z) for (x, y), (a, c) in zip(base, upper)]

    b.loft(
        ["boot", skin, skin, "steel", "gunmetal"],
        [row(0.09, 0), row(1.43, 0), row(3.91, 0.068), row(11.62, 0.76), row(12.81, 0.93), row(13.71, 1)],
    )
    # Let the parapet turn towards the lane, with a dark slot between
    # the lip and the wall. It sits just outside the sliding pier track.
    rim = [
        (-34.18, -29.22),
        (-36.84, -28.66),
        (-39.09, -26.44),
        (-40.38, -23.59),
        (-40.28, -21.36),
        (-38.91, -19.02),
        (-35.31, -15.27),
        (-30.16, -11.64),
    ]

    def rail(r, z):
        return [(x + 3.1 * r, y + 1.6 * r, z) for x, y in rim]

    b.loft(
        ["gunmetal", skin, skin, "steel", "slate_trim"],
        [
            rail(0.64, 6.41),
            rail(0.53, 10.48),
            rail(0.28, 13.43),
            rail(0.09, 14.07),
            rail(0.15, 15.46),
            rail(1.37, 15.56),
        ],
    )
    b.loft(
        [skin, curb, "ivory", "silver", "steel", "gunmetal"],
        [
            rail(0.01, 13.89),
            rail(-0.16, 14.33),
            rail(-0.16, 16.76),
            rail(0.03, 17.33),
            rail(0.97, 17.35),
            rail(1.19, 16.68),
            rail(1.17, 14.54),
        ],
        loop=True,
    )
    b.rod(curb, (-33.66, -28.87, 15.41), (-35.74, -28.47, 15.41), 1.58, n=12)
    b.disc(curb, (-34.89, -28.51), 1.59, 14.82, 17.28, n=16, bevel=0.22)
    # A cowl covers the outside corner, with a light by the stop.
    h = (-35.71, -28.58)
    b.lathe(
        [skin, curb, curb, curb], h, [(2.29, 2.12), (10.42, 2.44), (13.67, 2.33), (15.36, 2.11), (16.44, 1.66)], n=20
    )
    b.lathe(
        ["silver", "ice" if site.house == 0 else "sodium", curb, curb],
        h,
        [(11.27, 2.39), (11.94, 2.47), (13.46, 2.49), (13.84, 2.39), (14.16, 2.16)],
        n=20,
    )
    b.box(skin, -30.41, -25.83, -29.62, -11.32, 11.44, 25.61, 0.39, 1.92)
    b.box(curb, -31.51, -25.69, -29.96, -16.31, 20.23, 22.17, 0.29, 1.78)
    for k in range(3):
        y = -25.19 + k * 4.77
        b.box("iron", -31.57, -29.83, y - 1.82, y + 1.82, 13.57, 19.92, 0.17, 0.43)
        b.box("slate", -31.74, -30.42, y - 1.34, y + 1.34, 14.18, 19.16, 0.11, 0.21)
        b.box("strip", -31.89, -30.56, y - 1.22, y + 1.25, 17.41, 18.19, 0.12)


def abutment(site, skin, iron, trim, *, delivery=False):
    """Tie the retaining walls to the common gate track and rear services."""
    b = site.main
    service_pier(b, skin, trim)
    if site.house in (0, 1, 3):
        arc_shoulder(site, "ice_glaze" if site.house == 0 else "graphite", "chalk")
        horseshoe(site)
        return
    west_slope(b, "brass" if site.house == 2 else "linen", iron, trim,
               inset=0.46 if site.house == 2 else 0, delivery=delivery)
    freight_wing(b, "ivory" if site.house != 2 else "gold", "linen")
    b.box(iron, -32.84, -25.72, -29.68, -22.41, 0.03, 18.43, 0.37, 1.64)
    b.box(skin, -31.92, -26.12, -29.88, -21.44, 2.11, 18.62, 0.24, 0.92)
    if site.house == 4:
        freight_skirt(site)
        return
    colonnade(site)
