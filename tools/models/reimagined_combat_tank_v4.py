"""Reimagined combat tanks. New bodywork on the existing OpenD2K animation rig.

The local axes are the same as the v3 vehicles (+Y forward, Z up). No changes
to steering, footprint, selection, movement or gameplay. The base pack stays intact.
"""
import argparse
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import combat_tank_v3 as V3  # noqa: E402
from reimagined_industrial import Kit, bilateral, export, inset, plane, rect  # noqa: E402

HOUSES = ("ATREIDES", "HARKONNEN", "ORDOS")
FINISH = {
    # Ceramic islands on a smoke-blue steel frame. Only painted markings take player colour.
    "shell": ("e7e2d3", .39, .07, "paint"),
    "ivory": ("f1efe6", .32, .04, "paint"),
    "sand": ("c2b9a2", .52, .12, "paint"),
    "fog": ("a7a499", .49, .19, "paint"),
    "dove": ("858888", .45, .34, "paint"),
    "bone": ("d8cbb1", .50, .14, "paint"),
    "tarnish": ("847668", .47, .28, "paint"),
    "cast": ("4c4947", .57, .43, "steel"),
    "enamel": ("d8d8d8", .45, .16, "team"),
    "shade": ("575854", .56, .28, "paint"),
    "iron": ("3b4042", .49, .62, "steel"),
    "graphite": ("232a30", .45, .4, "steel"),
    "steel": ("787d7c", .39, .56, "steel"),
    "nickel": ("adb1ad", .31, .76, "steel"),
    "burnt": ("574945", .43, .6, "steel"),
    "bronze": ("ad7444", .36, .53, "steel"),
    "gasket": ("13191c", .78, .02, "dark"),
    "black": ("0c1012", .69, .1, "dark"),
    "tyre": ("262425", .76, .01, "rubber"),
    "belt": ("26272a", .66, .25, "track"),
    "shoe": ("494749", .58, .48, "track"),
    "grip": ("625e56", .40, .69, "track"),
    "team": ("ebebeb", .43, .065, "team"),
    "band": ("bbbbbb", .43, .09, "team"),
    "safety": ("efae43", .4, .11, "paint"),
    "lamp": ("ffe4ad", .19, .23, "glass", .88),
    "tail": ("ff3c18", .23, .2, "glass", .79),
    "glass": ("0f343c", .13, .52, "glass"),
    "lagoon": ("326b79", .24, .52, "glass"),
    "surf": ("359394", .155, .44, "glass", .09),
    "opal": ("07303e", .216, .265, "glass", .173, "72deed"),
    "aqua": ("49cadd", .2, .34, "glass", .42),
    "amber": ("ff9b37", .27, .32, "glass", .66),
}


def tread(b):
    # The old open loop and wheel pivots stay. Each shoe and cleat has its own connected island
    # so the engine's Smooth driving pass can advance them around the same loop.
    profile = V3.round_poly(V3.P["track_profile"], .72, 4)
    inner = V3.inset(profile, .43)
    b.loft("belt", [plane(p, x, 'x') for x, p in ((4.10, profile), (7.14, profile), (7.14, inner), (4.10, inner))],
           loop=True)
    for pos, tangent in V3.along(profile, .91):
        normal = Vector((tangent.y, -tangent.x))
        def link(mat, start, end, profile):
            ring = [pos + tangent * i + normal * j for i, j in profile]
            b.loft(mat, [plane(ring, x, 'x') for x in (start, end)])
        link("shoe", 4.01, 7.24, [(-.39, -.19), (.39, -.19), (.39, .095), (.31, .17), (-.31, .17), (-.39, .095)])
        link("grip", 4.19, 7.06, [(-.16, .15), (.14, .15), (.07, .265), (-.11, .265)])
    b.box("black", 4.08, 7.13, -10.66, 8.19, .55, 6.37, .1)
    # Recessed return rollers make visual contact with the upper run. Leave air around the exposed ends.
    for y, z, r in ((-10.88, 5.41, .98), (8.88, 5.57, .81)):
        b.disc("tyre", (y, z), r, 4.37, 7.07, 'x', 12)
        b.disc("iron", (y, z), .67 * r, 4.25, 7.11, 'x', 12)
        b.disc("steel", (y, z), .40 * r, 4.17, 7.19, 'x', 8)
    # A glimmer of the running gear below the floating side fairings.
    for i in range(5):
        ctr = (-8.59 + i * 3.64, 2.12)
        b.disc("tyre", ctr, 1.65, 6.96, 7.51, 'x', 14)
        b.disc("iron", ctr, 1.23, 7.48, 7.60, 'x', 12)
        b.disc("steel", ctr, .53, 7.59, 7.65, 'x', 8)


def wheels(kit, offset):
    for sign, side in ((1, 'R'), (-1, 'L')):
        for name, u, z, r in (("idler", -12.75, 2.45, 1.72), ("sprocket", 10.2, 3.65, 1.75)):
            b = kit.part(name + '_' + side, (offset + sign * 5.6, u, z))
            with b.pose((offset, 0, 0), sign):
                b.lathe(["iron", "shoe", "graphite", "shoe", "iron"], (u, z),
                        [(4.11, r - .20), (4.19, r), (4.66, r), (6.48, r), (7.06, r), (7.22, r - .16)], 'x', 18)
                b.lathe(["grip", "steel", "iron"], (u, z),
                        [(7.20, r * .88), (7.28, r * .88), (7.31, r * .72), (7.20, r * .66)], 'x', 16, True)
                b.lathe(["graphite", "steel", "iron"], (u, z),
                        [(7.16, .78), (7.28, .74), (7.42, .54), (7.45, .49)], 'x', 12)
                b.disc("bronze", (u, z), .27, 7.44, 7.52, 'x', 8)
                b.disc("iron", (u, z), .83, 3.96, 4.16, 'x', 10)
                for i in range(7):
                    a = math.tau * i / 7
                    b.disc("black", (u + .93 * math.sin(a), z + .93 * math.cos(a)), .146, 7.215, 7.25, 'x', 6)


def body_core(b):
    # Suspended bridge with deep shadow under the nose. Keep daylight between the rear pods.
    profile = [(-7.12, 3.39), (-5.91, 2.98), (4.11, 3.03), (5.83, 4.12), (5.89, 5.61),
               (4.28, 6.89), (-4.2, 6.89), (-7.23, 5.61)]
    b.plate("graphite", profile, -4.18, 4.18, "x", .19)
    b.box("iron", -3.76, 3.76, -6.01, 5.41, 5.97, 7.28, .11, .72)
    b.box("black", -3.69, 3.69, -5.13, 5.05, 7.16, 7.68, .06, 1.1)
    b.box("steel", -3.59, 3.59, -4.9, 4.94, 7.5, 7.81, .055, .96)
    # Two narrow supports carry the running lights. Leave the centre in deep shadow.
    b.box("black", -2.87, 2.87, 5.46, 6.13, 4.10, 5.84, .09)
    for i in range(3):
        z = 4.22 + .44 * i
        b.plate("iron", [(5.91, z), (6.34, z + .13), (6.35, z + .26), (5.90, z + .25)],
                -2.61, 2.61, 'x')
    b.box("shade", -2.82, 2.82, -7.52, -6.92, 3.28, 5.73, .13)
    b.box("black", -2.58, 2.58, -7.60, -7.34, 3.88, 5.37, .064)
    for i in range(3):
        z = 4.02 + i * .38
        b.plate("iron", [(-7.48, z), (-7.96, z + .17), (-7.91, z + .27), (-7.51, z + .19)],
                -1.30, 1.30, 'x')
    for s in (-1, 1):
        with b.pose(mirror=s):
            b.plate("graphite", [(5.22, 4.15), (7.08, 3.78), (7.73, 4.16),
                                 (7.71, 5.08), (5.47, 6.05)], 1.14, 3.76, 'x', .12)
            b.box("iron", 1.25, 2.76, 7.41, 7.75, 3.91, 5.16, .08, .11)
            b.lathe(["iron", "nickel", "gasket"], (1.75, 4.55),
                    [(7.36, .60), (7.79, .58), (7.90, .50), (7.95, .41)], 'y', 14)
            b.disc("lamp", (1.75, 4.55), .32, 7.94, 7.97, 'y', 12)
            b.box("amber", 2.44, 2.61, 7.718, 7.79, 4.18, 4.87)
            b.box("steel", 1.21, 2.61, -7.91, -7.56, 3.39, 4.92, .081)
            b.box("gasket", 1.29, 2.56, -8.13, -7.86, 3.59, 4.49, .05)
            b.box("tail", 1.39, 2.45, -8.18, -8.05, 3.85, 4.17, .043)
            b.box("bronze", 1.48, 2.45, -8.08, -7.91, 3.25, 3.45)
            b.disc("steel", (2.76, 4.15), .116, 7.49, 7.77, 'y', 8)


