"""Heavy production halls. A fixed outer shell surrounds the shared assembly lane."""

import math
from itertools import pairwise

import reimagined_heavy_factory_v3 as bay
from reimagined_factory import louvres
from reimagined_hall_gates import loading_pier
from reimagined_hall_wings import abutment
from reimagined_industrial import rect
from reimagined_sand import Foundry


def flue(site, x, y, foot, top, r, mid, lip):
    """Tall draw stack seated inside a tapered duct with an open, lined crown."""
    b, c = site.main, (x, y)
    b.box("iron", x - 4.1, x + 4.1, y - 4.3, y + 4.3, foot - 0.52, foot + 1.32, 0.17, 0.81)
    b.lathe(
        ["gunmetal", lip, "iron", "bronze", mid, mid, "iron", lip, mid, mid, "bronze", "iron"],
        c,
        [
            (foot + 0.7, 4.12),
            (foot + 1.64, 4.12),
            (foot + 2.23, 3.78),
            (foot + 2.87, 3.78),
            (foot + 3.26, 3.29),
            (foot + 7.13, 3.03),
            (foot + 7.78, r + 0.4),
            (foot + 8.64, r + 0.4),
            (foot + 8.88, r),
            (top - 4.04, r - 0.21),
            (top - 3.72, r + 0.04),
            (top - 3.31, r + 0.04),
            (top - 2.67, r + 0.08),
        ],
        n=20,
    )
    b.lathe(
        [mid, lip, "bronze", lip, "iron", "boot"],
        c,
        [
            (top - 2.83, r + 0.09),
            (top - 1.82, r + 0.38),
            (top - 1.4, r + 0.86),
            (top - 0.4, r + 0.86),
            (top, r + 0.46),
            (top, r - 0.52),
            (top - 3.13, r - 0.68),
        ],
        n=20,
        loop=True,
    )
    b.disc("deep", c, r - 0.57, top - 3.2, top - 2.71, n=20)
    for k in range(8):
        with b.pose((x, y, foot), rot=k * math.pi / 4):
            b.rod("bronze", (0, -3.64, 2.4), (0, -2.91, 7.59), 0.19, n=6)
            b.disc(lip, (0, -3.51), 0.39, 2.42, 3, n=6)
    b.rod("steel", (x - r + 0.37, y - 0.69, foot + 6.84), (x - r + 0.46, y - 0.69, top - 1.48), 0.19, n=6)
    site.exposure.stacks.append((x, y, foot, top))
    site.anchor("flue", bay.pos(x, y, top + 0.08), 0.88)


