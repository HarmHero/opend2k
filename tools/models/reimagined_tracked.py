"""Reimagined tracked vehicles for OpenD2K.

Generate one articulated GLB and one shared-texture LOD. Work in model pixels,
Z up, +Y forward. The stock sockets, cosmetic poses and ground plane are fixed.
"""
import argparse
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import reimagined_combat_tank_v4 as v4  # noqa: E402
import reimagined_insignia as insignia  # noqa: E402
from reimagined_industrial import Kit, export, inset, plane, rect, _field  # noqa: E402


FINISH = {
    **v4.FINISH,
    "chalk": ("faf6e9", .37, .08, "paint"),
    "limestone": ("e1dcc8", .46, .10, "paint"),
    "flint": ("706a60", .49, .31, "steel"),
    "dust": ("b6a592", .54, .22, "paint"),
    "aluminium": ("a9acb1", .38, .68, "steel"),
    "straw": ("e8b26a", .43, .46, "paint"),
    "thin": ("f5f2e7", .36, .12, "team"),
    "ink": ("8b9090", .48, .13, "team"),
    "ice": ("51d6da", .2, .28, "glass", .68),
    "optic": ("132331", .20, .43, "glass", .083, "41b6c1"),
    "indigo": ("182734", .55, .28, "paint"),
    "oxide": ("894325", .51, .28, "paint"),
    "brass": ("c38f4f", .295, .69, "steel"),
    "pulse": ("e9381c", .29, .27, "glass", .35),
}


def windwash(pos, normal, occ, edge, solid, team, lattice, cols, rough, metallic):
    """Salt abrasion on sunlit planes, sand kicked up under the skirting.

    Evaluate in rest space so UV cuts never reverse the direction of a streak.
    Weather the player insignia lightly so it stays legible at long distance.
    """
    import numpy as np
    def sat(x):
        return np.clip(x, 0, 1)
    storm = _field(lattice, pos, (.072, .186, .085), 11)
    drift = _field(lattice, pos, (.009, .080, .013), 19)
    fleck = _field(lattice, pos, .006, 22)
    low = sat((.25 - pos[..., 2]) * 4.7)
    side = sat(abs(normal[..., 0]) + .36 * normal[..., 1])
    crown = sat(normal[..., 2] * 1.4)
    paint = solid * (1 - .63 * team)
    peel = sat(.62 * storm + .44 * drift + .58 * fleck + .46 * edge - .36)
    wash = sat(.30 + .35 * storm + .45 * drift + .34 * fleck)
    dust = (low * (.45 + .40 * side) + .29 * crown + .14 * (1 - occ)) * wash * paint
    # Soft, warm deposits with cold metal catching the intermittent scrapes.
    cols += (np.array((.735, .59, .42), np.float32) - cols) * dust[..., None] * .64
    light = (.14 * crown * (.86 + .38 * storm) + .047 * side) * paint * occ
    cols += (1 - cols) * light[..., None]
    bare = peel * edge * paint
    cols += (np.array((.51, .49, .47), np.float32) - cols) * bare[..., None] * .83
    rough += .17 * dust - .091 * bare
    metallic += .26 * bare - .13 * dust
    return .06 * dust - .13 * bare


def badge(p, face, colour, base, height, axis='z'):
    """An inset in a raised frame with a narrow, dark gasket."""
    p.plate("graphite", face, base, height, axis)
    p.plate(colour, inset(face, .095), height - .018, height + .029, axis)


def knuckle(p, at, a, r=.25, axis='x', colour="steel"):
    p.disc("gasket", at, r, a - .086, a + .016, axis, 10)
    p.disc(colour, at, .69 * r, a + .012, a + .076, axis, 6)


def rail(p, x, a, b, z, height=.54, thickness=.078):
    p.rod("flint", (x, a, z - .04), (x, a + .16, z + height), thickness * 1.18)
    p.rod("flint", (x, b, z - .04), (x, b - .16, z + height), thickness * 1.18)
    p.rod("aluminium", (x, a + .11, z + height), (x, b - .11, z + height), thickness)


def running_gear(kit, b, long):
    """Two tread layers and explicit rotating hubs, with different spans per chassis."""
    inner, outer = (5.62, 9.12) if long else (5.69, 9.92)
    aft, fore = (-10.88, 9.94) if long else (-7.68, 7.71)
    radius = 2.45
    rim = []
    for y, base in ((fore, -math.pi / 2), (aft, math.pi / 2)):
        for i in range(13):
            a = base + math.pi * i / 12
            rim.append(Vector((y + radius * math.cos(a), radius + radius * math.sin(a))))
    back = v4.V3.inset(rim, .32)
    mid = (outer + inner) / 2
    for s, suffix in ((1, 'R'), (-1, 'L')):
        with b.pose(mirror=s):
            b.loft("belt", [plane(p, x, 'x') for x, p in
                            ((inner, rim), (outer, rim), (outer, back), (inner, back))], loop=True)
            for pos, t in v4.V3.along(rim, .926 if long else .878):
                n = Vector((t.y, -t.x))
                def shoe(x, outline, shift=0):
                    return plane([pos + t * (i + shift) + n * j for i, j in outline], x, 'x')
                pad = [(-.368, -.217), (.368, -.217), (.368, .072), (.29, .16), (-.29, .16), (-.368, .072)]
                b.loft("shoe", [shoe(inner - .034, pad), shoe(outer + .052, pad)])
                bar = [(-.127, .14), (.141, .14), (.091, .285), (-.074, .285)]
                b.loft("grip", [shoe(inner + .105, bar), shoe(mid, bar, -.18 if long else .18),
                                shoe(outer - .08, bar)])
            b.box("gasket", inner - .12, outer - .2, aft + 1.82, fore - 1.82, .73, 4.5, .15)
            b.box("iron", inner - .38, inner + .16, aft + 1.47, fore - 1.47, 2.04, 4.49, .075)
            b.plate("cast", [(aft + .28, 2.94), (aft + 1.52, 1.81), (fore - 1.41, 1.81),
                             (fore - .49, 3.5), (fore - 2.35, 4.28), (aft + 2.57, 4.28)],
                    outer - .41, outer + .006, 'x', .055)
            count = 6 if long else 4
            for i in range(count):
                y = aft + 3.36 + i * (fore - aft - 6.72) / (count - 1)
                ctr = (y, 1.753)
                b.disc("tyre", ctr, 1.32, outer - .32, outer + .10, 'x', 14)
                b.lathe(["steel", "shade", "graphite"], ctr, [(outer + .09, 1.05), (outer + .215, .94),
                        (outer + .21, .71), (outer + .17, .63)], 'x', 12)
                b.disc("tarnish", ctr, .45, outer + .16, outer + .265, 'x', 8)
        for name, y in (("idler", aft), ("sprocket", fore)):
            m = kit.part(name + "_" + suffix, (s * mid, y, radius))
            with m.pose(mirror=s):
                ctr = (y, radius)
                m.lathe(["iron", "tyre", "shoe", "graphite"], ctr,
                        [(inner + .09, 1.74), (inner + .31, 1.993), (outer, 1.993), (outer + .09, 1.84),
                         (outer + .11, 1.51)], 'x', 18)
                m.lathe(["steel", "dove", "iron", "shade"], ctr,
                        [(outer + .08, 1.52), (outer + .17, 1.52), (outer + .195, 1.29),
                         (outer + .132, 1.16), (outer + .18, .79)], 'x', 16)
                for i in range(6):
                    a = math.tau * i / 6
                    m.disc("gasket", (y + 1.05 * math.cos(a), radius + 1.05 * math.sin(a)),
                           .156, outer + .137, outer + .20, 'x', 6)
                m.disc("iron", ctr, .77, outer + .167, outer + .33, 'x', 10)
                m.disc("bronze" if y > 0 else "fog", ctr, .48, outer + .29, outer + .37, 'x', 8)
                m.disc("cast", ctr, .239, outer + .34, outer + .426, 'x', 6)
                m.disc("steel", ctr, .98, inner - .032, inner + .129, 'x', 12)