def shoulder(b):
    # The two blue ends follow the side plate around the lower chamfer.
    b.box("graphite", 3.20, 7.82, -6.91, 6.10, 6.02, 7.22, .09, .24)
    def roof(col, y0, y1, trim=False):
        cap = [(3.46, 6.90), (7.79, 6.91), (8.18, 7.01), (7.49, 7.68), (3.84, 7.68), (3.46, 7.40)]
        b.plate(col, cap, y0, y1, 'y', .064)
        if trim:
            b.box("sand", 7.665, 7.888, y0 + .18, y1 - .18, 7.03, 7.23)
    roof("shell", -4.14, 3.21)
    roof("team", -6.62, -4.25, True)
    roof("team", 3.33, 5.97, True)
    for y0, y1, s in ((-7.40, -6.70, -1), (6.04, 6.87, 1)):
        z0, z1 = (6.94, 7.57) if s < 0 else (7.57, 6.94)
        b.plate("fog", [(y0, 6.78), (y1, 6.78), (y1, z1), (y0, z0)], 3.52, 7.58, 'x', .048)
    for a in (-5.74, 4.54):
        b.plate("band", [(4.16, a - .19), (7.11, a + .05), (7.11, a + .28), (4.16, a + .05)], 7.67, 7.71)
        b.box("ivory", 4.42, 5.06, a + .17, a + .30, 7.671, 7.71)
    b.box("iron", 5.87, 7.11, -3.99, -1.54, 7.66, 7.745, .023, .11)
    for i in range(6):
        y = -3.86 + .38 * i
        b.box("steel", 5.97, 7.02, y, y + .145, 7.726, 7.796)
    b.box("shade", 6.06, 6.91, -.85, 2.99, 7.648, 7.744, .044, .20)
    b.box("sand", 6.14, 6.83, -.76, 2.91, 7.729, 7.81, .033, .15)
    for y in (-.33, 2.44):
        b.disc("graphite", (6.48, y), .156, 7.74, 7.825, n=8)
        b.disc("steel", (6.48, y), .099, 7.82, 7.87, n=6)


def frame(b):
    # Both the near and far wall of the loop need to read in a low view.
    web = [(-13.50, 1.29), (-11.6, .99), (-7.6, 1.49), (6.87, 1.49), (10.49, 1.23),
           (10.26, 1.85), (7.38, 6.53), (-7.61, 6.53)]
    b.plate("iron", web, 3.22, 4.04, 'x', .16)
    b.plate("graphite", web, 7.17, 7.84, 'x', .12)
    b.plate("steel", [(-11.49, 1.25), (9.17, 1.25), (8.45, 1.72), (-10.66, 1.76)], 7.60, 7.95, 'x', .047)
    rear = [(-13.44, 1.35), (-12.11, 1.31), (-6.04, 5.87), (-5.9, 6.52), (-7.86, 6.58)]
    front = [(8.91, 1.25), (10.62, 1.36), (7.50, 6.58), (5.74, 6.47), (5.86, 5.83)]
    for brace in (rear, front):
        b.plate("sand", brace, 3.10, 3.62, 'x', .065)
        b.plate("shell", brace, 7.54, 8.29, 'x', .094, 2)
    for x, z in ((-12.14, 1.85), (-7.08, 5.95), (9.42, 1.81), (6.81, 5.94)):
        b.disc("graphite", (x, z), .233, 8.26, 8.31, "x", 8)
        b.disc("steel", (x, z), .148, 8.30, 8.38, "x", 6)
    b.plate("fog", [(-11.17, 1.72), (-6.05, 5.61), (5.41, 5.61), (8.36, 1.72)], 7.68, 7.92, 'x', .09)
    b.box("graphite", 7.8, 8.12, -6.48, 5.98, 1.67, 6.83, .16, .23)
    # Tapered sponson. The blue strip turns into the diagonal, interrupted by a deep bank of fins.
    flank = [(-6.34, 2.84), (-5.35, 1.91), (4.29, 1.91), (5.63, 3.54),
             (5.29, 5.88), (4.33, 6.89), (-4.56, 6.89), (-6.33, 5.29)]
    b.loft(["iron", "shade", "sand"], [plane(poly, x, 'x') for poly, x in
           ((flank, 7.83), (flank, 8.68), (inset(flank, .34), 9.16), (inset(flank, .47), 9.23))])
    b.plate("sand", [(7.37, 6.5), (9.16, 5.25), (9.16, 5.97), (7.56, 7.53)], -4.5, 3.54, 'y', .074)
    b.plate("shell", [(7.42, 7.68), (7.24, 7.48), (9.18, 5.84), (9.35, 6.06)], -4.54, 3.58, 'y', .054)
    b.plate("shell", [(-.44, 3.04), (3.97, 3.04), (5.06, 4.01), (4.80, 5.73), (-.44, 5.73)], 9.18, 9.39, "x", .067)
    b.plate("team", [(-.36, 3.13), (.81, 3.13), (2.39, 5.72), (1.21, 5.72)], 9.38, 9.422, 'x')
    # Stamped mark, three shallow slots and two catches on the pale side cassette.
    for i in range(3):
        y = 2.53 + .43 * i
        b.plate("dove", [(y - .38, 4.14), (y - .20, 4.14), (y + .34, 5.03), (y + .16, 5.03)],
                9.38, 9.413, 'x')
    for y, z in ((4.44, 5.34), (3.81, 3.40), (-.12, 5.36)):
        b.disc("shade", (y, z), .11, 9.37, 9.42, 'x', 6)
    b.box("iron", 9.35, 9.44, 2.29, 3.38, 3.41, 3.69)
    b.box("safety", 9.43, 9.47, 2.36, 2.68, 3.48, 3.62)
    for y in (-4.65, 3.50):
        b.box("graphite", 9.15, 9.33, y - .42, y + .42, 2.40, 2.74, .049)
        b.box("steel", 9.24, 9.38, y - .25, y + .25, 2.47, 2.68, .035)
    b.plate("gasket", rect(-5.43, -.62, 3.02, 5.57, .41), 9.17, 9.42, "x", .049)
    for i in range(9):
        x = -5.14 + i * .465
        b.plate("iron", [(x, 3.28), (x + .19, 3.28), (x + .62, 5.32), (x + .43, 5.32)], 9.39, 9.58, 'x')
    b.box("bronze", 9.42, 9.64, -5.25, -1.05, 4.13, 4.24)
    for y in (-7.94, 6.37):
        b.plate("iron", [(y - .76, 1.85), (y + .59, 1.85), (y + .17, 3.10), (y - 1.16, 3.10)], 7.88, 8.09, "x", .054)


def roundel(b, centre, radius, z, col="sand"):
    b.lathe(["iron", "dove", "nickel", "gasket"], centre,
            [(z - .09, radius * 1.05), (z + .02, radius), (z + .18, radius * .93),
             (z + .21, radius * .87), (z + .22, radius * .81)], n=20)
    b.disc(col, centre, radius * .744, z + .185, z + .27, n=18)
    x, y = centre
    r = radius
    b.box("iron", x - .58 * r, x + .54 * r, y - .96 * r, y - .77 * r, z + .14, z + .35, .033)
    b.box("graphite", x - .48 * r, x + .48 * r, y + .09 * r, y + .21 * r, z + .28, z + .44, .016)
    for k in (-1, 1):
        a = x + k * .36 * r
        b.box("steel", a - .084, a + .084, y, y + .23 * r, z + .23, z + .46)
    for k in range(7):
        a = math.tau * k / 7
        b.disc("iron", (x + .913 * r * math.sin(a), y + .913 * r * math.cos(a)), .065, z + .16, z + .21, n=6)


def flag(b, x, y, z, r=1):
    """Split wing marking. An original three-stroke insignia inlaid on the blue roof."""
    for s in (-1, 1):
        with b.pose((x, y, z), mirror=s):
            for i, span in enumerate((1.0, .66, .40)):
                dy = -.29 * i
                p = [(.064, .14 + dy), (span, .54 + dy), (.74 * span, .18 + dy), (.064, -.12 + dy)]
                b.plate("ivory", [(u * r, v * r) for u, v in p], -.014, .014)
    b.plate("safety", [(x - .134 * r, y + .26 * r), (x, y + .57 * r), (x + .134 * r, y + .26 * r)], z - .012, z + .018)


def fairing(t, a, b, front_gap, rear_gap, mat):
    """Panel with tapered joints around the rotating section. Each column goes from rim to roof."""
    def between(s):
        return [v.lerp(w, s) for v, w in zip(a, b)]
    first, last = between(front_gap), between(1.0 - rear_gap)
    rings = []
    for line in (first, last):
        inner = [(p.x - .32, p.y * .965, p.z - .18) for p in line]
        rings.append([tuple(x) for x in line] + inner[::-1])
    t.loft(mat, rings, .088)