def mercenary(site):
    """High salt-glazed freight shed with a shallow bank of clerestory vents."""
    b = site.main
    left, ridge, right = -21.42, -10.65, 17.59
    where = -25.8
    back = 11.2
    z_left, z_ridge, z_right = 59.63, 60.87, 48.06
    # A thin lower bay to the rear leaves the tall mono-pitch shed legible.
    b.box("bronze", -21.87, 18.42, 3.54, 22.27, 36.98, 39.12, 0.22, 1.77)
    b.box("sand", -21.36, 18.07, 5.63, 22.35, 38.33, 43.04, 0.21, 1.93)
    b.box("tarnish", -21.66, 17.92, 7.23, 22.49, 42.57, 43.87, 0.21, 1.71)
    b.rim("linen", rect(-21.74, 18.02, 6.53, 22.54, 1.73), 43.37, 44.47, 0.96, bevel=0.13)
    for k in range(5):
        x = -19.12 + k * 7.11
        b.box("earth", x, x + 6.32, 12.41, 20.36, 43.63, 44.36, 0.15, 0.57)
        for j in range(5):
            y = 13.36 + j * 1.35
            b.plate(
                "brass" if k == 1 else "iron",
                [(y, 44.11), (y + 0.21, 44.11), (y + 0.87, 44.84), (y + 0.67, 44.84)],
                x + 0.42,
                x + 5.88,
                "x",
            )
    section = [(left, 36.88), (right, 36.88), (right, z_right), (ridge, z_ridge), (left, z_left)]
    b.plate("earth", section, where, back, "y", 0.21)
    # Coupled tall blades. Broad infill and long, sparse yellow slots read across the bay.
    for sign in (-1, 1):
        with b.pose((0, where if sign < 0 else back, 0), rot=0 if sign < 0 else math.pi), b.pose(mirror=-sign):
            for i in range(7):
                x = -18.83 + i * 5.36
                top = z_ridge - (0.11 if x < ridge else 0.46) * abs(x - ridge) - 1.12
                b.box("tarnish", x - 2.67, x + 2.67, -1.43, 0.93, 37.46, top, 0.14, 0.27)
                b.box(
                    "ochre" if i in (0, 1, 3) else "sand",
                    x - 2.51,
                    x + 2.51,
                    -1.84,
                    0.22,
                    38.41,
                    top - 0.69,
                    0.16,
                    0.33,
                )
                if i in (1, 2, 5):
                    b.box("earth", x - 1.6, x + 1.6, -2.16, -1.08, 39.47, top - 3.52, 0.22, 0.33)
                    b.box("enamel", x - 1.22, x + 1.22, -2.31, -1.36, 40.31, top - 4.64, 0.18)
                    b.rod("bronze", (x - 1.31, -2.3, top - 4.2), (x + 1.33, -2.3, top - 4.2), 0.34)
                if i in (3, 4):
                    b.box("boot", x - 2.12, x + 2.12, -2.21, -0.74, top - 9.17, top - 2.28, 0.19, 0.53)
                    b.box("slate", x - 1.74, x + 1.74, -2.36, -1.14, top - 8.67, top - 2.82, 0.21, 0.33)
                    b.box("strip", x - 1.52, x + 1.52, -2.48, -1.91, top - 3.86, top - 3.02, 0.11)
                b.box("bronze", x - 2.78, x - 2.24, -2.1, -0.74, 38.92, top - 0.17, 0.13)
            for x0, x1, h0, h1 in ((left, ridge, z_left, z_ridge), (ridge, right, z_ridge, z_right)):
                b.plate(
                    "honey_edge",
                    [(x0, h0 - 0.21), (x1, h1 - 0.21), (x1, h1 - 1.57), (x0, h0 - 1.57)],
                    -2.48,
                    0.21,
                    "y",
                    0.11,
                )
    # Recessed ventilators sit under the short eave.
    with b.pose((left, 0, 0), rot=-math.pi / 2):
        for i in range(6):
            x = -7.19 + i * 5.84
            b.box("ochre", x - 2.78, x + 2.78, -0.46, 0.43, 37.61, 59.7, 0.16)
            if i >= 3:
                b.box("earth", x - 2.43, x + 2.43, -1.16, 0.33, 39.21, 58.62, 0.16)
                louvres(b, x, -1.18, 52.11, 4.21, 9.44, 6, "brass")
                b.box("enamel", x - 1.71, x + 1.76, -1.23, -0.33, 39.94, 44.37, 0.13)
            else:
                b.box("tarnish", x - 1.61, x + 1.61, -0.58, 0.33, 38.49, 57.41, 0.11)
    # One uninterrupted rake above the hall, with the opposite pitch reduced
    # to four glazed vents. The panels run down to the boiler plinth.
    for sign, end, height in ((-1, left, z_left), (1, right, z_right)):
        length = math.hypot(end - ridge, z_ridge - height)
        angle = sign * math.atan2(z_ridge - height, abs(end - ridge))
        with b.pose((ridge, 0, z_ridge), rot=angle, axis="Y"), b.pose(mirror=sign):
            b.box("clay_tile", -0.19, length + 0.34, -28.76, 12.61, -0.54, 0.6, 0.11)
            step = 8.21
            for k in range(5):
                y = -28.57 + k * step
                if sign == 1:
                    b.box(
                        "fired" if k % 2 else "honey",
                        0.02,
                        length + 0.37,
                        y + 0.11,
                        y + step - 0.11,
                        0.47,
                        1.19,
                        0.26,
                        0.38,
                    )
                    if k == 3:
                        b.box("bronze", 10.41, 22.74, y + 1.93, y + 6.73, 1.03, 1.48, 0.12, 0.43)
                        b.box("slate", 10.92, 22.22, y + 2.39, y + 6.29, 1.29, 1.69, 0.13, 0.42)
                        for x in (11.64, 21.41):
                            b.box("iron", x - 0.17, x + 0.17, y + 2.24, y + 6.48, 1.49, 1.77)
                else:
                    b.box("linen", -0.06, length + 0.21, y + 0.11, y + step - 0.11, 0.34, 1.07, 0.15, 0.17)
                    b.box("tarnish", 0.8, length - 1.08, y + 0.87, y + 7.61, 0.91, 1.31, 0.16, 0.33)
                    b.box(
                        "enamel" if k == 3 else "earth", 1.24, length - 1.57, y + 1.44, y + 7.14, 1.17, 1.48, 0.11, 0.44
                    )
                    if k != 3:
                        for x in (2.31, 3.94, 5.57, 7.2):
                            b.box("tarnish", x, x + 0.39, y + 1.43, y + 7.23, 1.33, 1.59, 0.08)
                b.plate(
                    "honey_edge",
                    [(y - 0.34, 0.63), (y + 1.02, 0.63), (y + 0.91, 1.43), (y + 0.67, 1.87), (y - 0.13, 1.87)],
                    -0.14,
                    length + 0.56,
                    "x",
                    0.11,
                )
                b.box("linen", 0.09, length + 0.61, y - 0.31, y + 0.73, 1.67, 2.14, 0.11)
            b.box("linen", 0.04, length + 0.42, 11.74, 12.94, 0.09, 1.71, 0.14)
            b.box("linen", length - 0.36, length + 0.81, -28.96, 12.89, -0.42, 1.54, 0.16, 0.32)
    b.box("brass", ridge - 0.92, ridge + 1.38, -28.92, 12.98, 60.14, 62.6, 0.17)
    b.box("linen", ridge - 0.79, ridge + 0.89, -29.07, 13.07, 62.31, 63.04, 0.21)
    # Boiler aisle. A thin copper gutter separates the roof and the dark flue collars.
    b.box("earth", 13.81, 31.72, -25.99, 21.87, 36.17, 39.88, 0.41, 2.52)
    b.box("ochre", 14.49, 31.86, -26.44, 21.96, 38.65, 40.64, 0.19, 2.77)
    b.box("ebony", 15.27, 31.11, -25.44, 21.18, 40.23, 41.27, 0.14, 2.27)
    b.rim("gold", rect(15.09, 31.76, -25.8, 21.68, 2.11), 40.28, 41.89, 1.59, bevel=0.16)
    b.box("bronze", 16.46, 27.92, -20.69, 9.44, 41.09, 43.77, 0.32, 1.86)
    b.box("ebony", 17.23, 27.04, -18.96, 7.42, 43.19, 44.64, 0.28, 2.83)
    x = 22.66
    for y, h in ((-13.84, 76.8), (0.63, 81.1)):
        flue(site, x, y, 44.49, h, 1.88, "ebony", "gold")
    b.rod("bronze", (x, -12.47, 48.05), (x, 0.42, 48.05), 2.13, n=16)
    b.rod("boot", (x, -8.81, 48.05), (x, -5.27, 48.05), 2.46, n=16)
    b.disc("bronze", (x, -21.38), 3.37, 41.11, 43.79, n=16)
    b.lathe("gold", (x, -21.38), [(43.41, 3.17), (44.43, 3.01), (45.55, 2.34), (46.41, 1.57), (46.81, 0.72)], n=20)
    site.anchor("beacon", bay.pos(x, -21.38, 47.02), 0.67)
    for u in (28.77, 29.88):
        b.rod("brass", (u, -19.09, 41.76), (u, 9.38, 41.76), 0.44)
        for y in (-15.61, 4.46):
            b.rod("steel", (u, y - 0.31, 41.76), (u, y + 0.31, 41.76), 0.64)