def siege_shoulders(b):
    # Long pale run. The profile rises at the rear and tucks in above the front lamp.
    contour = [(-12.72, 4.93), (-11.81, 4.28), (10.13, 4.28), (11.32, 5.39),
               (11.28, 6.37), (8.02, 6.83), (-4.59, 7.16), (-10.79, 7.27), (-12.72, 6.05)]
    b.plate("iron", contour, 5.49, 9.18, 'x', .13)
    # A recessed dark strip between the moving parts and the armour.
    b.plate("graphite", [(-11.98, 4.09), (-8.57, 2.64), (7.19, 2.64), (10.95, 4.64),
                         (9.67, 5.27), (-11.22, 5.36)], 9.03, 9.44, 'x', .087)
    b.plate("steel", [(-10.51, 4.07), (-8.42, 3.04), (7.28, 3.04), (9.61, 4.32),
                      (8.97, 4.46), (-10.29, 4.37)], 9.37, 9.57, 'x', .048)
    for i in range(6):
        y = -8.13 + i * 2.917
        b.plate("graphite", [(y, 3.29), (y + 1.96, 3.29), (y + 2.31, 3.84), (y + .24, 3.84)],
                9.53, 9.625, 'x')
        b.rod("flint", (9.68, y + .81, 3.31), (9.68, y + 1.03, 3.81), .068, n=5)
    def fender(lo, hi, h0, h1, col, ledge=0, inset_x=0):
        def rib(y, h, d=0):
            x = 9.84 - d - inset_x
            return plane([(5.17 + d, 4.96), (x - .32, 4.61 + ledge), (x, 5.19 + ledge),
                          (x, h - .64), (x - .69, h - .08), (6.22 + d, h), (5.17 + d, h - .52)], y, 'y')
        b.loft(["flint", col, col], [rib(lo, h0 - .10, .115), rib(lo + .107, h0),
                                    rib(hi - .118, h1), rib(hi, h1 - .105, .13)], bevel=.051)
    fender(-12.92, -10.52, 6.49, 7.62, "bone", .25, .17)
    fender(-10.44, -7.87, 7.63, 7.73, "ivory")
    fender(-7.81, -6.73, 7.73, 7.70, "band")
    fender(-6.66, -2.91, 7.69, 7.54, "shell")
    fender(-2.84, 1.51, 7.54, 7.41, "limestone")
    fender(1.58, 5.94, 7.41, 7.26, "ivory")
    fender(6.01, 9.94, 7.26, 6.91, "shell")
    fender(10.01, 11.46, 6.93, 6.62, "ivory", .26, .18)
    for y in (-10.06, -6.05, -2.24, 2.12, 6.63, 9.31):
        knuckle(b, (y, 5.34), 9.83, .198, colour="flint")
    badge(b, rect(-5.71, -3.48, 5.47, 6.37, .22), "iron", 9.8, 9.9, 'x')
    for i in range(4):
        b.rod("steel", (9.96, -5.42 + i * .435, 5.54), (9.96, -5.23 + i * .435, 6.27), .066)
    b.box("shade", 6.24, 8.86, -10.08, -8.18, 7.43, 7.78, .04, .26)
    b.box("black", 6.39, 8.71, -9.93, -8.33, 7.62, 7.831, corner=.123)
    for i in range(5):
        y = -9.73 + .29 * i
        b.rod("dove", (6.51, y, 7.87), (8.58, y, 7.87), .081, n=5)
    rail(b, 8.72, -5.57, -3.37, 7.45, .35)
    rail(b, 8.72, 2.03, 5.19, 7.23, .42)
    # Road dust collects behind these little steps on the front two plates.
    for y in (6.73, 7.14, 7.55):
        z = 7.26 - .081 * (y - 6.01)
        b.plate("flint", [(6.33, y), (8.76, y), (8.38, y + .21), (6.33, y + .21)],
                z - .112, z + .039)
    b.box("iron", 9.73, 9.92, 2.84, 5.49, 5.23, 6.22, .066, .16)
    for i, size in enumerate((.46, .621, .46)):
        y = 3.14 + .723 * i
        b.plate("chalk" if i != 1 else "straw", rect(y, y + size, 5.52, 5.97, .076),
                9.853, 9.957, 'x')
    # Blue-white running lights are centred on the pack's headlight markers.
    badge(b, rect(5.96, 8.93, 5.34, 6.54, .215), "steel", 11.30, 11.52, 'y')
    b.plate("gasket", rect(6.14, 8.66, 5.44, 6.43, .15), 11.49, 11.563, 'y')
    b.plate("ice", rect(6.29, 8.51, 5.614, 6.259, .11), 11.537, 11.592, 'y')
    b.plate("lamp", rect(7.05, 7.75, 5.69, 6.18, .09), 11.557, 11.623, 'y')
    b.box("graphite", 6.12, 8.94, -13.033, -12.41, 5.06, 6.18, .109, .19)
    for x in (6.63, 7.52, 8.41):
        b.disc("flint", (x, 5.67), .321, -12.92, -13.117, 'y', 10)
        b.disc("oxide", (x, 5.67), .218, -13.110, -13.157, 'y', 8)


def siege_deck(b):
    # Recessed front glacis, ribbed cooling deck aft.
    b.plate("iron", [(-10.63, 4.03), (-8.08, 1.61), (6.89, 1.61), (10.26, 3.14),
                     (10.26, 4.43), (7.84, 5.48), (-8.03, 6.24), (-10.63, 5.29)], -5.85, 5.85, 'x', .23)
    b.box("graphite", -4.25, 4.25, 9.82, 10.36, 3.14, 4.44, .086, .34)
    for i in range(3):
        z = 3.32 + .39 * i
        b.rod("steel", (-3.82, 10.36, z), (3.82, 10.36, z), .092)
    b.plate("band", [(8.64, 4.56), (10.34, 4.007), (10.87, 4.62), (10.68, 5.38), (8.64, 5.53)],
            -5.68, 5.68, 'x', .124)
    b.plate("shell", [(3.12, 4.73), (10.57, 5.19), (9.47, 5.96), (5.09, 6.48), (3.56, 6.33)],
            -5.54, 5.54, 'x', .09)
    with b.pose((0, 7.38, 6.225), rot=math.radians(-6.75), axis='X'):
        b.box("team", -5.32, 5.32, .94, 1.83, -.133, .058, .042, .21)
        b.box("gasket", -3.96, 3.96, -1.98, .51, -.143, .095, .035, .413)
        b.box("limestone", -3.87, 3.87, -1.87, .407, .018, .27, .046, .39)
        b.disc("iron", (-1.88, -.685), .949, .24, .33, n=16)
        b.disc("bone", (-1.88, -.685), .851, .31, .49, n=16, bevel=.062)
        b.rod("steel", (-2.32, -.638, .52), (-1.62, -.638, .52), .084)
        b.box("dove", .32, 3.39, -1.43, -.15, .18, .46, .06, .18)
        badge(b, rect(.58, 3.12, -1.233, -.33, .18), "optic", .43, .52)
        b.box("surf", .88, 2.86, -.757, -.49, .543, .572)
    b.box("shade", -5.94, 5.94, -10.31, -3.16, 5.18, 7.16, .21, .94)
    b.box("gasket", -3.02, 3.02, -10.79, -10.11, 3.91, 6.65, .081, .178)
    for i in range(5):
        z = 4.27 + .48 * i
        b.plate("steel", [(-11.01, z), (-10.72, z - .08), (-10.69, z + .16), (-10.97, z + .14)],
                -2.77, 2.77, 'x')
    for s in (-1, 1):
        with b.pose(mirror=s):
            siege_shoulders(b)
            b.box("dust", 3.03, 5.35, -10.26, -5.13, 5.53, 7.35, .151, .35)
            b.box("gasket", 2.84, 4.32, -10.49, -10.09, 6.27, 7.10, .071, .121)
            b.box("tail", 3.082, 4.123, -10.54, -10.41, 6.49, 6.86, .062)
            b.box("iron", 2.61, 4.27, 10.27, 10.79, 3.58, 4.38, .061, .128)
            b.rod("burnt", (3.57, 10.62, 4.28), (3.57, 11.23, 3.684), .15)
            b.rod("bronze", (3.12, 11.23, 3.684), (4.02, 11.23, 3.684), .112)
    b.lathe(["iron", "dove", "shade", "graphite", "aluminium", "gasket"], (0, 0),
            [(4.25, 5.72), (6.77, 5.73), (7.20, 5.30), (7.85, 4.97), (8.04, 4.84),
             (8.31, 4.69), (8.43, 4.52)], n=24)


def flash_pair(kit, parent, index, at, tilt):
    """Keep the original event point and give its 3D flash a local +Y axis in glTF."""
    kit.marker(f"fx_muzzle_{index}", at, parent)
    marker = kit.marker(f"fx_flash_{index}", at, parent)
    marker.rotation_euler.x = tilt - math.pi / 2
    bpy.context.view_layer.update()


SADDLE_TILT = math.atan2(2.58856, 10.38216)