def housing_a(t):
    # A softly stepped crown set down into two swept ceramic cheeks.
    lower = [(1.58, -7.36), (3.74, -6.50), (5.33, -4.26), (5.53, -1.84),
             (5.53, 2.18), (4.72, 4.77), (2.43, 8.13)]
    collar = [(1.68, -7.24), (3.91, -6.40), (5.49, -4.22), (5.56, -1.91),
              (5.65, 2.35), (4.77, 4.94), (2.45, 8.19)]
    roof = [(1.54, -5.46), (2.98, -4.93), (4.16, -3.48), (4.28, -1.48),
            (4.05, 2.13), (3.42, 3.09), (2.29, 4.04)]
    # Narrow the joints at the widest point and keep the silhouette over the lower reveal.
    def ring(profile, height, d=0):
        points = bilateral(profile)
        return plane(inset(points, d) if d else points, height)
    t.loft(["graphite", "iron", "graphite", "iron", "gasket"],
           [ring(lower, 7.72, .44), ring(lower, 7.98, .21), ring(lower, 8.43),
            ring(lower, 8.69), ring(collar, 9.57, .24), ring(roof, 12.18, .18)])
    t.loft(["iron", "dove", "shade"], [ring(roof, 11.86), ring(roof, 12.31, .035),
                                       ring(roof, 12.50, .24), ring(roof, 12.53, .28)])
    for s in (1, -1):
        with t.pose(mirror=s):
            cols = []
            for i, ((x0, y0), (x1, y1), (x2, y2)) in enumerate(zip(lower, collar, roof)):
                low = 8.59 if i < 5 else 8.73
                mid = 9.55 if i < 5 else 9.73
                high = 12.35 if i < 5 else 12.30
                cols.append([Vector((x0 + .11, y0 * 1.007, low)), Vector((x1 + .21, y1 * 1.014, mid)),
                             Vector((x2 + .09, y2 * 1.011, high))])
            for i, (a, c) in enumerate(zip(cols, cols[1:])):
                gap = (.013, .013, .029, .011, .024, .012)[i]
                fairing(t, a, c, gap, gap, ["sand", "shell", "team", "ivory", "shell", "ivory"][i])
            # Worn lower lip with a shadow beneath.
            t.plate("steel", [(-4.52, 8.40), (2.57, 8.36), (2.68, 8.59), (-4.44, 8.65)],
                    5.13, 5.57, 'x', .044)
            # Inspection strip aligned with the side slope.
            side = [(-1.59, 9.95), (1.69, 9.98), (1.33, 10.77), (-1.36, 10.74)]
            def skin(y, z):
                return 5.79 - (z - 9.55) * .509 + .027 * y

            def badge(mat, poly, offset, depth):
                t.plate(mat, poly, lambda y, z: skin(y, z) + offset,
                        lambda y, z: skin(y, z) + offset + depth, 'x')
            badge("iron", side, -.053, .137)
            badge("black", inset(side, .10), .081, .025)
            for i in range(4):
                y = -1.16 + i * .62
                badge("glass", rect(y, y + .52, 10.20, 10.55), .105, .02)
            badge("aqua", rect(.789, 1.211, 10.28, 10.46), .122, .036)
            latch = rect(-.83, .83, 11.41, 11.72, .071)
            badge("dove", latch, -.096, .17)
            badge("sand", inset(latch, .067), .061, .043)
            for y in (-1.42, 1.52):
                badge("iron", rect(y - .084, y + .084, 11.69, 11.85, .041), -.086, .18)
            # Small service covers in the rear bevel.
            t.box("sand", 1.69, 3.76, -6.73, -4.67, 10.55, 11.51, .12, .29)
            t.box("gasket", 1.94, 3.47, -6.83, -6.64, 10.69, 11.29, .046)
            t.box("tail", 2.11, 3.34, -6.852, -6.79, 10.82, 11.07)
            t.rod("bronze", (2.23, -6.27, 11.25), (2.25, -5.22, 11.77), .118, n=7)
            # A slanted optical strip in the dark front nacelle.
            t.plate("iron", [(3.46, 10.83), (6.59, 9.58), (7.94, 10.73), (4.28, 12.07)],
                    1.72, 2.47, 'x', .09)
            t.plate("gasket", [(6.60, 10.1), (7.92, 10.53), (7.86, 11.06), (6.34, 11.24)],
                    1.84, 2.59, 'x', .05)
            t.plate("glass", [(7.89, 10.42), (7.96, 10.42), (7.95, 10.89), (7.84, 10.89)],
                    1.96, 2.52, 'x')
            t.plate("aqua", [(7.94, 10.53), (7.978, 10.53), (7.975, 10.67), (7.94, 10.67)],
                    2.01, 2.44, 'x')
    # Rear stepped heat exchanger
    t.box("iron", -1.84, 1.84, -7.91, -5.59, 8.63, 11.31, .136, .46)
    t.box("gasket", -1.45, 1.45, -8.05, -7.70, 9.08, 10.93, .062)
    for z in [9.18, 9.58, 9.98, 10.38]:
        t.plate("steel", [(-7.93, z), (-8.23, z - .02), (-8.21, z + .17), (-7.92, z + .28)],
                -1.28, 1.28, 'x')
    t.plate("sand", [(-8.04, 10.86), (-4.94, 11.76), (-4.92, 12.41), (-6.14, 12.31), (-8.16, 11.14)],
            -1.64, 1.64, 'x', .075)


def crown_a(t, *, badge=flag):
    # The house colour is a long inset keel, continued by the blue rear and side bands.
    outline = bilateral([(1.39, -5.12), (1.68, -4.01), (1.68, 1.71), (1.51, 2.84), (1.32, 3.58)])
    t.loft(["gasket", "iron", "band", "team"], [plane(inset(outline, k), z) for k, z in
           ((0, 12.30), (.024, 12.56), (.085, 12.62), (.128, 12.711), (.141, 12.73))])
    badge(t, 0, .60, 12.753, 1.20)
    t.box("band", -1.12, 1.12, -3.98, -2.09, 12.65, 12.751, .026, .18)
    for i in range(4):
        t.box("graphite", -.97, .97, -3.83 + .41 * i, -3.66 + .41 * i, 12.72, 12.78)
    roundel(t, (2.86, -1.93), 1.075, 12.50)
    # Low filtered intakes, a shallow enamel inspection hatch and a folding handrail.
    t.box("iron", -3.89, -1.80, -1.03, 1.68, 12.33, 12.77, .098, .29)
    t.box("black", -3.73, -1.94, -.88, 1.53, 12.69, 12.81, .033, .16)
    for k in range(6):
        y = -.76 + k * .36
        t.plate("dove", [(y, 12.79), (y + .1, 12.79), (y + .28, 12.96), (y + .16, 12.97)],
                -3.56, -2.13, 'x')
    t.box("fog", -3.71, -1.86, -3.93, -1.16, 12.44, 12.65, .063, .22)
    for x in (-3.26, -2.26):
        t.box("bronze", x - .11, x + .11, -3.09, -2.68, 12.59, 12.78, .034)
    t.rod("steel", (-3.41, -2.91, 12.78), (-2.11, -2.91, 12.78), .078)
    t.disc("iron", (-2.22, -4.11), .351, 12.46, 12.76)
    t.disc("bronze", (-2.22, -4.11), .178, 12.67, 13.22)
    t.rod("graphite", (-2.22, -4.11, 13.12), (-2.24, -4.59, 18.97), .084, .033, n=6)
    t.rod("nickel", (-2.24, -4.58, 18.90), (-2.24, -4.60, 19.33), .049, n=6)
    for i in range(2):
        t.box("iron", 1.78 + i * .92, 2.63 + i * .92, .17, 1.60, 12.41, 12.91, .073, .10)
        t.box("glass", 1.86 + i * .92, 2.52 + i * .92, 1.529, 1.63, 12.64, 12.85)
    for x in (-2.8, 2.8):
        t.disc("nickel", (x, 2.30), .155, 12.50, 12.571, n=6)


def centreline_a(t, detail):
    # Keep the existing pivot and the tip of the visual model in the same place.
    base = rect(-2.01, 2.01, 8.34, 12.25, .48)
    t.loft(["dove", "iron", "shade", "graphite"], [plane(p, y, 'y') for p, y in (
           (base, 3.08), (rect(-2.05, 2.05, 8.43, 12.33, .71), 5.45),
           (rect(-1.94, 1.94, 8.43, 12.24, .65), 7.81),
           (rect(-1.78, 1.78, 8.6, 12.06, .53), 8.58),
           (rect(-1.64, 1.64, 8.77, 11.92, .58), 8.72))])
    t.plate("sand", [(3.14, 12.21), (8.14, 11.88), (7.74, 12.32), (3.37, 12.56)], -1.28, 1.28, 'x', .058)
    t.plate("dove", [(3.57, 12.47), (7.31, 12.22), (7.14, 12.405), (3.57, 12.62)], -.46, .46, 'x', .026)
    ctr = (0, 10.35)
    detail.lathe(["graphite", "steel", "iron", "graphite", "steel", "dove", "iron", "gasket", "steel", "burnt",
                  "iron", "nickel", "graphite", "black"], ctr,
                 [(8.28, 1.52), (8.85, 1.52), (9.13, 1.34), (9.62, 1.34), (9.81, 1.16), (10.03, 1.17),
                  (12.36, 1.06), (12.56, .96), (13.58, .96), (13.88, 1.17), (15.52, 1.17), (15.86, 1.21),
                  (16.21, 1.05), (16.21, .768), (15.0, .712)], 'y', 20)
    detail.lathe(["iron", "sand", "steel"], ctr,
                 [(9.41, 1.38), (9.7, 1.46), (11.57, 1.31), (11.92, 1.11)], 'y', 10)
    detail.disc("band", ctr, 1.405, 10.35, 10.61, 'y', 10)
    detail.disc("bronze", ctr, 1.197, 14.14, 14.31, 'y', 20)