def insulated_deck(site):
    b = site.main
    b.rim("enamel", rect(2.84, 30.29, -24.86, 21.64, 4.7), 39.54, 40.68, 1.81, bevel=0.13)
    for k in range(2):
        x = 24.51 + k * 1.83
        b.rod("bronze" if k else "enamel", (x, -18.31, 40.67), (x, 8.56, 40.67), 0.87, n=10)
        for y in (-15.36, -4.24, 2.88):
            b.rod("steel", (x, y, 40.67), (x, y + 0.69, 40.67), 1.09, n=10)
    b.disc("silver", (24.83, -20.71), 2.02, 39.91, 41.38, n=18)
    b.disc("red", (24.83, -20.71), 0.91, 41.34, 42.33, n=12)
    site.anchor("beacon", bay.pos(24.83, -20.71, 42.43), 0.46)


def twin_boilers(site, skin, seam, brass):
    """The paired furnaces form one low pill-shaped pressure chest."""
    collar, liner = seam, "earth"
    b, x = site.main, (16.61, 17.14, 17.83, 17.14)[site.house]
    b.box(seam, -0.61, 30.23, -25.22, 21.67, 35.24, 38.56, 0.26, 3.64)
    b.box(skin, -0.28, 30.79, -25.81, 21.9, 37.14, 39.16, 0.24, 3.98)
    b.box(collar, 0.11, 29.88, -24.44, 21.32, 38.58, 39.84, 0.16, 3.57)
    b.rim(brass, rect(-0.42, 30.04, -24.62, 21.6, 3.56), 39.03, 40.14, 0.87, bevel=0.11)
    # The curved end is visible over the front eave. Leave a dark line
    # between this insulated bonnet and the stepped service plinth.
    b.box(seam, x - 7.64, x + 7.82, -23.73, 17.65, 38.01, 41.53, 0.23, 3.8)
    b.box(brass, x - 7.36, x + 7.42, -24.19, 17.68, 40.22, 41.31, 0.12, 4)
    profile = [
        (-24.68, 0.68),
        (-24.29, 2.71),
        (-23.36, 4.41),
        (-21.78, 5.91),
        (-19.28, 6.87),
        (-17.91, 6.99),
        (11.52, 6.99),
        (13.47, 6.66),
        (15.22, 5.71),
        (16.71, 3.92),
        (17.85, 1.71),
    ]
    sheathing = ["gold"] * 4 + ["bronze", "tarnish", "bronze"] if site.house == 2 else skin
    b.lathe(sheathing, (x, 41.37), profile, "y", 32)
    for y in (-18.26, -4.23, 10.77):
        b.lathe(
            [seam, brass, brass, seam],
            (x, 41.37),
            [(y - 0.73, 6.91), (y - 0.52, 7.23), (y + 0.49, 7.23), (y + 0.72, 6.91), (y + 0.67, 6.79)],
            "y",
            32,
            True,
        )
    for s in (-1, 1):
        a = x + 6.79 * s
        b.rod(collar, (a, -18, 42.16), (a, 11.02, 42.16), 0.56, n=10)
        for k in range(5):
            y = -15.61 + k * 6.37
            b.rod(brass, (a, y, 42.16), (a, y + 0.43, 42.16), 0.83, n=10)
    # Upper and lower collars keep the tall flues thin in silhouette.
    flue(site, x, -12.79, 47.31, 72.62 if site.house == 2 else 74.41, 2.24 if site.house == 2 else 1.92, liner, brass)
    flue(site, x, 8.29, 47.31, 76.29 if site.house == 2 else 78.26, 2.33 if site.house == 2 else 2.08, liner, brass)
    if site.house == 0:
        insulated_deck(site)
        return
    for i in range(2):
        u = (7.21 if site.house == 2 else 4.93) + 1.37 * i
        b.rod(collar, (u, -19.67, 40.31), (u, 7.13, 40.31), 0.54, n=10)
        for k in range(3):
            y = -16.11 + k * 9.31
            b.rod(brass, (u, y, 40.31), (u, y + 0.5, 40.31), 0.71, n=10)
    for k in range(8):
        y = -18.11 + k * 3.21
        b.box(seam, 25.11, 28.41, y, y + 2.9, 39.59, 40.41, 0.11, 0.26)
        b.box(liner, 25.53, 27.98, y + 0.51, y + 2.39, 39.94, 40.58, 0.08, 0.17)
    b.lathe(
        [collar, brass, seam, "red", brass],
        (26.81, -21.37),
        [(39.11, 1.46), (40.14, 1.46), (40.68, 1.02), (41.72, 0.84), (43, 0.73), (43.28, 0.54)],
        n=12,
    )
    site.anchor("beacon", bay.pos(26.81, -21.37, 43.32), 0.47)


