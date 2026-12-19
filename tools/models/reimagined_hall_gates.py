"""House-specific canopies and a sliding pier for the heavy assembly rig."""

import math
from itertools import pairwise

import reimagined_heavy_factory_v3 as bay


def loading_pier(site, delivery=False):
    """The port jamb extends inward when idle. Parked, it clears the full lane."""
    x, y = -29.49, -33.08
    end = -16.13 if site.house == 0 else -14.46
    b = site.part("bay_pier_l", bay.pos(x, y, 0))
    site.sockets.append(("bay_stop_l", bay.pos(end, y, 0), 1))
    foot = ("ivory", "gunmetal", "bronze", "panel", "earth")[site.house]
    finish = ("alabaster", "iron", "brass", "bronze", "burnished")[site.house]
    body = ("porcelain", "panel", "bronze", "gunmetal", "sand")[site.house]

    def ring(z, r):
        return [(3.68 * r * math.cos(j * math.pi / 12), 2.61 * r * math.sin(j * math.pi / 12), z) for j in range(24)]

    with b.pose(bay.CENTRE, rot=bay.ANGLE), b.pose((x, y, 0)):
        b.loft(
            ["boot", "iron", foot, body, foot, "steel", "ebony", finish, finish, finish, finish, finish],
            [
                ring(z, r)
                for z, r in (
                    (.95 if delivery else .8, .89),
                    (1.57, 1),
                    (2.18, 1),
                    (3.16, 0.94),
                    (10.65, 0.91),
                    (11.48, 0.99),
                    (12.13, 0.99),
                    (12.74, 0.94),
                    (13.67, 0.88),
                    (14.73, 0.72),
                    (15.39, 0.51),
                    (15.84, 0.26),
                    (15.92, 0.08),
                )
            ],
        )
        for k in range(10):
            a = k * math.pi / 5
            u, v = 3.38 * math.cos(a), 2.39 * math.sin(a)
            b.rod(foot, (u, v, 2.52), (u, v, 10.96), 0.22, n=7)
            b.rod("bronze", (u, v, 8.52), (u, v, 10.13), 0.28, n=7)
        b.box("iron", -2.87, 2.84, -2.62, -1.34, 2.12, 2.84, 0.16, 0.37)
        if site.house == 2:
            b.box("enamel", -1.23, 1.23, -2.68, -2.11, 3.17, 9.87, 0.11, 0.23)
        b.box("bronze", -1.56, 1.56, -2.67, -1.81, 10.11, 11.46, 0.11, 0.21)
        b.box("ice" if site.house == 0 else "strip", -1.19, 1.19, -2.71, -2.17, 10.73, 11.12, 0.06)
    g = site.base
    with g.pose(bay.CENTRE, rot=bay.ANGLE):
        g.box("iron", x - 1.42, end + 2.42, y - 1.51, y + 1.51, 0.54, 0.79, 0.07, 0.87)
        for t in (y - 0.88, y + 0.88):
            g.box("silver", x - 1.28, end + 2.12, t - 0.25, t + 0.25, 0.61, 0.8, 0.053)
        g.box("boot", x - 0.78, end + 1.74, y - 0.46, y + 0.46, 0.67, 0.81, 0.07, 0.26)


def sunshade(b, upper, side):
    """Two forward-leaning canopies travel above the knuckle of the header."""
    if upper:
        b.box("chalk", 0.24, 16.71, -1.62, -0.91, -9.17, -0.41, 0.2)
        b.box("silver", 0.14, 16.76, -1.82, -0.99, -5.64, -3.18, 0.16)
        b.box("ice_glaze", 0.27, 16.71, -1.94, -1.08, -5.48, -3.87, 0.11)
        # The extension overhangs the lower leaf. Chamfer the leading edge and
        # leave the bearing behind it free to swing back under the open canopy.
        offset = 1.96 * side
        for x in (2.94 + offset, 11.31 + offset):
            b.plate(
                "iron",
                [(-1.64, -3.99), (-3.41, -6.79), (-7.09, -12.63), (-6.48, -13.01), (-2.51, -8.51), (-1.62, -7.21)],
                x,
                x + 1.24,
                "x",
                0.17,
            )
            b.disc("silver", (-3.43, -6.11), 0.78, x - 0.41, x + 1.42, "x", 12, 0.08)
        with b.pose((7.31 + offset, -2.71, -8.19), rot=-0.78, axis="X"):
            # In this frame -Z points out and down the slope. -Y is the sky-facing surface.
            plan = [(-5.17, 0.14), (5.17, 0.14), (5.17, -8.76), (4.28, -10.19), (-4.29, -10.19), (-5.17, -8.76)]
            b.plate("silver", plan, -0.69, 0.67, "y", 0.18)
            b.plate("fog", [(u * 0.957, v * 0.947 - 0.19) for u, v in plan], -1.11, -0.41, "y", 0.15)
            b.box("ice_glaze", -5.03, 5.03, -1.16, -0.63, -0.99, -0.11, 0.12)
            b.box("ice", -4.29, 4.29, -1.17, -0.72, -9.94, -9.43, 0.11)
            for x in (-4.21, 4.21):
                b.box("enamel", x - 0.35, x + 0.35, -1.25, -0.53, -8.92, -1.17, 0.094)
                b.box("silver", x - 0.41, x + 0.41, -1.31, -0.42, -6.32, -5.81, 0.06)
    else:
        b.box("chalk", 0.26, 16.65, -1.43, -0.91, -9.23, -0.33, 0.16)
        b.box("silver", 0.42, 16.72, -1.6, -1.07, -8.81, -7.46, 0.092)
        b.box("ice_glaze", 0.29, 16.72, -1.68, -1.04, -8.46, -7.62, 0.092)
        for k in range(3):
            x = 2.74 + k * 5.31
            b.box("ivory", x - 2.41, x + 2.41, -1.58, -0.87, -7.22, -0.64, 0.12)
            b.box("ice_glaze", x - 2.03, x + 2.03, -1.71, -1.21, -6.88, -1.13, 0.09)