def broad_treads(b, organic):
    """The wider vehicles use a lower belt. The chevron on each shoe is a second moving strip."""
    outer = 9.16 if organic else 9.41
    inner = 4.56 if organic else 4.34
    profile = [(-12.72, 0), (11.54, 0), (13.19, 1.36), (13.55, 2.92),
               (12.36, 4.84), (-13.14, 4.84), (-14.45, 2.91), (-14.15, 1.41)]
    rim = V3.round_poly(profile, .82, 4)
    back = V3.inset(rim, .34)
    b.loft("belt", [plane(p, x, 'x') for x, p in ((inner, rim), (outer, rim), (outer, back), (inner, back))],
           loop=True)
    mid = (inner + outer) * .5
    for p, t in V3.along(rim, .91 if organic else 1.02):
        n = Vector((t.y, -t.x))
        def lug(x, path, shift=0):
            return plane([p + t * (i + shift) + n * j for i, j in path], x, 'x')
        tread = [(-.39, -.22), (.39, -.22), (.39, .061), (.31, .15), (-.31, .15), (-.39, .061)]
        b.loft("shoe", [lug(x, tread) for x in (inner - .03, outer + .06)])
        tread = [(-.147, .127), (.161, .127), (.081, .254), (-.089, .254)]
        shift = .22 if organic else -.218
        b.loft("grip", [lug(inner + .105, tread), lug(mid, tread, shift), lug(outer - .08, tread)])
    b.box("gasket", inner, outer - .18, -11.71, 10.77, .77, 4.44, .12)
    b.plate("iron", [(-12.43, 2.49), (-11.34, 1.78), (10.56, 1.78), (11.50, 2.65),
                      (9.13, 4.32), (-9.63, 4.32)], outer - .27, outer + .036, 'x', .072)
    # Continuous rhythm at the bottom of the long skirt. The two larger wheels stay exposed.
    for i in range(6):
        ctr = (-8.40 + 3.16 * i, 1.845)
        b.disc("tyre", ctr, 1.43, outer - .42, outer + .10, 'x', 12)
        b.disc("iron", ctr, 1.03, outer + .07, outer + .19, 'x', 12)
        b.disc("dove", ctr, .59, outer + .14, outer + .25, 'x', 8)
    b.box("graphite", inner - .395, inner + .28, -10.73, 9.25, 2.07, 4.07, .103)


def broad_wheels(kit, organic):
    # These are too wide for automatic recognition on the Harkonnen chassis. Give both
    # designs explicit end wheels so the complete hub turns at either level of detail.
    outer = 9.16 if organic else 9.41
    inner = 4.56 if organic else 4.34
    for s, suffix in ((1, 'R'), (-1, 'L')):
        for wheel, y in (("idler", -12.11), ("sprocket", 11.21)):
            r = 1.99
            z = 2.405
            b = kit.part(wheel + "_" + suffix, (s * .5 * (inner + outer), y, z))
            with b.pose(mirror=s):
                ctr = (y, z)
                a = inner + .074
                b.lathe(["iron", "tyre", "iron"], ctr, [(a, .86 * r), (a + .11, r), (outer + .015, r),
                                                        (outer + .09, .90 * r)], 'x', 16)
                b.lathe(["steel", "shade", "graphite", "iron"], ctr,
                        [(outer + .07, .78 * r), (outer + .13, .78 * r), (outer + .16, .69 * r),
                         (outer + .115, .56 * r), (outer + .12, .39 * r)], 'x', 14)
                b.disc("bronze" if organic else "steel", ctr, .37 * r, outer + .10, outer + .21, 'x', 10)
                b.disc("iron", ctr, .263 * r, outer + .20, outer + .30, 'x', 8)
                b.disc("bronze" if y > 0 else "fog", ctr, .127 * r, outer + .29, outer + .34, 'x', 6)
                b.disc("iron", ctr, .50 * r, inner - .014, inner + .22, 'x', 10)
                for i in range(5):
                    a = math.tau * i / 5
                    b.disc("black", (y + 1.078 * math.cos(a), z + 1.078 * math.sin(a)),
                           .154, outer + .10, outer + .19, 'x', 6)


def broad_frame(b, organic):
    """Inset nose, ribbed afterdeck and inset lamps at the base pack's positions."""
    prism = [(-9.57, 2.72), (-8.20, 1.78), (7.10, 1.78), (9.63, 3.73),
             (8.33, 5.29), (5.79, 5.98), (-5.77, 5.98), (-9.37, 4.14)]
    b.plate("graphite", prism, -4.43, 4.43, 'x', .14)
    b.box("steel", -3.58, 3.58, -6.21, 6.08, 4.32, 6.04, .23, .86)
    b.box("gasket", -3.66, 3.66, -5.93, 5.42, 5.63, 6.35, .115, .85)
    if organic:
        b.disc("steel", (0, -.62), 4.60, 6.18, 6.72, n=20, bevel=.12)
    b.plate("iron", [(5.43, 5.86), (8.68, 4.41), (8.97, 4.75), (8.36, 5.60), (5.82, 6.17)],
            -3.77, 3.77, 'x', .09)
    b.plate("fog", [(5.46, 5.98), (8.07, 5.49), (8.81, 5.85), (6.28, 6.44), (5.51, 6.37)],
            -2.98, 2.98, 'x', .084)
    if organic:
        b.plate("dove", [(6.33, 6.27), (8.14, 5.83), (8.12, 6.10), (6.29, 6.55)],
                -2.19, 2.19, 'x', .077)
        b.plate("tarnish", [(6.84, 6.15), (7.57, 6.09), (7.56, 6.33), (6.84, 6.52)],
                -1.79, 1.79, 'x', .051)
    else:
        b.plate("shade", [(6.33, 6.27), (8.14, 5.83), (8.12, 6.10), (6.29, 6.55)],
                -2.42, 2.42, 'x', .054)
        for x in (-1.71, -1.01, -.31, .39, 1.09):
            b.plate("graphite", [(6.48, 6.31), (7.94, 6.05), (7.98, 6.19), (6.47, 6.56)],
                    x, x + .52, 'x', .03)
    b.box("gasket", -2.81, 2.81, 8.53, 9.62, 3.12, 4.74, .146, .24)
    for i in range(3):
        z = 3.29 + .412 * i
        b.plate("steel" if organic else "dove",
                [(9.44, z), (9.79, z - .02), (9.80, z + .14), (9.46, z + .28)], -2.44, 2.44, 'x')
    b.plate("shade", [(-10.02, 4.81), (-5.83, 5.39), (-5.85, 6.06), (-8.62, 5.89), (-9.94, 5.49)],
            -3.59, 3.59, 'x', .11)
    b.box("iron", -3.10, 3.10, -10.06, -8.89, 2.54, 5.17, .14, .26)
    b.box("gasket", -2.77, 2.77, -10.11, -9.90, 2.98, 4.75, .085)
    for i in range(7):
        x = i * .71 - 2.15
        b.box("shade", x - .13, x + .13, -10.22, -9.97, 3.08, 4.64)
        b.plate("graphite", [(-9.26, 5.14), (-6.22, 5.73), (-6.29, 6.13), (-9.32, 5.85)],
                x - .247, x + .247, 'x')
    # The lamp centres face out through a protective lip at either end of each sill.
    x = 3.97 if organic else 3.78
    for s in (-1, 1):
        with b.pose(mirror=s):
            for r, y, z, kind in [(1, 13.72, 3.36, "lamp"), (-1, -14.30, 3.71, "tail")]:
                tab = [(y - r * 6.07, 2.49), (y - r * .93, z - .82), (y - r * .18, z - .45),
                       (y - r * .18, z + .63), (y - r * 3.61, z + 1.73), (y - r * 6.07, z + 1.72)]
                b.plate("iron", tab, x - .686, x + .42, 'x', .108)
                b.plate("shade", [(y - r * 3.96, z + 1.11), (y - r * .08, z + .55),
                                  (y - r * .13, z + .78), (y - r * 3.95, z + 1.96)],
                        x - .70, x + .387, 'x', .07)
                b.plate("graphite", rect(x - .63, x + .53, z - .49, z + .47, .24), y - r * .55, y, 'y', .043)
                if kind == "lamp":
                    b.disc("steel", (x, z), .444, y - .12, y + .09, 'y', 12)
                    b.disc("lamp", (x, z), .316, y + .05, y + .12, 'y', 12)
                else:
                    b.plate("tail", rect(x - .41, x + .36, z - .22, z + .21, .09), y + .06, y - .058, 'y')