def vault(b, xy, z, radius, crown, skirt, trim, seam, flattened=0.93):
    """Insulated domes with flush meridian seams and segmented inspection collars."""
    x, y = xy
    b.lathe(
        [seam, trim, skirt, trim, skirt],
        xy,
        [
            (z - 1.42, radius * 1.08),
            (z - 0.62, radius * 1.08),
            (z - 0.18, radius * 1.06),
            (z + 0.41, radius * 1.04),
            (z + 0.79, radius),
            (z + 0.83, radius * 0.96),
        ],
        n=32,
    )
    z += 0.58

    def shell(a, offset=0):
        return z + math.sin(a) * (radius + offset) * flattened, math.cos(a) * (radius + offset)

    stops = [math.radians(v) for v in (0, 7, 16, 25, 34, 42, 51, 60, 69, 76, 82, 87)]
    colour = [skirt] * 2 + [crown] * (len(stops) - 3)
    b.lathe(colour, xy, [shell(a) for a in stops], n=36)
    # Fine flush seams leave the top one continuous highlight at game zoom.
    for j in range(6):
        a = (j + 0.5) * math.pi / 3
        line = []
        for t in stops[1:-1]:
            h, r = shell(t, 0.045)
            line.append((x + math.cos(a) * r, y + math.sin(a) * r, h))
        for p, q in pairwise(line):
            b.rod(skirt, p, q, 0.084, n=5)
    for k in range(8):
        with b.pose((x, y, z), rot=k * math.pi / 4):
            b.box(seam, -0.48, 0.48, radius - 0.39, radius + 0.8, -1.62, 0.31, 0.12)
            b.box(trim, -0.31, 0.31, radius - 0.09, radius + 0.95, -1.24, 0.11, 0.08)
    h = z + radius * flattened
    b.disc(skirt, xy, 1.52, h - 0.27, h + 0.08, n=18)
    b.disc(crown, xy, 1.11, h - 0.04, h + 0.16, n=18)