def forge_gate(b, upper, side, imperial):
    trim = "brass" if imperial else "steel"
    b.box("graphite", 0.27, 16.64, -1.34, -0.67, -9.27, -0.32, 0.19)
    if upper:
        b.box("panel", 0.22, 16.77, -1.53, -1.09, -8.77, -0.57, 0.14, 0.56)
        # Repeated vents are set deep under the gallery on the left. The
        # corrugated hood of the boiler travels with the right header.
        if side < 0:
            b.box("boot", 1.01, 15.92, -1.68, -1.07, -8.14, -1.21, 0.11, 0.44)
            for k in range(6):
                x = 2.26 + 2.41 * k
                b.box("iron", x - 0.69, x + 0.69, -1.84, -1.42, -7.68, -1.61, 0.12)
                b.box("graphite", x - 0.42, x + 0.42, -1.86, -1.47, -7.41, -2.13, 0.061)
            b.box(trim, 0.69, 16.09, -1.94, -1.03, -8.99, -8.06, 0.091)
        else:
            for i in range(3):
                x = 2.8 + 5.23 * i
                b.plate(
                    "ash" if i != 1 else "steel",
                    [(-1.16, -0.64), (-1.16, -8.36), (-4.49, -8.36), (-4.47, -7.11), (-1.94, -2.37), (-1.78, -0.64)],
                    x - 2.57,
                    x + 2.57,
                    "x",
                    0.26,
                )
                b.rod(trim, (x - 1.99, -1.99, -2.31), (x - 1.99, -4.52, -7.92), 0.27, n=7)
    else:
        b.box("inlay", 0.21, 16.77, -1.57, -1.01, -8.94, -0.44, 0.11)
        b.box("enamel", 0.28, 16.75, -1.68, -1.16, -8.63, -0.93, 0.091)
        for x in (4.11, 9.71, 15.39):
            b.box("shade", x - 0.22, x + 0.23, -1.74, -1.32, -8.51, -1.04, 0.077)
        b.box("graphite", 0.24, 16.71, -1.81, -1.14, -9.46, -8.36, 0.094)
        if imperial:
            b.box("gold", 0.31, 16.64, -1.83, -1.43, -8.51, -8.08, 0.063)