def siege_crown(t, detail):
    # A rotating skirt, flared cheeks and a single stepped saddle. Clear the deck
    # at every heading, including the raised rear cooling vanes.
    t.lathe(["iron", "sand", "ivory", "steel", "graphite", "shade"], (0, 0),
            [(8.443, 4.48), (8.64, 4.76), (9.13, 4.94), (9.88, 4.71),
             (10.13, 4.56), (10.41, 4.44), (10.70, 4.18)], n=28, phase=math.pi / 28)
    side = [(-10.52, 10.77), (-8.74, 9.83), (-3.61, 8.86), (2.44, 9.63), (4.18, 11.01),
            (2.93, 12.46), (-3.76, 14.93), (-8.12, 14.50), (-10.66, 12.62)]
    t.plate("iron", side, -3.01, 3.01, 'x', .22)
    t.box("cast", -3.63, 3.63, -11.33, -4.18, 11.17, 16.83, .192, .94)
    t.plate("graphite", rect(-3.55, 3.55, 11.19, 16.88, 1.13), -10.13, -11.74, 'y', .16)
    t.lathe(["steel", "iron", "aluminium", "flint", "graphite", "cast"], (0, 14.48),
            [(-11.36, 2.24), (-11.99, 2.63), (-12.26, 2.63), (-13.31, 2.28), (-13.48, 2.21),
             (-13.48, 1.87), (-13.19, 1.74)], 'y', 20)
    t.disc("steel", (0, 14.48), 1.04, -13.13, -13.30, 'y', 14)
    t.disc("shade", (0, 14.48), .63, -13.27, -13.35, 'y', 8)
    for s in (-1, 1):
        with t.pose(mirror=s):
            cuff = [(-8.14, 10.07), (-4.86, 8.97), (2.89, 9.36), (4.90, 11.33),
                    (2.98, 13.41), (.55, 14.67), (-4.17, 14.92), (-7.82, 13.48)]
            t.loft(["sand", "bone", "shell", "ivory"],
                   [plane(cuff, 2.56, 'x'), plane(cuff, 3.96, 'x'), plane(inset(cuff, .39), 5.04, 'x'),
                    plane(inset(cuff, 1.087), 5.59, 'x'), plane(inset(cuff, 1.24), 5.62, 'x')])
            # Keep the heat slots and the small index panel flush against the cheek.
            port = [(-6.40, 11.74), (-4.55, 11.18), (-4.10, 11.38), (-4.17, 12.63),
                    (-4.79, 13.10), (-5.89, 12.89)]
            t.plate("dove", port, 5.19, 5.72, 'x', .055)
            t.plate("iron", inset(port, .127), 5.63, 5.749, 'x')
            for j in range(3):
                y = -5.69 + j * .48
                t.rod("steel", (5.777, y, 11.78), (5.777, y + .24, 12.68), .089, n=5)
            # A diagonal accent breaks the blank field beside the roundel.
            t.plate("ink", [(.08, 10.77), (.44, 10.69), (1.51, 12.81), (1.09, 12.83)],
                    5.444, 5.664, 'x')
            t.plate("enamel", [(.66, 10.706), (1.78, 10.75), (2.76, 11.71), (1.98, 12.82),
                                (1.70, 12.77)], 5.394, 5.676, 'x', .046)
            t.disc("chalk", (1.79, 11.42), .179, 5.664, 5.702, 'x', 6)
            for y, z in ((-3.90, 13.34), (-2.32, 10.37), (.198, 13.48)):
                knuckle(t, (y, z), 5.638, .176, colour="flint")
            ctr = (-1.94, 11.97)
            t.lathe(["iron", "aluminium", "flint", "band", "ink"], ctr,
                    [(5.17, 1.79), (5.66, 1.74), (5.73, 1.65), (5.76, 1.39),
                     (5.78, 1.31), (5.81, 1.05)], 'x', 18)
            t.disc("iron", ctr, .86, 5.78, 5.88, 'x', 12)
            t.disc("aluminium", ctr, .55, 5.85, 5.93, 'x', 8)
            for i in range(5):
                a = math.tau * i / 5
                t.disc("flint", (ctr[0] + 1.533 * math.cos(a), ctr[1] + 1.533 * math.sin(a)),
                       .11, 5.733, 5.788, 'x', 6)
            t.plate("enamel", [(-11.49, 13.74), (-10.60, 11.34), (-8.93, 11.16), (-7.54, 13.42),
                               (-7.09, 15.26), (-8.16, 16.91), (-10.96, 16.59)], 3.11, 3.88, 'x', .18)
            t.box("gasket", 3.76, 4.05, -10.43, -8.67, 13.37, 15.73, .087, .13)
            for j in range(5):
                z = 13.67 + .43 * j
                t.rod("dove", (4.07, -10.28, z), (4.07, -8.76, z), .091, n=5)
            t.rod("iron", (4.024, -9.60, 11.84), (4.09, -6.21, 10.97), .215)
            t.rod("brass", (4.024, -9.62, 11.84), (4.08, -8.65, 11.60), .235)
            t.rod("steel", (4.09, -6.34, 11.02), (4.19, -5.23, 10.86), .136)
            t.box("graphite", 2.05, 2.93, 2.99, 4.62, 10.94, 12.04, .088, .24)
            t.box("amber", 2.23, 2.75, 4.45, 4.71, 11.42, 11.70, .071)
    t.box("limestone", -3.37, 3.37, -10.66, -6.91, 15.86, 17.68, .18, .67)
    t.box("iron", -2.29, 2.29, -10.01, -8.22, 17.38, 17.77, .086, .227)
    for i in range(7):
        x = -.13 + (i - 3) * .59
        t.rod("steel", (x, -9.79, 17.82), (x + .22, -8.46, 17.82), .113, n=6)
    # The pivot and flash stay on the existing animation path in both LODs.
    a = SADDLE_TILT
    origin = (0, .77624, 15.99354)
    with t.pose(origin, rot=a, axis='X'):
        for lo, hi, w, mat in ((-8.92, -7.39, 3.66, 'team'), (-7.32, -4.55, 3.84, 'ivory'),
                              (-4.47, -3.37, 3.96, 'team'), (-3.30, -.56, 3.75, 'limestone')):
            p = rect(-w, w, -2.47, 3.94, .94)
            q = inset(p, .192)
            t.loft(["shade", mat, mat], [plane(q, lo, 'y'), plane(p, lo + .245, 'y'),
                                        plane(p, hi - .257, 'y'), plane(q, hi, 'y')], .086)
        t.box("dust", -1.60, 1.60, -7.32, -.616, 3.36, 4.03, .088, .38)
        t.box("iron", -.91, .91, -6.88, -1.82, 3.97, 4.16, .062, .32)
        t.box("sand", -.66, .66, -6.62, -2.01, 4.12, 4.21, .049, .21)
        for i in range(3):
            y = -5.93 + i * .77
            t.plate("ink", [(-.47, y), (0, y + .33), (.47, y), (.47, y + .28),
                            (0, y + .62), (-.47, y + .28)], 4.178, 4.251)
        t.disc("flint", (0, -2.72), .354, 4.193, 4.278, n=10)
        t.disc("brass", (0, -2.72), .21, 4.251, 4.314, n=6)
        t.lathe(["iron", "dove", "steel", "iron"], (0, 0),
                [(-.97, 2.81), (-.34, 2.89), (.05, 2.74), (.36, 2.56), (.37, 2.37)], 'y', 20)
    with detail.pose(origin, rot=a, axis='X'):
        end = math.hypot(2.58856, 10.38216)
        detail.lathe(["graphite", "steel", "aluminium", "iron", "dove", "aluminium", "steel",
                      "dove", "iron", "aluminium", "steel", "graphite", "black"], (0, 0),
                     [(-2.51, 2.28), (.58, 2.27), (.83, 2.42), (2.47, 2.38), (2.66, 2.26),
                      (2.82, 2.08), (7.07, 1.89), (7.48, 1.82), (8.09, 1.81), (8.16, 1.97),
                      (end - .24, 2.05), (end, 1.94), (end, 1.31), (end - 1.85, 1.27)], 'y', 24)
        detail.disc("bronze", (0, 0), 2.055, 3.03, 3.24, 'y', 24)
        for i in range(8):
            with detail.pose(rot=math.tau * i / 8, axis='Y'):
                detail.rod("dove", (0, 3.54, 2.068), (0, 6.95, 1.897), .082, n=6)
        detail.disc("iron", (0, 0), 2.063, 9.79, 10.11, 'y', 24)


def siege(tint):
    kit = Kit("SIEGE_TANK", FINISH, tint)
    b = kit.part("body")
    running_gear(kit, b, True)
    siege_deck(b)
    badge(b, rect(-2.83, 2.83, -9.99, -6.43, .46), "gasket", 7.041, 7.24)
    for j in range(6):
        y = -9.61 + .51 * j
        b.rod("steel", (-2.43, y, 7.34), (2.43, y, 7.34), .119, n=6)
    for s in (-1, 1):
        with b.pose(mirror=s):
            rail(b, 4.29, -9.49, -6.81, 7.29)
    t = kit.part("turret", (0, 0, 15.8))
    detail = kit.part("barrel", (0, .77624, 15.99354), "turret")
    siege_crown(t, detail)
    kit.build()
    flash_pair(kit, "barrel", 0, (0, 11.1584, 18.58210), SADDLE_TILT)
    return kit