def arcade(b):
    # Three deeply inset lancets between enamelled piers on the light gallery.
    b.box("chalk", -11.83, 11.83, -1.62, 1.42, 39.32, 54.77, 0.27, 0.68)
    b.box("steel", -9.88, 9.88, -1.87, 0.39, 40.31, 54.36, 0.16, 0.39)
    for x in (-5.91, 0, 5.91):
        b.box("porcelain", x - 2.56, x + 2.56, -2.16, -0.16, 40.66, 54.42, 0.22, 0.46)
        b.box("limestone", x - 1.77, x + 1.77, -2.41, -0.56, 41.49, 53.42, 0.17, 0.33)
        b.box("silver", x - 1.57, x + 1.57, -2.51, -1.11, 43.58, 51.61, 0.14, 0.29)
        b.box("alabaster", x - 1.09, x + 1.09, -2.66, -1.21, 43.91, 51.24, 0.17, 0.31)
    for s in (-1, 1):
        with b.pose(mirror=s):
            b.box("enamel", 9.16, 11.49, -2.46, 0.17, 40.52, 54.81, 0.16)
            b.box("silver", 10.88, 11.64, -2.62, -0.48, 41.17, 54.24, 0.18)
    b.box("porcelain", -11.68, 11.68, -3.39, -0.91, 40.48, 41.78, 0.17, 0.71)
    b.box("silver", -11.68, 11.68, -3.51, -0.82, 41.69, 42.31, 0.11, 0.73)
    b.box("ivory", -11.72, 11.72, -2.89, -1.11, 53.12, 54.48, 0.13, 0.36)