def colonnade_gate(b, upper, side):
    """The curving sill and inlaid stripe rise with the outer of the two leaves."""
    b.box("bronze", 0.21, 16.78, -1.47, -0.74, -9.41, -0.27, 0.23)
    if upper:
        for i in range(5):
            x = 1.84 + i * 3.28
            # The projecting drum shadows the upper half of the door. Keep
            # this relief low enough to pass underneath when fully raised.
            depth = 2.13 + (0.89 * math.sin(math.pi * i / 4) if side < 0 else 0)
            b.box("tarnish", x - 1.61, x + 1.61, -depth, -1.12, -8.92, -2.07, 0.14, 0.23)
            b.box("bronze", x - 1.32, x + 1.32, -depth - 0.21, -1.41, -8.76, -2.14, 0.11, 0.41)
            if side < 0:
                b.box("brass", x - 0.69, x + 0.69, -depth - 0.41, -1.61, -8.47, -2.16, 0.23)
            else:
                b.box("iron", x - 0.97, x + 0.97, -depth - 0.47, -1.51, -7.41, -2.27, 0.11, 0.49)
                for z in (-4.41, -6.86):
                    b.box("honey", x - 0.63, x + 0.63, -depth - 0.55, -1.81, z, z + 1.88, 0.16)
        return
    # Carry the band around the corner. A shallower bow in the centre
    # clears the roof of a vehicle leaving the open gate.
    samples = [(x, 3.04 - 1.16 * (x / 22.41) ** 2) for x in (0.12, 3, 7, 10.43, 14.57, 17.4, 20.44, 22.41)]

    def molding(x, q):
        return [
            (x, d, h)
            for d, h in (
                (-1.01, -0.53),
                (-q - 0.23, -0.52),
                (-q - 0.31, -1.1),
                (-q - 0.24, -2.61),
                (-q, -3.24),
                (-q, -8.41),
                (-q + 0.25, -8.87),
                (-1.11, -9.06),
            )
        ]

    b.loft("enamel", [molding(x, d) for x, d in samples])
    b.loft(
        "gold",
        [
            [
                (x, -q - 0.18, -0.41),
                (x, -q - 0.37, -0.71),
                (x, -q - 0.29, -2.62),
                (x, -q, -3.11),
                (x, -q + 0.38, -2.72),
                (x, -q + 0.38, -0.53),
            ]
            for x, q in samples
        ],
    )
    for (x, a), (y, c) in pairwise(samples):
        b.rod("brass", (x, -a, -8.42), (y, -c, -8.42), 0.24, n=8)
        b.rod("honey_edge", (x, -a - 0.39, -1.31), (y, -c - 0.39, -1.31), 0.29, n=8)
        b.disc("bronze", (x, -2.04), 0.27, -a - 0.47, -a + 0.14, "y", n=8)


def hood(b):
    """The port buttress rides on the second leaf. It tucks under the canopy."""
    finish = "limestone"
    edge = "linen"

    def arc(run):
        # Shallow near the cab centre, deep above the tracks.
        return [(-1.04, -0.66), (-2.31, -0.67), (-run - 0.18, -5.84), (-run, -6.79), (-1.04, -6.79)]

    points = [(8.99, 5.93), (11.57, 7.77), (14.91, 8.14), (17.53, 8.55), (19.21, 9.33), (22.46, 9.93)]
    b.loft("bronze", [[(x, y, z) for y, z in arc(run)] for x, run in points])
    for (x, a), (u, c) in pairwise(points):
        b.loft(finish, [[(v, y - 0.34, z + 0.09) for y, z in arc(r)] for v, r in ((x + 0.09, a), (u - 0.07, c))])
        b.rod(edge, (x, -2.61, -0.84), (x, -a - 0.62, -5.84), 0.23)
    b.rod(edge, (22.44, -2.61, -0.84), (22.44, -10.51, -5.84), 0.24)
    b.box(edge, 9.12, 22.26, -2.82, -1.23, -1.26, -0.53, 0.1)


def panels(b, house, upper, side):
    """Clad each half of a leaf in the local frame of its moving hinge."""
    if house == 0:
        sunshade(b, upper, side)
        return
    if house in (1, 3):
        forge_gate(b, upper, side, house == 3)
        return
    if house == 2:
        colonnade_gate(b, upper, side)
        return
    if not upper and side < 0:
        hood(b)
    # Flush hangar doors. The folds are hardware, the broad painted panels
    # belong to the building facade when the door is shut.
    b.box("earth", 0.19, 16.77, -1.32, -0.81, -9.31, -0.34, 0.12)
    colour = "ochre" if side < 0 else "sand"
    for j in range(2):
        x = 0.26 + j * 8.14
        b.box(colour, x, x + 7.97, -1.54, -1.13, -9.17, -0.41, 0.14, 0.31)
        b.box("tarnish", x + 7.26, x + 7.85, -1.7, -1.16, -8.95, -0.57, 0.12)
        if (j == 0) == (side < 0):
            b.box("earth", x + 1.17, x + 5.87, -1.68, -1.27, -8.81, -0.73, 0.11)
            b.box("enamel", x + 1.72, x + 5.36, -1.76, -1.37, -8.64, -0.91, 0.094)
        elif upper:
            b.box("boot", x + 1.04, x + 6.01, -1.63, -1.26, -7.42, -1.42, 0.09)
            b.box("ebony", x + 1.24, x + 5.73, -1.72, -1.43, -7.19, -1.64, 0.06)
            for k in range(2):
                v = x + 1.76 + k * 2.15
                b.box("window", v, v + 1.14, -1.78, -1.43, -6.61, -2.08, 0.08)
        else:
            for z in (-2.32, -7.72):
                b.box("bronze", x + 1.4, x + 5.27, -1.69, -1.12, z, z + 0.43, 0.08)
    if not upper:
        b.box("linen", 0.24, 16.68, -1.84, -1.16, -9.21, -8.38, 0.13)