def carrier_nacelle(b):
    # Three staggered elements. A low cooling fairing, a short raised bridge
    # and a pale, swept prow frame the central cab.
    side = [(-9.75, 4.93), (-8.32, 3.36), (7.21, 3.36), (9.74, 5.18),
            (8.97, 5.59), (1.87, 5.43), (-8.51, 5.51)]
    b.plate("iron", side, 5.488, 9.91, 'x', .123)
    b.plate("graphite", [(-8.99, 4.77), (-6.22, 3.22), (6.28, 3.22), (8.83, 4.91),
                         (6.19, 5.51), (-6.61, 5.51)], 9.724, 10.161, 'x', .06)
    ledge = [(-6.48, 4.57), (-4.44, 2.92), (4.11, 2.92), (6.473, 4.73),
             (5.30, 5.63), (-5.89, 5.63)]
    b.loft(["shade", "sand", "bone"],
           [plane(ledge, 9.854, 'x'), plane(ledge, 10.164, 'x'),
            plane(inset(ledge, .29), 10.447, 'x'), plane(inset(ledge, .387), 10.496, 'x')])
    badge(b, [(-4.33, 3.77), (4.10, 3.77), (5.29, 4.69), (-5.28, 4.69)],
          "iron", 10.39, 10.554, 'x')
    for i in range(10):
        y = -4.18 + .866 * i
        b.rod("dove", (10.616, y, 3.858), (10.616, y + .454, 4.577), .081, n=5)
    b.box("team", 9.42, 10.703, -.82, .72, 3.451, 5.41, .093, .179)
    knuckle(b, (-.05, 4.278), 10.701, .39, colour="ivory")

    # Softly faceted crowns. Varying offsets make the side shapes read even
    # when the entire column has the same player tint.
    aft = [(5.33, -10.08), (9.04, -10.08), (10.711, -8.47), (10.92, -4.36),
           (9.68, -.99), (5.94, -.69), (5.13, -3.58)]
    b.loft(["graphite", "flint", "dust", "bone", "limestone"],
           [plane(inset(aft, .42), 4.37), plane(inset(aft, .25), 5.39), plane(aft, 5.62),
            plane(aft, 6.43), plane(inset(aft, .71), 7.18), plane(inset(aft, .87), 7.23)])
    intake = rect(6.34, 9.62, -8.54, -5.57, .515)
    badge(b, intake, "gasket", 7.124, 7.309)
    for i in range(6):
        x = 6.79 + i * .47
        b.rod("steel", (x, -8.13, 7.416), (x, -5.97, 7.416), .119, n=6)
    b.box("dove", 6.49, 9.24, -4.98, -2.57, 7.04, 7.34, .093, .492)
    b.box("sand", 6.64, 9.11, -4.79, -2.76, 7.24, 7.43, .052, .426)
    rail(b, 7.84, -4.42, -3.07, 7.42, .32)
    b.plate("team", [(-8.59, 5.583), (-6.76, 5.663), (-6.15, 6.33), (-6.37, 6.95),
                     (-8.14, 6.95), (-8.67, 6.49)], 9.29, 10.922, 'x', .1)
    b.box("band", 9.78, 10.326, -10.27, -7.94, 2.91, 5.42, .105, .17)
    b.box("gasket", 9.429, 10.436, -10.41, -9.69, 3.013, 3.981, .104, .134)
    b.disc("tail", (9.912, 3.462), .333, -10.347, -10.469, 'y', 12)
    b.disc("iron", (7.86, 5.86), .818, -9.72, -10.241, 'y', 14)
    b.lathe(["flint", "dove", "black"], (7.86, 5.86), [(-10.16, .69), (-10.397, .72),
            (-10.51, .62), (-10.37, .49)], 'y', 14)
    b.box("iron", 5.748, 9.872, -2.09, 3.76, 4.91, 5.55, .067)
    b.plate("team", [(-1.29, 5.36), (2.79, 5.34), (2.267, 6.76), (.73, 6.81), (-.83, 6.43)],
            5.21, 10.135, 'x', .123)
    b.box("gasket", 6.267, 9.177, -.32, 1.89, 6.063, 6.872, .101, .326)
    for i in range(4):
        y = -.02 + .459 * i
        b.rod("aluminium", (6.58, y, 6.911), (8.907, y, 6.911), .104, n=5)

    fore = [(5.43, 2.3), (8.80, 1.90), (10.91, 4.12), (10.781, 7.30), (8.66, 10.11),
            (6.56, 10.11), (4.39, 7.81), (4.51, 4.02)]
    b.loft(["iron", "dove", "bone", "ivory", "chalk"],
           [plane(inset(fore, .372), 4.76), plane(inset(fore, .087), 5.38), plane(fore, 6.56),
            plane(inset(fore, .43), 7.25), plane(inset(fore, .946), 7.809), plane(inset(fore, 1.26), 7.93)])
    b.box("gasket", 6.467, 8.929, 9.91, 10.177, 5.297, 6.51, .134, .13)
    b.plate("dove", rect(6.553, 8.848, 5.354, 6.426, .215), 10.108, 10.21, 'y')
    b.plate("ice", rect(6.766, 8.621, 5.585, 6.249, .161), 10.18, 10.254, 'y')
    b.plate("lamp", rect(7.43, 7.96, 5.591, 6.217, .122), 10.23, 10.29, 'y')
    b.plate("graphite", [(2.74, 6.28), (3.17, 7.02), (4.39, 7.34), (4.56, 6.26)],
            9.69, 10.539, 'x', .074)
    b.disc("dove", (3.917, 6.679), .31, 10.47, 10.617, 'x', 8)
    cap = [(6.33, 3.92), (8.58, 3.92), (9.13, 4.72), (8.85, 6.58), (7.77, 7.935),
           (7.08, 7.935), (6.05, 6.64), (5.81, 4.79)]
    badge(b, cap, "sand", 7.585, 7.947)
    b.plate("shell", inset(cap, .208), 7.914, 8.032)
    b.plate("team", [(6.53, 4.33), (8.36, 4.33), (7.54, 6.81), (7.292, 6.81)], 7.995, 8.06)
    knuckle(b, (7.435, 4.86), 8.043, .22, 'z', "brass")
    for x in (6.51, 8.29):
        b.disc("flint", (x, 5.11), .131, 7.98, 8.077, n=6)
    for y in (4.47, 5.17, 5.87):
        b.plate("ink", [(y - .21, 5.535), (y + .18, 5.535), (y + .55, 6.667), (y + .19, 6.667)],
                10.59, 10.912 - .043 * (y - 4.0), 'x')


def missile_deck(b):
    mid = [(-10.59, 3.74), (-7.916, 1.69), (7.31, 1.69), (10.38, 3.453),
           (9.65, 4.776), (5.34, 5.24), (-6.83, 4.385), (-10.59, 4.16)]
    b.plate("iron", mid, -5.842, 5.842, 'x', .13)
    b.box("shade", -5.754, 5.754, -9.45, 4.512, 3.53, 4.601, .2, .674)
    b.box("graphite", -4.89, 4.89, -10.459, -7.058, 3.146, 5.45, .186, .411)
    badge(b, rect(-4.334, 4.334, -9.967, -7.572, .365), "gasket", 5.368, 5.53)
    for i in range(14):
        x = -3.84 + i * .585
        b.rod("dove", (x, -9.613, 5.567), (x, -7.87, 5.567), .136, n=5)
    b.box("band", -4.87, 4.87, 9.19, 10.355, 3.32, 4.644, .116, .183)
    b.plate("gasket", rect(-3.87, 3.87, 3.147, 4.227, .281), 10.14, 10.412, 'y')
    for j in range(3):
        z = 3.31 + j * .354
        b.rod("flint", (-3.421, 10.414, z), (3.42, 10.414, z), .089, n=5)
    # A low, inset forward cab with continuous blue-green glass.
    low = rect(-3.31, 3.31, 2.034, 9.772, .875)
    high = rect(-2.51, 2.51, 3.368, 7.132, .541)
    b.loft(["iron", "fog", "shell", "bone"],
           [plane(low, 4.367), plane(low, 5.312), plane(inset(low, .333), 5.743),
            plane(high, 7.874), plane(inset(high, .21), 8.038)], .113)
    with b.pose((0, 8.286, 6.823), rot=math.radians(-42.82), axis='X'):
        glass = [(-1.88, -1.406), (1.88, -1.406), (2.31, .931), (1.837, 1.308),
                 (-1.837, 1.308), (-2.31, .931)]
        badge(b, glass, "steel", -.174, .129)
        b.plate("gasket", inset(glass, .146), .12, .165)
        b.plate("optic", inset(glass, .242), .153, .196)
        b.plate("surf", [(-1.577, -.851), (1.577, -.851), (1.94, .64), (1.655, .821),
                         (-1.655, .821), (-1.94, .64)], .194, .221)
        b.box("ice", -1.549, 1.549, -.846, -.647, .204, .249)
        b.rod("flint", (-1.88, .445, .29), (.619, .18, .29), .052, n=6)
        b.rod("flint", (-1.91, .464, .275), (-2.04, .81, .269), .089, n=6)
    b.disc("iron", (-.14, 5.24), 1.398, 7.87, 8.185, n=16, bevel=.052)
    b.disc("limestone", (-.14, 5.24), 1.265, 8.16, 8.366, n=16, bevel=.067)
    b.box("enamel", -.50, .23, 4.196, 6.276, 8.314, 8.401, .026, .089)
    for s in (-1, 1):
        with b.pose(mirror=s):
            carrier_nacelle(b)
            b.box("flint", 3.416, 5.056, 1.31, 8.693, 4.42, 5.21, .134, .264)
            b.rod("cast", (3.43, 3.141, 5.31), (3.43, 8.37, 5.31), .239)
            b.rod("brass", (3.43, 5.05, 5.31), (3.43, 6.84, 5.31), .252)
            b.disc("iron", (3.327, 3.411), .915, -10.472, -10.662, 'y', 12)
            b.disc("flint", (3.327, 3.411), .731, -10.58, -10.765, 'y', 12)
            b.disc("black", (3.327, 3.411), .48, -10.647, -10.791, 'y', 10)
            b.box("iron", 3.78, 4.854, 8.902, 9.827, 4.147, 4.913, .105, .121)
            b.rod("bronze", (4.407, 9.49, 4.77), (4.407, 10.334, 5.058), .141)