def high_hall(site, skin, trim, seam, pane, lamp):
    """Elevated gallery to the left of the two stacks."""
    b, palace = site.main, site.house == 3
    c = -9.58
    a, bk = -26.37, 18.86
    cap = "gunmetal" if site.house == 0 else "panel"
    b.box(seam, -21.96, 2.92, a, bk, 36.64, 55.01, 0.26, 1.81)
    b.box(trim, -22.24, 3.21, a - 0.67, bk + 0.49, 38.39, 40.46, 0.22, 1.82)
    # Vertical blades over a shaded central opening.
    for sign in (-1, 1):
        with b.pose((c, -27.13 if sign < 0 else 18.81, 0), rot=0 if sign < 0 else math.pi):
            if site.house == 0:
                arcade(b)
                continue
            b.box(skin, -11.3, 11.3, -1.27, 1.42, 39.32, 54.77, 0.27, 0.68)
            b.box(seam, -6.68, 6.68, -1.53, 0.39, 40.19, 54.18, 0.16, 0.47)
            for x in (-5.09, -1.68, 1.68, 5.09):
                b.box(pane, x - 1.42, x + 1.42, -1.72, -1.06, 40.52, 53.79, 0.084)
                b.box(lamp, x - 0.97, x + 0.97, -1.87, -1.38, 41.47, 44.22, 0.14)
                b.box(trim, x - 1.17, x + 1.17, -1.92, -1.41, 46.76, 47.41, 0.066)
            for s in (-1, 1):
                with b.pose(mirror=s):
                    b.box(trim, 6.43, 7.79, -2.16, -1.02, 40.1, 54.08, 0.12)
                    b.box(skin, 8.06, 10.45, -2.27, -1.11, 40.2, 54.26, 0.19)
                    b.box("enamel", 8.84, 9.74, -2.39, -1.42, 42.22, 52.07, 0.064)
                    b.box(skin, 2.77, 3.82, -2.37, -1.42, 40.61, 54.1, 0.084)
            b.box(skin, -9.6, 9.6, -2.37, -1.18, 52.63, 54.46, 0.14, 0.26)
            b.box(trim, -11, 11, -2.26, -1.21, 39.16, 40.76, 0.12, 0.31)
            b.box("bronze", -11.1, 11.1, -2.48, -1.24, 53.79, 54.57, 0.14, 0.23)
            if sign < 0:
                b.box(skin, -11.52, 11.52, -3.92, 0.1, 40.48, 41.63, 0.18, 0.67)
                b.box(trim, -11.67, 11.64, -4.07, -1.59, 41.44, 42.28, 0.14, 0.62)
    for sign in (-1, 1):
        with b.pose((3 if sign > 0 else -21.51, -3.76, 0), rot=sign * math.pi / 2):
            for i in range(6):
                x = -17.93 + i * 7.26
                # A strip on the outer face clears the free corner cell.
                depth = 1.27 if sign > 0 or i not in (2, 3) else 0.83
                b.box(skin, x - 3.45, x + 3.45, -depth, 0.97, 40.32, 54.58, 0.11, 0.21)
                b.box(trim, x - 3.51, x - 2.96, -depth - 0.18, 0.11, 41.72, 53.43, 0.11)
                if i % 2 == 0:
                    b.box(
                        "enamel" if site.house == 0 else seam,
                        x - 1.86,
                        x + 1.86,
                        -depth - 0.14,
                        0.22,
                        41.36,
                        53.91,
                        0.094,
                    )
                else:
                    b.box(pane, x - 1.67, x + 1.67, -depth - 0.16, 0.24, 42.26, 52.51, 0.1)
                    for k in range(4):
                        b.box(trim, x - 1.83, x + 1.83, -depth - 0.23, -0.52, 43.89 + k * 2, 44.21 + k * 2)
    b.box(cap, -22.38, 3.63, -28.71, 20.36, 54.32, 55.76, 0.33, 1.31)
    b.rim(trim, rect(-22.46, 3.68, -28.88, 20.67, 1.48), 55.26, 56.39, 0.76, bevel=0.12)
    b.rim(seam, rect(-21.46, 2.68, -27.62, 19.54, 1.17), 55.42, 56.09, 0.73, bevel=0.09)
    if palace:
        # Gilded corner aprons and raised bronze ridge on the imperial foundry.
        for s in (-1, 1):
            with b.pose((c, -3.89, 0), mirror=s):
                for i in (-1, 1):
                    b.box("brass", 8.3, 12.31, 22.73 * i, 24.51 * i, 54.61, 56.72, 0.16, 0.63)
                    b.disc("gold", (10.63, i * 22.87), 0.86, 56.22, 56.99, n=10)
    if site.house == 0:
        crown, skirt = "pearl", "enamel"
    else:
        crown, skirt = "deep_team", "shade"
    for y in (-15.46, 7.61):
        vault(b, (c, y), 56.25, 10.48, crown, skirt, trim, seam, 0.88)
    # The low separator arches between the two caps.
    arch = [(c + 10.92 * math.cos(i * math.pi / 18), 56.03 + 4.59 * math.sin(i * math.pi / 18)) for i in range(19)]
    rib = "chalk" if site.house == 0 else "gold"
    b.plate(trim, arch, -5.03, -2.89, "y", 0.13)
    for (x, z), (u, h) in pairwise(arch):
        b.rod(rib, (x, -3.93, z), (u, -3.93, h), 1.08, n=12)