def flank_h(b):
    # Long ledge over the exposed belt. A broken edge on each skirt segment catches the low sun.
    b.box("graphite", 3.78, 9.40, -8.88, 8.19, 4.93, 5.84, .131, .43)
    b.plate("iron", [(-10.24, 3.44), (-8.74, 2.45), (8.53, 2.45), (9.30, 4.78),
                     (8.11, 5.42), (-9.20, 5.42)], 9.59, 9.86, 'x', .105)
    b.box("iron", 8.52, 9.83, -8.83, 8.21, 5.19, 5.64, .082, .19)
    # The interlocking ceramic tiles grow wider as they approach the middle of the vehicle.
    # A continuous rail and inset dark strip tie them together above the visible wheels.
    panels = [
        [(-9.74, 3.80), (-8.95, 2.64), (-6.85, 2.46), (-5.85, 5.85), (-8.47, 5.81), (-9.63, 5.07)],
        [(-6.69, 2.43), (-3.81, 2.43), (-2.32, 5.73), (-5.64, 5.82)],
        [(-3.64, 2.48), (-2.48, 2.08), (1.01, 2.08), (2.43, 5.81), (-2.12, 5.81)],
        [(1.20, 2.12), (4.39, 2.50), (5.99, 5.79), (2.61, 5.79)],
        [(4.61, 2.52), (7.07, 2.73), (8.88, 4.19), (8.12, 5.79), (6.19, 5.79)]
    ]
    b.box("shade", 9.83, 9.956, -8.97, 8.44, 4.48, 5.71, .076, .12)
    for i, poly in enumerate(panels):
        face = ("cast", "tarnish", "fog", "tarnish", "dove")[i]
        b.loft(["iron", "dove", face], [plane(p, x, 'x') for x, p in
               ((9.67, poly), (9.99, poly), (10.265, inset(poly, .232)), (10.29, inset(poly, .32)))])
        y = (-7.29, -4.06, .13, 4.29, 7.18)[i]
        b.plate("steel", [(y - .71, 5.41), (y + .75, 5.41), (y + .89, 5.98), (y - .83, 6.03)],
                8.79, 10.064, 'x', .076)
        b.disc("iron", (y, 5.14), .166, 10.253, 10.314, 'x', 6)
    b.plate("band", [(1.53, 2.31), (2.63, 2.40), (4.01, 5.58), (2.90, 5.60)], 10.27, 10.35, 'x')
    b.plate("black", [(-8.99, 3.58), (-7.08, 3.58), (-6.76, 4.71), (-8.83, 4.71)], 10.26, 10.34, 'x')
    for k in range(4):
        x = -8.69 + k * .44
        b.plate("steel", [(x, 3.61), (x + .16, 3.61), (x + .43, 4.64), (x + .26, 4.64)],
                10.31, 10.413, 'x')
    b.plate("shade", [(-2.81, 3.46), (.54, 3.46), (1.07, 4.80), (-2.18, 4.80)],
            10.26, 10.359, 'x', .035)
    b.plate("sand", [(-2.55, 3.61), (.39, 3.61), (.85, 4.65), (-2.08, 4.65)], 10.32, 10.391, 'x')
    for y in (-2.12, .60):
        b.box("iron", 10.31, 10.49, y - .12, y + .12, 3.74, 4.27, .053)
    for y in (-4.74, -4.29, -3.84):
        b.plate("dove", [(y, 3.39), (y + .16, 3.39), (y + .68, 4.61), (y + .52, 4.61)], 10.28, 10.313, 'x')
    b.plate("graphite", [(5.79, 3.52), (7.03, 3.52), (7.41, 3.97), (6.05, 3.97)], 10.27, 10.33, 'x')
    b.plate("safety", [(6.04, 3.64), (6.67, 3.64), (6.72, 3.83), (6.11, 3.83)], 10.32, 10.36, 'x')

    def hood(color, y0, y1, end=False):
        cap = [(3.71, 5.35), (9.28, 5.35), (9.69, 5.85), (9.69, 6.41),
               (8.41, 7.59 if end else 7.34), (5.36, 7.59 if end else 7.34),
               (4.72, 6.93), (3.71, 6.01)]
        b.plate(color, cap, y0, y1, 'y', .096)
        b.box("graphite", 9.35, 9.75, y0 + .23, y1 - .24, 5.88, 6.18, .042)
        if end:
            b.box("band", 6.07, 8.24, y0 + .32, y0 + .68, 7.58, 7.614)
            b.box("ivory", 7.69, 8.22, y0 + .83, y0 + 1.01, 7.572, 7.629)

    hood("team", -8.74, -6.31, True)
    hood("team", 5.16, 7.92, True)
    for i, col in enumerate(("bone", "shell", "bone")):
        y = -6.17 + i * 3.76
        hood(col, y, y + 3.61)
        for j in (0, 1):
            b.box("sand", 7.45, 8.36, y + .30 + 2.43 * j, y + .70 + 2.43 * j,
                  7.28, 7.47, .041, .09)
    b.box("shade", 6.10, 7.14, -5.59, 4.34, 7.21, 7.47, .069, .32)
    b.box("graphite", 6.19, 7.08, -5.41, 4.23, 7.39, 7.51, .042, .22)
    for j in range(14):
        y = -5.23 + j * .649
        b.plate("iron" if j % 4 else "dove",
                [(y, 7.46), (y + .18, 7.46), (y + .41, 7.599), (y + .23, 7.59)], 6.21, 7.04, 'x')
    # Machined nose and rear ramp over the belts.
    b.plate("shade", [(7.47, 5.19), (12.12, 5.19), (11.93, 5.51), (9.32, 6.47), (7.72, 6.75)],
            4.15, 8.96, 'x', .146)
    nose = [(4.42, 8.22), (8.61, 8.22), (8.78, 9.24), (8.10, 11.39), (5.36, 11.39), (4.47, 9.95)]
    def front_height(x, y):
        return 7.13 - .386 * (y - 8.16)

    b.plate("dove", nose, lambda x, y: front_height(x, y) - .38, front_height, bevel=.085)
    for x in (5.63, 6.23, 6.83):
        b.plate("iron", rect(x - .084, x + .084, 8.77, 9.85),
                lambda x, y: front_height(x, y) - .11, lambda x, y: front_height(x, y) + .05)
    b.box("gasket", 4.36, 8.85, 7.68, 8.23, 5.76, 6.72, .11)
    b.plate("iron", [(-13.47, 4.94), (-8.19, 4.84), (-8.57, 7.06), (-9.26, 7.16), (-13.31, 5.41)],
            3.94, 9.11, 'x', .132)
    def z(x, y):
        return 7.32 + .409 * (y + 9.00)

    b.plate("fog", rect(4.09, 8.89, -12.98, -8.84, .37), lambda x, y: z(x, y) - .33, z, bevel=.065)
    b.plate("gasket", rect(4.48, 8.51, -12.23, -9.39, .203), lambda x, y: z(x, y) - .18,
            lambda x, y: z(x, y) + .11)
    for j in range(5):
        y = -12.09 + .51 * j
        b.plate("steel", rect(4.66, 8.30, y, y + .244),
                lambda x, y: z(x, y), lambda x, y: z(x, y) + .24, bevel=.038)
    b.box("graphite", 4.60, 8.35, -13.27, -12.62, 4.99, 5.59, .081)
    for x in (5.21, 7.28):
        b.box("tail", x - .34, x + .63, -13.43, -13.17, 5.18, 5.43, .04)