def carrier_cluster(b):
    # A pair of cantilevered shells. The chamfered ends reveal the dark liner
    # and keep a stripe of sky visible between the two profiles.
    face = rect(-2.268, 2.268, -3.84, 3.84, .751)
    def section(y, d, trim=0):
        points = inset(face, d)
        return plane([(x, z + trim * max(0, -z / 3.84)) for x, z in points], y, 'y')
    b.loft(["iron", "flint", "indigo", "ink", "team"],
           [section(-11.47, .441, 2.63), section(-10.87, .154, 2.48),
            section(-7.02, .112, .83), section(-2.47, .138),
            section(-.537, .033), section(-.073, .288)])
    b.rim("ink", inset(face, .273), -.473, .026, .174, 'y')
    b.rim("team", inset(face, .17), -.65, .075, .16, 'y')
    b.plate("ink", inset(face, .42), -.21, -.039, 'y')
    for j in (-1, 0, 1):
        centre = (0, 2.15 * j)
        b.lathe(["team", "iron", "graphite", "gasket"], centre,
                [(-.284, 1.076), (.049, 1.059), (.123, .891), (.091, .764), (-.069, .673)], 'y', 12)
        b.disc("black", centre, .689, -.079, -.017, 'y', 14)
        b.lathe(["burnt", "oxide", "pulse"], centre,
                [(-.048, .497), (.072, .482), (.181, .387), (.254, .176)], 'y', 14)
        for x in (-1.434, 1.434):
            b.disc("dove", (x, j * 2.15), .191, -.112, .057, 'y', 6)
    # A full-width stripe follows the stepped roof and continues from
    # the shoulders across the top. The fascia stays visible at a distance.
    for a, end, mat in ((-10.83, -7.254, "bone"), (-7.16, -5.43, "team"), (-5.346, -1.32, "shell")):
        roof = [(-2.46, 1.84), (2.46, 1.84), (2.46, 3.284), (1.701, 4.043),
                (-1.701, 4.043), (-2.46, 3.284)]
        b.loft(["flint", mat, mat], [plane(inset(roof, .117), a, 'y'), plane(roof, a + .15, 'y'),
                                    plane(roof, end - .154, 'y'), plane(inset(roof, .098), end, 'y')], .054)
        if mat == "team":
            b.box("team", 1.948, 2.494, a + .053, end - .049, -1.97, 2.286, .073, .157)
        else:
            for i, z in enumerate((-1.535, .05)):
                bottom = z + (1.02 if i == 0 and a < -8 else 0)
                b.plate(mat, [(a + .091, bottom), (end - .097, z), (end - .094, z + 1.485),
                              (a + .089, z + 1.485)], 1.868, 2.41, 'x', .101)
            for x in (-1.24, 1.14):
                b.box("fog", x - .118, x + .118, a + .43, end - .43, 3.944, 4.16, .081)
            badge(b, rect(-.845, .794, a + .372, end - .374, .236), "ivory", 4.012, 4.092)
            for j in range(3):
                y = a + 1.18 + .374 * j
                b.box("shade", -.573, .572, y, y + .17, 4.098, 4.15, corner=.073)
    p = [(-5.72, .434), (-4.037, -1.283), (-2.034, -1.34), (-2.034, .13),
         (-3.816, 1.81), (-5.49, 1.83)]
    b.plate("gasket", p, 2.317, 2.501, 'x', .1)
    b.plate("dove", inset(p, .096), 2.477, 2.612, 'x', .047)
    b.plate("limestone", inset(p, .221), 2.59, 2.683, 'x', .054)
    for y, z in ((-4.93, .991), (-2.679, -.55)):
        knuckle(b, (y, z), 2.687, .272)
    b.plate("ink", [(-4.64, .273), (-3.38, -.404), (-2.96, .278), (-4.084, .94)], 2.67, 2.729, 'x')
    for j in range(3):
        y = -4.486 + .32 * j
        z = .596 - .18 * j
        b.rod("straw", (2.766, y, z - .249), (2.766, y + .294, z + .147), .065, n=5)
    b.plate("gasket", rect(-6.962, -5.672, -.47, .959, .11), 2.423, 2.57, 'x')
    b.disc("flint", (-6.356, .223), .471, 2.528, 2.667, 'x', 12)
    b.disc("brass", (-6.356, .223), .265, 2.612, 2.714, 'x', 8)
    b.box("team", -2.332, 2.364, -1.243, -.572, -2.965, 3.246, .102, .10)
    rear = rect(-1.783, 1.79, -1.57, 3.441, .672)
    b.plate("steel", rear, -11.12, -11.47, 'y', .078)
    b.plate("gasket", inset(rear, .191), -11.31, -11.547, 'y')
    for i in range(8):
        z = -1.028 + .532 * i
        b.rod("dove" if i % 2 else "flint", (-1.23, -11.613, z), (1.23, -11.613, z), .134, n=5)


def missile(tint):
    kit = Kit("MISSILE_TANK", FINISH, tint)
    b = kit.part("body")
    running_gear(kit, b, False)
    missile_deck(b)
    b.box("iron", -4.994, 4.813, -7.74, 2.183, 4.39, 5.707, .245, .677)
    b.box("gasket", -4.67, 4.48, -7.26, 1.94, 5.335, 5.93, .121, .55)
    b.plate("flint", [(-7.607, 5.083), (-6.22, 4.91), (2.17, 5.103), (1.142, 8.438),
                      (-5.49, 8.781)], -4.312, 4.121, 'x', .12)
    lean = math.radians(24.25)
    origin = (-.4, 3.01939, 10.19705)
    with b.pose(origin, rot=lean, axis='X'):
        b.box("graphite", -1.97, 1.97, -9.93, -1.167, -2.28, 1.828, .173, .37)
        b.box("band", -1.263, 1.263, -10.446, -.674, .62, 2.646, .12, .262)
        b.box("thin", -.677, .677, -10.114, -.959, 2.357, 3.04, .109, .19)
        b.box("aluminium", -.291, .291, -9.839, -1.94, 2.777, 3.18, .076, .101)
        for s in (-1, 1):
            with b.pose((s * 3.20, 0, 0), mirror=s):
                carrier_cluster(b)
    for s in (-1, 1):
        with b.pose(mirror=s):
            ctr = (-4.48, 6.734)
            b.lathe(["flint", "steel", "iron", "ink", "shade"], ctr,
                    [(3.97, 1.87), (4.363, 1.94), (5.66, 1.97), (5.944, 1.764), (6.012, 1.413),
                     (6.155, 1.125)], 'x', 16)
            b.disc("bronze", ctr, .738, 6.078, 6.254, 'x', 10)
            b.disc("gasket", ctr, .42, 6.201, 6.311, 'x', 8)
            b.rod("graphite", (5.037, 1.05, 5.26), (5.061, -2.746, 7.946), .405)
            b.rod("flint", (5.033, 1.095, 5.28), (5.059, -.722, 6.546), .491)
            b.rod("brass", (5.039, .456, 5.719), (5.089, -.08, 6.125), .497)
    kit.build()
    for i, x in enumerate((2.8, -3.6)):
        flash_pair(kit, "body", i, (x, origin[1], origin[2]), lean)
    return kit


def lip_clearance(part, bottom, limit):
    """Raise only the hidden skirt, keeping the articulation and the top silhouette."""
    floor = min(v.co.z for v in part.bm.verts)
    if floor < bottom < limit:
        for v in part.bm.verts:
            if v.co.z < limit:
                v.co.z = bottom + (v.co.z - floor) * (limit - bottom) / (limit - floor)