def oval_hall(site):
    """Ordos. A bronze drum with twin domes above the loading bay."""
    b, x, f, rear = site.main, -8.42, -20.34, 6.37

    def plan(radius, z):
        return [
            (x + radius * math.cos(a), end + radius * math.sin(a), z)
            for end, offset in ((rear, 0), (f, math.pi))
            for a in (offset + k * math.pi / 20 for k in range(21))
        ]

    b.loft(
        ["bronze", "iron", "enamel", "brass", "tarnish", "brass", "gold", "gold", "brass"],
        [
            plan(13.71, 40.31),
            plan(13.71, 41.08),
            plan(14.03, 41.69),
            plan(14.03, 42.66),
            plan(13.71, 43.04),
            plan(13.67, 48.76),
            plan(13.56, 49.57),
            plan(13.86, 53.01),
            plan(14.04, 55.78),
            plan(14.04, 57.56),
        ],
    )
    # Fluting is continuous around the half-drum. Horizontal shadow lines
    # run beneath the crown and above the smaller intake slots.
    for a0, y in ((0, rear), (math.pi, f)):
        for i in range(19):
            a = a0 + (i + 0.5) * math.pi / 19
            with b.pose((x, y, 0), rot=a + math.pi / 2):
                b.box("bronze", -0.98, 0.98, -14.03, -12.99, 43.17, 48.89, 0.16)
                b.box("earth", -0.61, 0.61, -14.16, -12.98, 43.54, 48.27, 0.1)
                b.box("tarnish", -0.43, 0.43, -14.24, -12.99, 43.82, 47.87, 0.084)
                if i % 4 == 1:
                    b.box("honey_edge", -0.78, 0.78, -14.06, -13.21, 52.47, 55.41, 0.11)
    b.loft(
        ["brass", "gold", "bronze", "gold", "honey", "brass"],
        [
            plan(13.59, 48.79),
            plan(14.15, 49.46),
            plan(14.17, 50.06),
            plan(14.14, 50.57),
            plan(13.74, 50.71),
            plan(13.74, 50.36),
            plan(13.41, 49.78),
        ],
    )
    for s in (-1, 1):
        with b.pose((x + s * 13.53, -6.43, 0), rot=s * math.pi / 2):
            for i in range(4):
                t = -9.93 + i * 6.71
                b.box("bronze", t - 3.24, t + 3.24, -0.43, 0.68, 42.12, 56.21, 0.2, 0.39)
                b.box("enamel", t - 2.88, t + 2.88, -0.56, 0.74, 42.72, 55.8, 0.14, 0.33)
                b.box("aquamarine", t - 2.17, t + 2.17, -0.67, 0.56, 43.23, 54, 0.21, 0.56)
                for j in range(3):
                    v = 44.16 + j * 3.67
                    b.box("gold", t - 2.76, t + 2.76, -0.73, 0.54, v, v + 0.46, 0.071)
    # A single shallow rolled edge, tangent to the two curved ends of the drum.
    b.loft(
        ["bronze", "gold", "honey_edge", "brass", "tarnish", "brass"],
        [
            plan(13.81, 56.73),
            plan(14.14, 57.15),
            plan(14.14, 58.22),
            plan(13.86, 58.54),
            plan(12.81, 58.54),
            plan(12.56, 58.18),
            plan(12.56, 57.78),
        ],
    )
    for y in (f, rear):
        vault(b, (x, y), 57.73, 10.36, "verdigris", "gold", "brass", "bronze", 0.87)
        b.lathe(
            "verdigris",
            (x, y),
            [(64.46, 7.77), (65.61, 6.49), (66.68, 5.13), (67.39, 3.41), (67.87, 0.97)],
            n=36,
        )
        b.disc("gold", (x, y), 1.24, 67.74, 68.12, n=18)
    # The rail rounds the projecting half of the hall and meets the side windows.
    for sign in (-1, 1):
        with b.pose((x, f, 0), mirror=sign):
            b.plate(
                "brass",
                [(0, -14.43), (6.52, -13.21), (11.77, -9.6), (10.46, -6.61), (0, -9.02)],
                41.52,
                43.63,
                bevel=0.23,
            )
            b.rod("gold", (0, -14.43, 42.11), (6.52, -13.21, 42.11), 0.47, n=10)
            b.rod("gold", (6.52, -13.21, 42.11), (11.77, -9.6, 42.11), 0.47, n=10)


def gallery(site, delivery=False):
    b = site.main
    h, o = site.house == 1, site.house == 2
    skin = ("porcelain", "panel", "ochre", "smoke")[site.house]
    metal = ("silver", "iron", "brass", "brass")[site.house]
    seam = ("iron", "boot", "bronze", "boot")[site.house]
    pane = ("azure", "wine", "aquamarine", "slate")[site.house]
    lamp = ("ice", "sodium", "turquoise", "strip")[site.house]
    with b.pose(bay.CENTRE, rot=bay.ANGLE):
        bay.foundation(site, skin, seam, metal, "enamel", flared=True)
        bay.crossing(site, metal, skin, "enamel", lamp, delivery=delivery)
        bay.workshop(site, skin, seam, metal, "enamel", pane, lamp, delivery=delivery)
        abutment(site, skin, seam, metal, delivery=delivery)
        twin_boilers(site, ("ice_glaze", "iron", "brass", "iron")[site.house], seam, "bronze" if h else "brass")
        if o:
            oval_hall(site)
        else:
            high_hall(site, skin, metal, seam, pane, lamp)
    site.fan(*bay.pos(24.26, 14.4, 40.39), 4.12, seam, metal, 7)