def turret_h(t, *, badge=None):
    # A blunt, forward-set brow. Low stepped shoulder panels wrap the warmer metal core.
    t.disc("iron", (0, 0), 3.78, 5.86, 7.68, n=16, bevel=.176)
    t.disc("dove", (0, 0), 3.87, 6.81, 7.06, n=16)
    outline = bilateral([(3.04, -6.31), (4.72, -4.17), (4.95, 1.91), (3.53, 4.93), (1.61, 5.37)])
    t.loft(["iron", "gasket", "iron", "cast", "bone", "shell", "sand", "fog"],
           [plane(inset(outline, k), z) for z, k in
            ((7.45, .55), (7.81, .21), (8.01, .23), (8.22, .09), (9.16, 0),
             (10.84, .19), (11.71, .72), (12.11, 1.22), (12.16, 1.44))])
    for s in (-1, 1):
        with t.pose(mirror=s):
            cheek = [(-4.78, 8.53), (-3.82, 8.16), (2.37, 8.16), (3.91, 9.17),
                     (3.05, 10.11), (1.37, 11.63), (-3.54, 11.66), (-4.78, 10.52)]
            def u(y, z):
                return 5.26 - .17 * (z - 9.42)

            def inlay(mat, p, a, b, d=0):
                t.plate(mat, p, lambda y, z: u(y, z) + a, lambda y, z: u(y, z) + b, 'x', d)
            inlay("graphite", cheek, -1.60, -.077, .083)
            # Pale cheek and darker rear tile separated by a continuous slanting joint.
            inlay("shell", [(-2.01, 8.42), (2.19, 8.42), (3.63, 9.22), (1.31, 11.49),
                            (-2.82, 11.49)], -.29, .10, .086)
            inlay("sand", [(-4.72, 8.69), (-3.80, 8.42), (-2.17, 8.42), (-2.98, 11.51),
                           (-3.42, 11.51), (-4.68, 10.44)], -.26, .03, .057)
            inlay("band", [(-2.04, 8.49), (-1.38, 8.49), (-2.21, 11.40), (-2.85, 11.40)], .07, .139)
            # Small recessed channels on the aft panel.
            for j in range(3):
                y = -4.38 + j * .46
                inlay("iron", [(y, 9.01), (y + .24, 9.01), (y + .47, 10.13), (y + .23, 10.13)], .016, .072)
            inlay("shade", [(-1.28, 8.91), (2.04, 8.91), (2.39, 9.24), (1.92, 9.69),
                           (-1.52, 9.69)], .082, .17, .024)
            inlay("iron", [(-.98, 9.07), (1.90, 9.07), (2.08, 9.25), (1.75, 9.54),
                          (-1.21, 9.54)], .13, .206)
            inlay("bronze", [(-1.04, 9.13), (-.41, 9.13), (-.52, 9.47), (-1.15, 9.47)], .19, .23)
            # Faceted lower collar with warm metal fins under the rear edge.
            for i in range(4):
                t.box("burnt", 2.45, 4.52, -4.02 + i * .72, -3.76 + i * .72, 7.64, 8.40, .061)
            # The entire cowl faces forward, clear of the slope underneath.
            p = [(2.25, 9.81), (3.17, 9.55), (3.63, 10.25), (3.42, 11.31), (2.43, 11.62)]
            t.loft(["iron", "dove", "sand", "graphite"], [plane(q, y, 'y') for q, y in
                   [(p, 3.12), (p, 4.40), (inset(p, .10), 4.97), (inset(p, .16), 5.19),
                    (inset(p, .23), 5.26)]])
            t.plate("glass", inset(p, .29), 5.22, 5.29, 'y')
            for k in range(2):
                t.box("amber", 2.72, 3.10, 5.23, 5.32, 10.33 + .36 * k, 10.49 + .36 * k)
            t.box("iron", 2.35, 3.79, -6.67, -4.52, 8.62, 11.33, .152, .33)
            t.box("band", 2.43, 3.67, -6.81, -6.32, 9.12, 11.21, .078, .14)
            t.box("gasket", 2.62, 3.44, -6.93, -6.62, 9.61, 10.76, .081)
            t.box("tail", 2.76, 3.21, -6.99, -6.87, 9.74, 10.63, .048)
    # Offset blue optic on the right, with a matching recess in front of the upper plate.
    box = rect(4.29, 6.16, 8.29, 10.24, .33)
    t.loft(["iron", "dove", "sand", "gasket"], [plane(p, y, 'y') for y, p in
           ((-.92, inset(box, .27)), (.43, box), (3.36, box), (4.31, inset(box, .18)), (4.43, inset(box, .24)))])
    t.plate("glass", inset(box, .33), 4.39, 4.47, 'y', .017)
    t.plate("aqua", rect(4.82, 5.64, 9.04, 9.67, .105), 4.41, 4.49, 'y')
    t.box("iron", 6.03, 6.24, .72, 2.37, 8.77, 9.74, .077)
    for j in range(3):
        t.box("steel", 6.16, 6.28, .92 + .44 * j, 1.12 + .44 * j, 8.94, 9.60)
    t.box("graphite", -2.44, 2.44, -7.11, -5.43, 8.25, 11.26, .152, .54)
    t.box("gasket", -2.04, 2.04, -7.26, -6.99, 8.61, 10.95, .042)
    for i in range(5):
        z = 8.81 + i * .43
        t.plate("steel", [(-7.23, z), (-7.48, z - .12), (-7.47, z + .064), (-7.21, z + .24)],
                -1.85, 1.85, 'x')
    t.plate("sand", [(-7.27, 10.98), (-4.13, 11.69), (-4.15, 12.22), (-5.85, 12.05), (-7.31, 11.37)],
            -2.16, 2.16, 'x', .073)
    roundel(t, (-1.36, -3.41), 1.31, 12.13, "dove")
    t.box("graphite", .46, 2.85, -4.84, -1.83, 11.91, 12.32, .109, .21)
    for i in range(6):
        x = .71 + i * .34
        t.box("steel", x, x + .141, -4.57, -2.12, 12.26, 12.48, .035)
    # Raised painted brow, with a small two-colour split-horn motif and a transverse slit.
    hood = bilateral([(2.17, -1.12), (2.86, -.34), (2.86, 2.18), (2.24, 4.31), (1.64, 4.67)])
    t.loft(["gasket", "iron", "band", "enamel", "enamel"], [plane(inset(hood, d), z) for z, d in
           ((11.49, .19), (12.01, 0), (12.33, .109), (12.51, .133), (12.94, .46), (13.09, .69))])
    if badge:
        badge(t)
    for s in (-1, 1):
        with t.pose(mirror=s):
            if not badge:
                t.plate("ivory", [(.10, 1.06), (.50, 1.30), (.67, 1.98), (1.16, 2.54),
                                  (1.32, 3.15), (.45, 2.31), (.10, 2.10)], 13.07, 13.132)
            t.plate("band", [(.11, .13), (1.65, .13), (1.84, .38), (.11, .38)], 13.07, 13.146)
            t.box("iron", 2.96, 3.44, -1.77, 1.25, 11.63, 12.12, .071, .174)
    # Recessed strip behind the red crest.
    t.box("iron", -2.96, 2.88, -1.68, -1.25, 11.96, 12.21, .075, .12)
    for i in range(6):
        x = -2.66 + .92 * i
        t.box("steel" if i % 2 else "tarnish", x, x + .59, -1.65, -1.34, 12.18, 12.29)
    t.box("graphite", -1.47, 1.47, 4.39, 4.94, 11.25, 12.16, .052, .194)
    t.box("tail", -1.18, 1.18, 4.81, 4.96, 11.71, 11.92, .033)


def centreline_h(t, detail):
    # Retain the game's pivot, end point and width. Deep shades and a high-contrast sleeve.
    def ring(x, z, k, y):
        return plane(rect(-x, x, 9.30 - z, 9.30 + z, k), y, 'y')
    t.loft(["iron", "steel", "shade", "graphite", "iron"],
           [ring(2.42, 1.53, .42, 3.23), ring(2.34, 1.71, .51, 4.68), ring(2.25, 1.82, .42, 5.06),
            ring(2.01, 1.69, .44, 5.80), ring(1.71, 1.53, .57, 6.35), ring(1.48, 1.36, .51, 6.42)])
    ctr = (0, 9.30)
    detail.lathe(["black", "dove", "graphite", "steel", "iron", "steel", "burnt", "iron",
                  "dove", "iron", "graphite", "black"], ctr,
                 [(5.61, 1.28), (6.59, 1.28), (6.90, 1.42), (7.21, 1.42), (7.38, 1.18),
                  (11.28, 1.02), (11.52, 1.27), (12.01, 1.27), (13.44, 1.23),
                  (13.83, 1.34), (14.2, 1.22), (14.2, .82), (12.91, .782)], 'y', 16)
    detail.lathe(["iron", "shade", "steel"], ctr,
                 [(7.18, 1.22), (7.34, 1.43), (9.31, 1.35), (9.51, 1.06)], 'y', 8, phase=math.pi / 8)
    detail.lathe("band", ctr, [(7.89, 1.432), (8.43, 1.427)], 'y', 8, phase=math.pi / 8)
    detail.disc("bronze", ctr, 1.28, 11.87, 12.04, 'y', 16)