def atreides_sill(b):
    # A long ceramic saddle tapers away to the exposed belt at both ends.
    def span(y, width, z, shift=0):
        points = [(3.46 + shift, 7.081), (width - .36, 7.081), (width, 7.21),
                  (width - .60, z), (4.11 + shift, z), (3.46 + shift, 7.41)]
        return plane(points, y, 'y')
    b.box("graphite", 3.19, 7.82, -7.87, 6.72, 6.75, 7.34, .087, .246)
    for mat, y0, y1, w0, w1, h0, h1 in (
            ("ivory", -8.13, -6.94, 7.56, 8.29, 7.46, 7.77),
            ("enamel", -6.854, -5.42, 8.32, 8.58, 7.761, 7.85),
            ("chalk", -5.351, -1.08, 8.58, 8.62, 7.85, 7.861),
            ("ivory", -1.014, 3.717, 8.62, 8.41, 7.861, 7.805),
            ("enamel", 3.797, 5.566, 8.39, 8.123, 7.805, 7.74),
            ("shell", 5.652, 7.382, 8.11, 7.45, 7.74, 7.46)):
        b.loft(["flint", mat, mat], [span(y0, w0 - .049, h0 - .025, .134), span(y0 + .095, w0, h0),
                                    span(y1 - .095, w1, h1), span(y1, w1 - .05, h1 - .055, .13)], .036)
    b.plate("ink", [(7.47, 7.53), (9.057, 6.17), (9.254, 6.33), (7.66, 7.636)],
            -4.426, 3.58, 'y', .029)
    b.plate("straw", [(7.856, 7.385), (8.908, 6.46), (9.091, 6.502), (8.021, 7.48)],
            -3.58, -3.19, 'y')
    b.plate("straw", [(7.856, 7.385), (8.908, 6.46), (9.091, 6.502), (8.021, 7.48)],
            2.45, 2.85, 'y')
    b.box("flint", 5.857, 7.413, -4.911, -1.435, 7.693, 7.891, .041, .185)
    for i in range(7):
        y = -4.714 + i * .457
        b.box("gasket", 6.07, 7.221, y, y + .235, 7.87, 7.93)
    b.plate("fog", [(6.171, -.418), (7.286, -.418), (7.332, 1.917), (6.739, 3.231),
                    (6.167, 2.649)], 7.751, 7.897)
    b.plate("shell", [(6.29, -.247), (7.17, -.247), (7.215, 1.87), (6.718, 2.89),
                      (6.28, 2.57)], 7.843, 7.928)
    b.plate("bronze", [(6.43, .32), (6.992, .32), (6.732, 2.384)], 7.883, 7.944)
    for y, h in ((-6.64, 7.812), (4.841, 7.8)):
        b.box("ivory", 4.52, 5.36, y, y + .224, 7.719, h)
        b.box("straw", 5.53, 5.91, y, y + .224, 7.711, h)
    # Secondary edges pick up the first light on the outside of the forks.
    for y, direction in ((8.77, -1), (-10.72, 1)):
        z1 = 2.67 if direction < 0 else 2.752
        p = [(y, z1), (y + .59 * direction, z1 + .02),
             (y + 2.834 * direction, 5.41), (y + 2.29 * direction, 5.57)]
        b.plate("ink", p, 7.81, 8.325, 'x')
        b.plate("sand", inset(p, .117), 8.301, 8.361, 'x')
    for y in (-10.21, 8.69):
        knuckle(b, (y, 3.16), 8.345, .196, colour="tarnish")


def atreides_feathers(t):
    # The swept silhouette continues the narrow blue dorsal inlay.
    def path(d):
        return [(5.68 + d, 2.04, 9.43), (4.915 + d, 4.808, 9.67),
                (2.43 + d, 8.083, 9.66), (2.31 + d, 4.122, 12.21),
                (3.526 + d, 3.134, 12.316), (4.166 + d, 2.206, 12.33)]
    for s in (-1, 1):
        with t.pose(mirror=s):
            for i, (start, end) in enumerate(((.04, .38), (.439, .673), (.733, .977))):
                def points(off):
                    p = path(off)
                    a, b = Vector(p[0]), Vector(p[1])
                    c, d = Vector(p[5]), Vector(p[4])
                    u = a.lerp(b, start)
                    v = a.lerp(b, end)
                    return [u.lerp(c.lerp(d, start), .074), v.lerp(c.lerp(d, end), .076),
                            v.lerp(c.lerp(d, end), .78), u.lerp(c.lerp(d, start), .91)]
                t.loft("chalk" if i else "team", [points(.05), points(.345)], .036)
            feather = [(-5.83, 9.136), (-3.61, 8.27), (1.476, 8.34), (2.111, 8.789),
                       (-2.543, 8.96), (-4.365, 9.661)]
            t.plate("iron", feather, 4.398, 5.579, 'x', .041)
            t.plate("sand", inset(feather, .098), 5.376, 5.774, 'x', .036)
            t.plate("team", [(-4.84, 9.082), (-3.339, 8.637), (-.34, 8.536),
                            (-2.411, 8.852), (-4.457, 9.27)], 5.731, 5.797, 'x')
            # Shallow chevrons follow the changing slope of the nose.
            def tip(u, v, d):
                ll = Vector((4.98, 5.009, 9.73)).lerp(Vector((2.66, 8.304, 9.73)), u)
                hh = Vector((3.51, 3.124, 12.30)).lerp(Vector((2.38, 4.084, 12.30)), u)
                return ll.lerp(hh, v) + Vector((.59, .40, .73)) * d
            for i, mat in enumerate(("ink", "bronze", "enamel")):
                c = .167 + i * .193
                motif = [(c, .229), (c + .111, .239), (c + .195, .647), (c + .114, .739)]
                t.loft(mat, [[tip(u, v, d) for u, v in motif] for d in (-.127, .191)], .025)
            t.rod("bronze", (3.39, -5.966, 10.524), (4.694, -4.314, 10.343), .132)
            t.rod("nickel", (3.51, -5.97, 10.503), (4.187, -5.13, 10.487), .087)
            t.box("shell", 1.459, 2.028, 4.721, 7.575, 11.657, 12.239, .072, .186)
            t.box("band", 1.491, 2.042, 5.396, 6.124, 11.911, 12.268, .041, .122)
    t.plate("ink", [(-.82, 3.705), (.82, 3.705), (.82, 5.523), (0, 7.844), (-.82, 5.523)],
            lambda x, y: 12.59 - .057 * y, lambda x, y: 12.782 - .057 * y)
    t.plate("ivory", [(-.28, 3.84), (.28, 3.84), (0, 6.714)],
            lambda x, y: 12.75 - .057 * y, lambda x, y: 12.813 - .057 * y)


def atreides(tint):
    kit = Kit("ATREIDES_COMBAT_TANK", FINISH, tint)
    b = kit.part("body")
    with b.pose((.5, 0, 0)):
        for s in (-1, 1):
            with b.pose(mirror=s):
                v4.tread(b)
                v4.frame(b)
                atreides_sill(b)
        v4.body_core(b)
    v4.wheels(kit, .5)
    b.disc("iron", (0, 0), 3.42, 7.65, 7.956, n=20, bevel=.052)
    t = kit.part("turret", (0, 0, 7.8))
    detail = kit.part("barrel", (0, 8.3, 10.35), "turret")
    v4.housing_a(t)
    v4.crown_a(t, badge=insignia.eagle)
    v4.centreline_a(t, detail)
    atreides_feathers(t)
    lip_clearance(t, 7.987, 8.67)
    kit.build()
    return kit