def apron(site):
    """The pale loading sill ends at the folded jambs. Keep traffic on open ground."""
    g = site.base
    with g.pose(bay.CENTRE, rot=bay.ANGLE):
        outline = [
            (-26.58, -36.57),
            (-22.81, -40.32),
            (22.46, -40.32),
            (26.87, -36.69),
            (26.87, 21.87),
            (-21.54, 21.87),
            (-21.54, -6.31),
            (-26.58, -11.38),
        ]
        g.plate("boot", outline, 0.04, 0.48, bevel=0.13)
        g.plate("marl", outline, 0.32, 0.61, bevel=0.16)
        for k in range(5):
            y = -20.42 + 8.34 * k
            g.box("deck", -21.13, 21.13, y, y + 8.26, 0.51, 0.66)
        for radius, finish, h in (
            (18.86, "iron", 0.68),
            (17.81, "enamel", 0.76),
            (16.7, "deck", 0.79),
            (8.33, "iron", 0.81),
            (7.81, "paving", 0.86),
        ):
            g.disc(finish, (0, 0), radius, 0.56, h, n=32)
        for k in range(16):
            with g.pose(rot=k * math.pi / 8):
                g.box("steel" if k % 4 else "chalk", 13.1, 14.61, -0.37, 0.37, 0.77, 0.84)
        for i in range(6):
            x = -21.94 + i * 7.31
            for j in range(2):
                y = -39.83 + j * 9.39
                g.box("limestone" if (i + j) % 3 else "marl", x, x + 7.13, y, y + 9.19, 0.47, 0.74, 0.05, 0.22)
        for s in (-1, 1):
            with g.pose(mirror=s):
                g.box("iron", 16.58, 18.16, -28.76, 20.15, 0.42, 0.76)
                g.box("silver", 16.94, 17.33, -28.61, 19.17, 0.73, 0.81)
                g.box("chalk", 0.13, 21.81, -40.36, -39.01, 0.56, 0.81, 0.062)
                g.box("steel", 0.02, 21.62, -39.22, -38.91, 0.56, 0.77, 0.062)
                g.box("tarnish", 22.13, 24.11, -36.81, -9.41, 0.44, 0.73)
                for k in range(10):
                    y = -36.83 + 2.68 * k
                    g.box("bronze", 22.21, 23.96, y, y + 2.07, 0.59, 0.79, 0.07)
                    g.box("boot", 22.71, 23.41, y + 0.37, y + 1.79, 0.72, 0.83)
                for k in range(3):
                    g.box("enamel", 19.14, 20.41, -36.14 + k * 2.7, -34.51 + k * 2.7, 0.57, 0.79, 0.052)


def build(site, delivery=False):
    site.exposure = Foundry(site.house)
    site.paints = dict(
        site.paints,
        fog=("72b3ff", 0.31, 0.09, "glass", 0.34, "76bfff"),
        pearl=("a9c8ee", 0.26, 0.07, "paint", 0.09, "ffffff"),
        ice_glaze=("eef4ff", 0.24, 0.12, "paint", 0, "ffffff"),
        verdigris=("ffd276", 0.32, 0.39, "steel"),
        deep_team=("bcbdc4", 0.21, 0.19, "team"),
        fired=("ff7931", 0.57, 0.08, "steel", 0, "ff7325"),
        marl=("ffedd5", 0.86, 0.04, "paint"),
        limestone=("fff9f6", 0.8, 0.03, "paint"),
        honey=("fca24e", 0.59, 0.08, "steel"),
        linen=("ffe6a5", 0.57, 0.07, "paint"),
        clay_tile=("eda756", 0.65, 0.05, "paint"),
        burnished=("f38d26", 0.21, 0.62, "steel", 0, "fff3bd"),
        blue_steel=("585b61", 0.57, 0.32, "steel"),
        graphite=("463e37", 0.58, 0.26, "steel"),
        alabaster=("fffefe", 0.27, 0.09, "paint", 0.16),
        slate_trim=("403934", 0.61, 0.18, "steel"),
        flint=("927454", 0.83, 0.17, "steel"),
        honey_edge=("ffcd71", 0.58, 0.08, "steel"),
    )
    if not delivery:
        apron(site)
    loading_pier(site, delivery)
    if site.house != 4:
        gallery(site, delivery)
        return
    with site.main.pose(bay.CENTRE, rot=bay.ANGLE):
        bay.foundation(site, "sand", "tarnish", "ivory", "enamel", flared=True)
        bay.crossing(site, "bronze", "sand", "enamel", "strip", delivery=delivery)
        bay.workshop(site, "bone", "tarnish", "brass", "enamel", "slate", "strip", delivery=delivery)
        abutment(site, "sand", "earth", "bronze", delivery=delivery)
        mercenary(site)
    # Power-driven vent, inset in the back service platform.
    site.fan(*bay.pos(25.21, 15.92, 41.55), 3.57, "bronze", "iron", 7)