def flank_o(b):
    # The ivory shoulders sweep down into graphite tips. Keep the two flashes of house
    # colour, the shorter outside sills and the broad, low running gear.
    outline = [(-12.72, 5.19), (11.94, 5.19), (10.35, 5.89), (6.62, 6.56),
               (3.38, 6.97), (-5.85, 6.97), (-9.97, 6.05)]
    b.plate("iron", outline, 4.07, 9.17, 'x', .101)
    b.plate("graphite", [(-9.84, 3.63), (-7.13, 2.92), (6.59, 2.92), (7.85, 4.72),
                         (6.30, 6.11), (-8.10, 6.18)], 9.35, 9.65, 'x', .088)
    def row(y, w, h):
        # A long shallow curve at the outer edge, rolloff over the belt.
        sec = [(3.88, 5.53), (4.38, 5.21), (8.57, 5.21), (9.31, 5.44), (9.82, 5.98),
               (9.62, 6.62), (9.15, 7.07), (8.39, 7.30), (5.04, 7.30), (4.37, 6.86)]
        return plane([(6.5 + (x - 6.5) * w, 5.21 + (z - 5.21) * h) for x, z in sec], y, 'y')
    # One continuous build-up, including the two shadow gaps and the gold pin stripe.
    stations = [(-13.51, .42, .11), (-12.66, .72, .24), (-10.58, .92, .58),
                (-8.31, .94, .81), (-8.09, .95, .91), (-6.40, .99, 1.03),
                (-6.27, .97, .99), (-6.16, 1, 1.01), (-2.81, 1.06, 1.025),
                (-2.64, 1.06, 1.025), (3.54, 1.045, 1), (5.31, 1, .99),
                (5.41, .98, .97), (5.52, 1, 1), (7.28, .99, .90), (7.51, .96, .84),
                (10.01, .82, .58), (11.72, .59, .25), (12.52, .31, .08)]
    b.loft(["iron", "dove", "sand", "iron", "enamel", "gasket", "iron", "bone",
            "bronze", "ivory", "ivory", "graphite", "iron", "enamel", "band", "fog",
            "shade", "iron"], [row(y, w, h) for y, w, h in stations])
    b.box("shade", 6.61, 8.29, -5.84, -3.09, 7.16, 7.48, .091, .33)
    b.box("graphite", 6.72, 8.20, -5.71, -3.22, 7.33, 7.53, .048, .22)
    for k in range(5):
        y = -5.59 + .45 * k
        b.plate("steel", [(y, 7.51), (y + .123, 7.50), (y + .33, 7.67), (y + .17, 7.67)],
                6.86, 8.05, 'x')
    for s, zfun in [(-1, lambda x, y: 7.04 + .309 * (y + 8.20)),
                    (1, lambda x, y: 7.02 - .312 * (y - 7.41))]:
        a = 7.77 if s > 0 else -8.67
        wedge = [(5.03, a), (8.51, a), (8.14, a + .93 * s), (6.92, a + 3.38 * s),
                 (6.34, a + 3.38 * s), (5.23, a + 1.22 * s)]
        def detail(colour, p, k0, k1):
            b.plate(colour, p, lambda x, y: zfun(x, y) + k0, lambda x, y: zfun(x, y) + k1)
        detail("iron", wedge, -.26, .12)
        detail("bronze", inset(wedge, .11), .084, .171)
        detail("black", inset(wedge, .21), .14, .22)
        for k in range(5):
            y = a + s * (.38 + k * .49)
            w = 1.24 - k * .209
            detail("steel" if s < 0 else "tarnish", [(6.70 - w, y), (6.7 + w, y),
                   (6.61 + w, y + .212 * s), (6.79 - w, y + .212 * s)], .18, .326)
    # Flush crescent ports in the narrow gap between the collar and the outer rim.
    groove = [(7.01, -2.04), (7.72, -2.11), (8.57, -1.32), (8.63, 2.67),
              (8.36, 3.93), (7.49, 4.86), (6.41, 5.02), (6.14, 4.79), (6.92, 3.53), (7.17, 1.71)]
    b.plate("fog", groove, 7.07, 7.414, bevel=.052)
    inner = [(7.42, -1.63), (7.73, -1.59), (8.26, -.97), (8.33, 2.51),
             (8.12, 3.66), (7.48, 4.53), (6.64, 4.65), (7.28, 3.19)]
    b.plate("graphite", inner, 7.33, 7.481, bevel=.036)
    for k in range(5):
        y = -.76 + k * .659
        b.plate("steel" if k else "bronze", [(7.52, y), (8.12, y + .33),
                (8.13, y + .51), (7.46, y + .24)], 7.44, 7.57)
    for x, y in ((7.62, -1.10), (7.62, 3.98)):
        b.disc("bronze", (x, y), .162, 7.41, 7.57, n=8)
    b.plate("team", [(7.16, 3.98), (7.76, 3.33), (7.99, 2.63), (7.41, 2.76)],
            7.46, 7.548)
    # A teardrop recess, framed in old brass. The pale leading edge wraps down into it.
    edge = [(-8.59, 4.40), (-7.11, 3.13), (-5.14, 2.70), (2.68, 2.65),
            (5.05, 2.96), (6.81, 3.92), (7.31, 4.79), (5.32, 5.69),
            (1.71, 6.00), (-5.01, 5.96), (-7.24, 5.49)]
    b.loft(["iron", "shade", "bone", "fog", "iron"],
           [plane(inset(edge, d), x, 'x') for x, d in
            ((9.20, .04), (9.78, 0), (10.05, .09), (10.35, .29), (10.51, .61), (10.53, .71))])
    glass = [(-5.71, 4.41), (-4.65, 3.77), (-3.21, 3.55), (2.69, 3.56),
             (4.67, 3.91), (5.28, 4.30), (3.89, 4.89), (2.39, 5.04), (-4.14, 5.03)]
    b.plate("bronze", glass, 10.37, 10.581, 'x')
    b.plate("gasket", inset(glass, .124), 10.51, 10.637, 'x')
    b.plate("glass", inset(glass, .242), 10.61, 10.68, 'x')
    for y in (-3.9, -3.24, -2.58, 2.48, 3.14, 3.80):
        b.plate("steel", [(y - .29, 3.83), (y - .13, 3.83), (y + .27, 4.80), (y + .11, 4.80)],
                10.55, 10.73, 'x')
    b.plate("lagoon", [(-2.01, 3.93), (1.92, 3.93), (2.14, 4.66), (-1.71, 4.66)], 10.65, 10.704, 'x')
    b.plate("aqua", [(-1.68, 4.37), (.63, 4.37), (1.46, 4.54), (-1.63, 4.54)], 10.69, 10.73, 'x')
    for y in (1.91, 2.39, 2.87):
        b.plate("band", [(y, 3.86), (y + .30, 3.86), (y + .67, 4.84), (y + .37, 4.84)],
                10.63, 10.766, 'x')
    # Light strips in the receding rear shoulder.
    b.box("iron", 5.23, 8.03, -13.49, -12.06, 4.93, 5.59, .111, .14)
    b.box("tail", 5.64, 7.67, -13.56, -13.32, 5.13, 5.39, .041)
    for z in (5.65, 6.02):
        b.plate("steel", [(3.42, z), (7.24, z - .47), (7.02, z - .14), (3.31, z + .22)],
                9.01, 9.75, 'x', .046)


def crown_o(t):
    # The collar reads as a single crescent seen from play height. Seams, end caps and
    # the bronze inner rail follow its contour instead of forming a stack of flat disks.
    t.disc("iron", (0, 0), 3.86, 6.46, 7.72, n=20, bevel=.17)
    t.lathe(["graphite", "shade", "iron", "gasket"], (0, -.77),
            [(7.52, 4.51), (7.72, 5.85), (8.06, 6.12), (8.54, 6.19), (9.18, 5.42)], n=32)
    def arc(profile, angle):
        theta = math.radians(angle)
        return [(r * math.sin(theta), r * .942 * math.cos(theta) - 1.03, z) for r, z in profile]
    def band(col, profile, start, end, count):
        t.loft(col, [arc(profile, start + (end - start) * i / count) for i in range(count + 1)])
    body = [(3.40, 8.22), (5.82, 7.91), (6.59, 8.51), (6.56, 9.18),
            (5.84, 9.94), (4.80, 10.02), (4.34, 9.67), (3.40, 9.51)]
    band("iron", body, 21, 179.99, 22)
    band("iron", body, 180.01, 339, 22)
    skin = [(4.76, 8.11), (6.04, 8.10), (6.58, 8.27), (6.81, 8.68), (6.79, 9.31),
            (6.42, 9.88), (5.62, 10.41), (4.85, 10.56), (4.46, 10.36), (4.37, 9.87), (4.22, 8.81)]
    for s in (-1, 1):
        with t.pose(mirror=s):
            for a, end, count, colour in [(21, 32, 3, "band"), (33, 72, 6, "team"),
                                          (73, 123, 8, "enamel"), (124, 164, 6, "team")]:
                band(colour, skin, a, end, count)
            band("bronze", [(4.57, 10.21), (4.57, 10.49), (4.37, 10.51), (4.23, 10.27),
                            (4.27, 9.81)], 34, 153, 20)
            band("graphite", [(6.60, 8.69), (6.88, 8.70), (6.88, 9.26), (6.61, 9.51)],
                 47, 133, 16)
            band("glass", [(6.79, 8.71), (6.92, 8.82), (6.92, 9.21), (6.78, 9.31)],
                 51, 128, 15)
            band("surf", [(6.90, 8.90), (6.948, 8.94), (6.948, 9.12), (6.88, 9.16)],
                 63, 117, 12)
            for a in (55, 59, 121, 125):
                band("nickel", [(6.70, 8.63), (6.98, 8.72), (6.98, 9.29), (6.71, 9.44)], a, a + 1.86, 1)
            band("gasket", [(5.35, 10.12), (5.41, 10.58), (6.21, 10.28), (6.23, 9.82)], 129, 154, 5)
            for a in (131, 135, 139, 143, 147, 151):
                band("steel", [(5.36, 10.21), (5.34, 10.64), (6.22, 10.32), (6.22, 10.14)], a, a + 1.56, 1)
            band("band", [(4.81, 10.22), (4.78, 10.59), (5.66, 10.48), (6.49, 9.97), (6.63, 9.54), (6.11, 9.53)],
                 81, 87, 2)
            band("bronze", [(4.81, 10.22), (4.78, 10.59), (5.66, 10.48), (6.49, 9.97), (6.63, 9.54), (6.11, 9.53)],
                 88.4, 89.7, 1)
            # Eyebrow lights at the open ends of the collar.
            t.plate("iron", [(2.01, 8.13), (2.90, 8.34), (3.12, 9.06), (2.56, 9.98),
                            (1.83, 10.14), (1.63, 9.03)], 3.19, 4.57, 'y', .101)
            t.plate("glass", [(2.11, 8.48), (2.64, 8.59), (2.83, 9.14), (2.03, 9.76),
                              (1.92, 9.09)], 4.49, 4.65, 'y', .033)
            t.plate("aqua", [(2.16, 8.89), (2.55, 8.80), (2.63, 9.03), (2.12, 9.37)], 4.62, 4.69, 'y')