def harkonnen_sill(b):
    # A heavier nose and pale bands around the two dark engine grilles.
    # Chamfered faces carry broad planes of colour at tactical zoom.
    def cap(p, a, end, outer, inner):
        rings = [plane(poly, lambda x, y: a(x, y) + z)
                 for poly, z in ((p, -.313), (p, .06), (inset(p, end), .314), (inset(p, end + .066), .369))]
        b.loft(["iron", outer, inner], rings)
    def front(x, y):
        return 7.13 - .386 * (y - 8.16)
    def back(x, y):
        return 7.32 + .409 * (y + 9.00)
    nose = [(4.16, 8.149), (8.69, 8.18), (9.282, 8.794), (9.067, 10.317),
            (8.224, 11.946), (5.061, 11.996), (4.013, 10.21)]
    cap(nose, front, .278, "dust", "ivory")
    for x in (4.791, 8.332):
        knuckle(b, (x, 9.223), front(x, 9.223) + .359, .216, 'z', "tarnish")
    for y in (6.846, -7.942):
        b.plate("ink", [(6.43, y - .363), (7.94, y - .363), (8.058, y - .072), (6.43, y - .072)],
                7.571, 7.634)
        b.plate("ivory", [(7.228, y + .091), (8.05, y + .091), (8.054, y + .212), (7.393, y + .212)],
                7.575, 7.637)
    tip = [(5.307, 10.94), (7.752, 10.94), (7.45, 11.33), (5.60, 11.33)]
    b.plate("ink", tip, lambda x, y: front(x, y) + .28, lambda x, y: front(x, y) + .414)
    for i in range(3):
        x = 5.612 + .653 * i
        p = [(x, 8.85), (x + .35, 8.85), (x + .672, 10.32), (x + .342, 10.32)]
        b.plate("flint", p, lambda x, y: front(x, y) + .24, lambda x, y: front(x, y) + .429)
        b.plate("graphite", inset(p, .066), lambda x, y: front(x, y) + .401,
                lambda x, y: front(x, y) + .451)
    rear = [(4.21, -13.096), (8.592, -13.096), (9.29, -12.02), (9.264, -9.296),
            (8.833, -8.824), (4.342, -8.824), (4.03, -9.23)]
    cap(rear, back, .296, "bone", "limestone")
    b.plate("iron", rect(4.79, 8.57, -12.44, -9.31, .362), lambda x, y: back(x, y) + .16,
            lambda x, y: back(x, y) + .41)
    b.plate("gasket", rect(4.96, 8.41, -12.28, -9.46, .261), lambda x, y: back(x, y) + .39,
            lambda x, y: back(x, y) + .44)
    for i in range(5):
        x = 5.36 + .632 * i
        b.rod("dove", (x, -12.047, back(x, -12.047) + .49),
              (x, -9.676, back(x, -9.676) + .49), .141, n=5)
    b.plate("team", [(-5.539, 2.834), (-4.948, 2.81), (-3.81, 5.678), (-4.422, 5.672)],
            10.197, 10.398, 'x')
    for y in (-7.943, 6.671):
        cheek = [(y - 1.736, 4.812), (y + 1.298, 4.812), (y + 1.91, 6.314),
                 (y + .91, 6.754), (y - 1.17, 6.732)]
        b.loft(["iron", "enamel", "band"], [plane(cheek, 8.528, 'x'), plane(cheek, 9.71, 'x'),
                                            plane(inset(cheek, .185), 10.341, 'x'),
                                            plane(inset(cheek, .326), 10.562, 'x')])
        knuckle(b, (y + .124, 5.715), 10.546, .426, colour="flint")
        b.plate("ivory", [(y - .987, 5.258), (y - .72, 5.258), (y - .445, 6.352),
                          (y - .736, 6.352)], 10.536, 10.587, 'x')
    # A flared outside rim and a low grab rail on the straight edge.
    b.plate("ivory", [(9.641, 5.92), (9.987, 6.061), (8.741, 7.386), (8.116, 7.387)],
            -6.259, 4.998, 'y', .047)
    rail(b, 9.491, -5.291, -2.626, 6.302, .631, .098)
    rail(b, 9.491, .54, 4.208, 6.302, .631, .098)
    for j in range(2):
        cap0 = [(-1.877, 2.67), (.65, 2.67), (1.836, 5.115), (-2.651, 5.115)]
        b.plate("flint" if not j else "limestone", inset(cap0, j * .127),
                10.252 + .084 * j, 10.349 + .081 * j, 'x')
    b.plate("ink", [(-1.611, 3.322), (.394, 3.322), (.712, 4.0), (-1.882, 4.0)], 10.398, 10.453, 'x')
    for i in range(3):
        y = -1.383 + i * .611
        b.box("straw" if i == 2 else "ivory", 10.442, 10.481, y, y + .301, 3.421, 3.924)


def harkonnen_cowl(t):
    # The low, faceted eye on the right stays exposed. Two ridges sweep
    # forward from the raised central enamel and leave the crest legible.
    for s in (-1, 1):
        with t.pose(mirror=s):
            def arc(y, x, z, w):
                return plane([(x - w, z - .63), (x + .856 * w, z - .67),
                              (x + w, z - .16), (x + w * .53, z + .196), (x - w * .788, z + .265)],
                             y, 'y')
            t.loft(["iron", "sand", "ivory", "ivory", "band", "ink"],
                   [arc(y, x, z, w) for y, x, z, w in ((-2.67, 3.771, 11.971, .39),
                    (-2.03, 3.773, 12.167, .78), (-.575, 3.45, 12.531, .663),
                    (1.14, 3.338, 12.42, .772), (3.52, 2.67, 12.089, .663),
                    (4.412, 2.27, 11.957, .606), (5.138, 1.97, 11.717, .344))])
            for i in range(3):
                y = -1.58 + .442 * i
                x = 3.73 - .092 * i
                z = 12.58 + .112 * i
                t.rod("iron", (x - .323, y, z), (x + .355, y + .14, z - .038), .063, n=5)
            t.plate("ink", [(-.676, 9.91), (1.578, 9.91), (.909, 10.858), (-.977, 10.873)],
                    lambda y, z: 5.26 - .17 * (z - 9.42) + .053,
                    lambda y, z: 5.26 - .17 * (z - 9.42) + .147, 'x')
            t.plate("chalk", [(-.427, 10.17), (.236, 10.17), (.79, 10.677), (.048, 10.678)],
                    lambda y, z: 5.26 - .17 * (z - 9.42) + .139,
                    lambda y, z: 5.26 - .17 * (z - 9.42) + .171, 'x')
            # Exposed, alternating warm fins at the shoulder blades.
            for j in range(4):
                z = 8.82 + .531 * j
                t.rod("burnt", (3.42, -6.03, z), (4.12, -4.23, z + .28), .223, n=6)
                t.rod("bronze", (3.718, -5.329, z + .116), (3.843, -4.94, z + .178), .245, n=6)
            # Raised steel rims follow the shoulders, with a warm key at the front.
            t.rod("bronze", (3.851, -.273, 12.591), (3.709, 1.21, 12.521), .088, n=6)
            t.rod("bronze", (3.72, 1.14, 12.532), (3.022, 3.392, 12.219), .086, n=6)
            t.rod("indigo", (3.243, .792, 12.743), (2.561, 3.491, 12.383), .113, n=6)
            # Two dark catches outside the painted horn.
            for y in (.572, 1.268):
                knuckle(t, (1.86, y), 13.094, .171, 'z', "dove")
    t.plate("flint", [(-7.176, 11.332), (-5.703, 11.769), (-4.948, 12.103),
                      (-5.075, 12.39), (-5.802, 12.306), (-7.214, 11.563)], -1.924, 1.924, 'x', .074)
    for x in (-1.516, -.898, -.28, .338, .956, 1.574):
        t.rod("nickel", (x, -6.914, 11.792), (x, -5.621, 12.434), .094, n=6)
    # A single asymmetrical blue-green window reads at a distance against either
    # warm or cool player paint. The illuminated lens wraps over the top.
    t.box("iron", 4.103, 6.202, 1.341, 4.042, 9.659, 10.604, .12, .227)
    t.plate("glass", rect(4.243, 6.141, 9.28, 10.434, .144), 4.01, 4.511, 'y', .043)
    t.plate("ice", rect(4.377, 6.019, 8.896, 10.112, .177), 4.473, 4.554, 'y')
    t.box("gasket", 4.21, 6.113, 1.445, 4.19, 10.241, 10.677, .049, .151)
    t.box("ice", 4.328, 5.937, 2.183, 4.106, 10.43, 10.736, .077, .287)
    t.box("surf", 4.391, 5.874, 1.627, 2.021, 10.54, 10.732, .069, .132)
    t.rod("brass", (6.123, 1.624, 10.611), (6.117, 3.79, 10.61), .073, n=6)


def ordos_sill(b):
    # Split, swept shoulders. A contrasting line returns under each trailing
    # edge so the side view doesn't become a single curve from end to end.
    def sweep(y, x, z, width, h):
        ctrl = [(-.72, -.12), (-.80, .27), (-.36, .86), (.28, 1),
                (.80, .67), (.95, .18), (.54, -.37), (-.23, -.42)]
        return plane([(x + width * u, z + h * v) for u, v in ctrl], y, 'y')
    # Fluid vanes run outboard of the tapering intake wells.
    for sign in (-1, 1):
        a = 1 if sign == 1 else 1.071
        def fin(i, side, z, w, h):
            return sweep(sign * i * a, side, z - .12 * (sign < 0), w, h)
        b.loft(["sand", "ivory", "ivory", "band", "ink", "limestone", "shell", "bone", "fog"],
               [fin(y, x, z, w, h) for y, x, z, w, h in (
                   (2.26, 9.37, 6.574, .317, .495), (3.77, 9.324, 6.328, .675, .968),
                   (5.16, 9.394, 6.13, .854, 1.054), (5.48, 9.391, 6.141, .90, 1.08),
                   (7.224, 9.262, 5.984, .954, 1.184), (7.553, 9.177, 5.966, .964, 1.161),
                   (8.816, 9.055, 5.877, 1.155, 1.236), (10.115, 8.749, 5.718, 1.016, 1.193),
                   (11.411, 8.129, 5.399, .76, .895), (12.437, 7.294, 5.291, .193, .419))])
        b.loft(["graphite", "shade", "bronze", "bronze"],
               [fin(y, x, z, w, h) for y, x, z, w, h in (
                   (4.39, 9.831, 5.66, .101, .152), (6.16, 9.772, 5.536, .352, .418),
                   (7.67, 9.613, 5.575, .37, .392), (9.74, 9.22, 5.62, .429, .338),
                   (11.32, 8.373, 5.21, .051, .133))])
        # A sharp return of the stripe at the outer edge marks the leading point.
        b.loft(["band", "ink", "bronze"], [fin(y, x, z, w, h) for y, x, z, w, h in (
            (7.439, 9.351, 6.752, .29, .208), (8.621, 9.328, 7.036, .239, .186),
            (9.892, 9.117, 6.804, .183, .183), (11.039, 8.518, 6.282, .064, .139))])
        # Pale leading fingers framing the open triangular grille.
        b.loft(["band", "shell", "chalk", "bone"],
               [fin(y, x, z, w, h) for y, x, z, w, h in (
                   (7.13, 4.86, 6.11, .33, .85), (7.672, 4.865, 6.207, .659, .971),
                   (9.04, 4.97, 6.021, 1.041, 1.04), (10.33, 5.249, 5.717, .933, .983),
                   (12.218, 6.297, 5.421, .249, .508))])
    side = [(-7.09, 4.063), (-5.984, 3.343), (-3.472, 2.92), (2.312, 2.891), (5.944, 3.653),
            (6.449, 4.046), (3.153, 3.473), (-3.474, 3.343)]
    b.plate("ink", side, 10.161, 10.571, 'x')
    for y, sign in ((-6.391, -1), (5.549, 1)):
        b.plate("limestone", [(y - .534 * sign, 3.74), (y + .327 * sign, 4.054),
                              (y + .793 * sign, 4.531), (y - .806 * sign, 4.94)],
                10.09, 10.598, 'x', .054)
        knuckle(b, (y - .056 * sign, 4.392), 10.587, .276, colour="bronze")


def ordos_visor(t):
    # The canopy is low at the brow, swept back into a raised trailing spine.
    # Fine seals and a polished rim follow the dome without intersecting the glass.
    def ribbon(start, end, f, height, paint, spacing=1.018):
        rings = []
        for i in range(15):
            a = math.radians(start + (end - start) * i / 14)
            def point(r, v):
                lat = math.radians(v)
                return (3.98 * r * math.sin(a) * math.cos(lat),
                        4.16 * r * math.cos(a) * math.cos(lat) + .36 - .74 * math.sin(lat),
                        9.34 + 4.94 * r * math.sin(lat))
            rings.append([point(.953, f), point(spacing, f), point(spacing, f + height),
                          point(.953, f + height)])
        t.loft(paint, rings)
    for s in (-1, 1):
        with t.pose(mirror=s):
            ribbon(4.37, 94, 13.41, 5.37, "iron")
            ribbon(5.96, 93, 14.54, 1.77, "bronze", 1.028)
            ribbon(53, 78, 20.25, 2.23, "surf")
            ribbon(81, 93, 20.25, 2.23, "aqua")
            # Fine bronze scales on the outside of the collar.
            for j in range(3):
                a = math.radians(53 + j * 5.55)
                line = [(radius * math.sin(a), radius * .942 * math.cos(a) - 1.03, z)
                        for radius, z in ((5.159, 10.553), (5.63, 10.481), (6.368, 10.031),
                                          (6.756, 9.432))]
                for p, q in zip(line, line[1:]):
                    t.rod("brass" if j == 1 else "ink", p, q, .079, n=6)
            # Pale crescent behind the canopy. Its inner gold line follows
            # the cutback toward the intake at the trailing edge.
            for j, mat in enumerate(("ink", "chalk", "bronze")):
                rings = []
                for i in range(10):
                    u = i / 9
                    theta = math.radians(104 + 56 * u)
                    width = .91 * math.sin(math.pi * (.96 * u + .027))
                    x = (5.147 - .47 * j) * math.sin(theta)
                    y = (5.02 - .47 * j) * math.cos(theta) - .65
                    z = 10.214 + .28 * j + .761 * u
                    rings.append([(x + dx * width, y + dy * width, z + dz * width)
                                  for dx, dy, dz in ((-.23, 0, -.532), (.57, 0, -.37),
                                                     (.348, 0, .319), (-.143, 0, .257))])
                t.loft(mat, rings)
            t.plate("ink", [(-5.84, 11.01), (-5.12, 10.63), (-3.81, 13.128),
                            (-4.246, 13.283), (-5.239, 12.62)], 1.55, 1.987, 'x', .074)
            for i in range(3):
                y = -5.168 + .412 * i
                z = 11.726 + .471 * i
                t.rod("bronze", (1.951, y - .107, z), (1.951, y + .181, z - .24), .091, n=6)
    insignia.serpent(t)
    for v in t.bm.verts:
        d = max(0, v.co.z - 10.60)
        v.co.z -= .127 * d
        v.co.y -= .107 * d


def combat_wide(house, tint):
    organic = house == "ORDOS"
    paints = dict(FINISH)
    if organic:
        paints["opal"] = ("01292e", .189, .169, "glass", .295, "6dfcff")
        # A satin finish on the large collar leaves headroom for the sun glint.
        paints["team"] = ("979797", .52, .115, "team")
        paints["enamel"] = ("808080", .48, .123, "team")
        paints["band"] = ("767676", .52, .113, "team")
    else:
        paints["shade"] = ("6d7069", .55, .27, "paint")
        paints["bone"] = ("e5d9bb", .43, .137, "paint")
        paints["fog"] = ("b0aea2", .46, .21, "paint")
        paints["enamel"] = ("c8c8c8", .46, .141, "team")
    kit = Kit(house + "_COMBAT_TANK", paints, tint)
    b = kit.part("body")
    for s in (-1, 1):
        with b.pose(mirror=s):
            v4.broad_treads(b, organic)
            if organic:
                v4.flank_o(b)
                ordos_sill(b)
            else:
                v4.flank_h(b)
                harkonnen_sill(b)
    v4.broad_frame(b, organic)
    v4.broad_wheels(kit, organic)
    # A fixed ring bridges the gap above the recessed deck, below the
    # sweeping lip. Only the hidden surfaces change around the old pivot.
    if organic:
        b.disc("iron", (0, 0), 3.654, 6.62, 7.029, n=20, bevel=.062)
        t = kit.part("turret", (0, 0, 6.60))
        detail = kit.part("barrel", (0, 3.80, 9.20), "turret")
        v4.crown_o(t)
        v4.canopy_o(t, crest_strip=False)
        v4.centreline_o(t, detail)
        ordos_visor(t)
        lip_clearance(t, 7.078, 8.49)
        end = (0, 16.30, 9.20)
    else:
        b.disc("iron", (0, 0), 3.622, 6.17, 6.907, n=20, bevel=.113)
        t = kit.part("turret", (0, 0, 6))
        detail = kit.part("barrel", (0, 5.80, 9.30), "turret")
        v4.turret_h(t, badge=insignia.lion if house == "EMPEROR" else insignia.bull)
        v4.centreline_h(t, detail)
        harkonnen_cowl(t)
        lip_clearance(t, 6.957, 8.413)
        end = (0, 14.20, 9.30)
    kit.build()
    kit.marker("fx_muzzle_0", end, "barrel")
    return kit


BUILDERS = {
    "ATREIDES": atreides,
    "HARKONNEN": lambda tint: combat_wide("HARKONNEN", tint),
    "ORDOS": lambda tint: combat_wide("ORDOS", tint),
    "EMPEROR": lambda tint: combat_wide("EMPEROR", tint),
    "SIEGE": siege,
    "MISSILE": missile,
}


# Keep each distant mesh just below the 7,500 triangle budget.
LOD_RATIOS = {
    "ATREIDES": .314,
    "HARKONNEN": .275,
    "EMPEROR": .274,
    "ORDOS": .273,
    "SIEGE": .293,
    "MISSILE": .322,
}


def design(house, brand=(.079, .19, .45, 1)):
    kit = BUILDERS[house](brand)
    kit.exposure = windwash
    return kit


def preview(house, brand):
    return design((*v4.HOUSES, "SIEGE", "MISSILE", "EMPEROR")[house], brand).root


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vehicle", type=str.upper, choices=BUILDERS, required=True)
    parser.add_argument("--out", type=Path, required=True, help="staging pack root")
    parser.add_argument("--work", type=Path, help="keep the atlas images under this directory")
    parser.add_argument("--bake-size", type=int, default=1536)
    parser.add_argument("--samples", type=int, default=64)
    parser.add_argument("--lod", type=float, help="override the simplified mesh ratio")
    args = parser.parse_args(argv)
    if args.lod is None:
        args.lod = LOD_RATIOS[args.vehicle]
    if not 0 < args.lod < 1 or args.bake_size < 256 or args.samples < 1:
        parser.error("Use a positive sample count, atlas size >= 256 and a LOD ratio between 0 and 1.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = design(args.vehicle)
    work = (args.work or Path(bpy.app.tempdir)) / kit.key
    export(kit, args.out / "models/unit", work, args.bake_size, args.samples, args.lod, dust=1.16)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