def canopy_o(t, *, crest_strip=True):
    # Smoked glass over a raked elliptical dome. The centre rib follows the glass all the way
    # over the crown, with narrow cheeks picking up a glint of light at lower angles.
    base = 9.34
    height = 4.94
    def point(a, f, r=1):
        phi = math.radians(f)
        yaw = math.radians(a)
        h = math.sin(phi)
        return (3.98 * r * math.sin(yaw) * math.cos(phi),
                4.16 * r * math.cos(yaw) * math.cos(phi) + .36 - .74 * h,
                base + height * r * h)
    t.lathe(["graphite", "gasket", "bronze"], (0, .28),
            [(8.34, 3.75), (9.23, 4.13), (9.71, 4.17), (9.92, 4.12)], n=32)
    lats = [-8, 8, 19, 29, 41, 53, 65, 75, 85]
    t.loft("opal", [[point(11.25 * i, f) for i in range(32)] for f in lats])
    # Thin seal at the foot of the canopy.
    t.loft("bronze", [[point(11.25 * i, f, r) for i in range(32)] for f, r in
                        [(9, .975), (9, 1.014), (12, 1.012), (12, .965)]], loop=True)
    def spine(col, width, offset, start, end):
        rows = []
        for i in range(19):
            f = start + (end - start) * i / 18
            a = width * (1.0 - .29 * math.sin(math.radians(f)))
            rows.append([(x, y, z) for x, r in [(-a, -.051), (-a, offset), (a, offset), (a, -.051)]
                         for _, y, z in [point(0, f, 1 + r)]])
        t.loft(col, rows)
    spine("graphite", .243, .026, 5, 171)
    spine("nickel", .116, .036, 16, 136)
    for s in (-1, 1):
        with t.pose(mirror=s):
            # Two tapering braces rise into the spine at the top.
            rows = []
            for i in range(13):
                f = 7 + i * 6.72
                a = 109 - i * 4.43
                w = 3.19 + i * .12
                rows.append([point(a + da, f, r) for da, r in
                            [(-w, .97), (-w, 1.022), (w, 1.022), (w, .97)]])
            t.loft("graphite", rows)
            # A lighter sweep at each side of the aft spine.
            t.plate("bone", [(-5.83, 10.39), (-5.08, 10.24), (-2.09, 13.11),
                             (-2.63, 13.88), (-4.65, 13.58)], 1.05, 1.79, 'x', .12)
            t.plate("band", [(-5.71, 10.22), (-4.89, 11.07), (-5.09, 12.77),
                             (-6.22, 11.91)], 1.72, 1.87, 'x', .053)
    # The aft fin and its staggered vanes follow the curve of the glass.
    profile = [(-7.97, 8.94), (-6.05, 8.23), (-4.34, 8.45), (-2.20, 12.81), (-.80, 14.03),
               (-1.68, 14.77), (-3.81, 14.54), (-5.82, 13.46), (-7.15, 11.76)]
    t.plate("iron", profile, -1.61, 1.61, 'x', .117, 2)
    t.plate("team", [(-6.07, 13.24), (-4.06, 14.15), (-1.61, 14.05), (-.43, 14.32),
                     (-1.47, 14.96), (-3.69, 14.81), (-5.66, 13.83)], -1.44, 1.44, 'x', .115)
    t.plate("gasket", [(-5.38, 13.42), (-3.82, 14.51), (-3.86, 14.82), (-5.57, 14.10)],
            -1.09, 1.09, 'x', .059)
    for j in range(3):
        y = -5.46 + .50 * j
        z = 14.12 + j * .207
        t.plate("nickel", [(y - .026, z - .29), (y + .24, z - .16),
                           (y + .29, z + .196), (y, z + .083)], -.87, .87, 'x')
    if crest_strip:
        t.plate("bronze", [(-3.74, 14.56), (-1.51, 14.73), (-1.64, 15.07), (-3.72, 14.89)],
                -.26, .26, 'x', .056)
    for i in range(5):
        y = -7.93 + i * .332
        z = 9.41 + i * .69
        t.plate("dove", [(y - .29, z), (y + .69, z), (y + .76, z + .30), (y - .28, z + .21)], -1.34, 1.34, 'x')
    t.box("graphite", -1.60, 1.60, -8.13, -7.46, 8.47, 9.47, .12, .21)
    for x in (-1.23, .30):
        t.box("tail", x, x + .93, -8.19, -8.01, 8.79, 9.13, .064)


def centreline_o(t, detail):
    ctr = (0, 9.20)
    t.lathe(["iron", "gasket", "dove", "iron"], ctr,
            [(2.78, 2.26), (4.43, 2.06), (4.91, 1.92), (5.48, 1.81), (5.64, 1.56)], 'y', 16)
    detail.lathe(["iron", "dove", "steel", "bronze", "iron", "steel", "graphite", "dove", "iron",
                  "graphite", "black"], ctr,
                 [(3.70, 1.42), (5.81, 1.42), (6.77, 1.31), (7.02, 1.22), (7.21, 1.21),
                  (11.43, 1.01), (13.61, .937), (14.69, 1.163), (15.82, 1.21), (16.30, 1.08),
                  (16.30, .71), (15.04, .68)], 'y', 18)
    detail.lathe(["band", "enamel", "bronze"], ctr,
                 [(7.28, 1.31), (7.54, 1.32), (9.83, 1.17), (10.02, 1.14)], 'y', 14)
    detail.disc("dove", ctr, 1.27, 14.94, 15.30, 'y', 18)


def design_wide(house, tint):
    kit = Kit(HOUSES[house] + "_COMBAT_TANK", FINISH, tint)
    b = kit.part("body")
    for s in (-1, 1):
        with b.pose(mirror=s):
            broad_treads(b, house == 2)
            if house == 1:
                flank_h(b)
            else:
                flank_o(b)
    broad_frame(b, house == 2)
    broad_wheels(kit, house == 2)
    if house == 1:
        t = kit.part("turret", (0, 0, 6))
        detail = kit.part("barrel", (0, 5.80, 9.30), "turret")
        turret_h(t)
        centreline_h(t, detail)
        end = (0, 14.20, 9.30)
    else:
        t = kit.part("turret", (0, 0, 6.60))
        detail = kit.part("barrel", (0, 3.80, 9.20), "turret")
        crown_o(t)
        canopy_o(t)
        centreline_o(t, detail)
        end = (0, 16.30, 9.20)
    kit.build()
    kit.marker("fx_muzzle_0", end, "barrel")
    return kit


def design(house=0, tint=(.079, .19, .45, 1)):
    if house != 0:
        return design_wide(house, tint)
    kit = Kit(HOUSES[house] + "_COMBAT_TANK", FINISH, tint)
    b = kit.part("body")
    with b.pose((.5, 0, 0)):
        for s in (-1, 1):
            with b.pose(mirror=s):
                tread(b)
                shoulder(b)
                frame(b)
        body_core(b)
    wheels(kit, .5)
    t = kit.part("turret", (0, 0, 7.8))
    detail = kit.part("barrel", (0, 8.3, 10.35), "turret")
    housing_a(t)
    crown_a(t)
    centreline_a(t, detail)
    kit.build()
    return kit


def preview(house, brand):
    return design(house, brand).root


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="output pack root")
    parser.add_argument("--house", type=str.upper, choices=HOUSES, default="ATREIDES")
    parser.add_argument("--work", type=Path, help="keep the atlas images under this directory")
    parser.add_argument("--turntable", type=Path, help="optional Blender review renders")
    parser.add_argument("--bake-size", type=int, default=1536)
    parser.add_argument("--samples", type=int, default=48)
    parser.add_argument("--lod", type=float, help="override the simplified mesh ratio")
    args = parser.parse_args(argv)
    if args.lod is None:
        args.lod = .327 if args.house == "ATREIDES" else .30
    if not 0 < args.lod < 1 or args.bake_size < 256 or args.samples < 1:
        parser.error("Use a positive sample count, atlas size >= 256 and a LOD ratio between 0 and 1.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = design(HOUSES.index(args.house))
    work = (args.work or Path(bpy.app.tempdir)) / kit.key
    export(kit, args.out / "models/unit", work, args.bake_size, args.samples, args.lod)
    if args.turntable:
        import reimagined_kit as rk
        colours = ((.32, .48, .73), (.78, .195, .128), (.15, .55, .35))
        rk.review(kit.root, str(args.turntable), str(work), args.house.lower() + "_tank",
                  samples=args.samples, dist=2.3, target=(0, 0, .20),
                  house_rgb=colours[HOUSES.index(args.house)])


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
