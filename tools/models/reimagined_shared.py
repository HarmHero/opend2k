"""Alternate Reimagined 3D art for the Siege Tank and Missile Tank.

The generator uses the established model-pixel coordinates and animation
rigs. Only the two shared vehicle keys are exported here.
"""
import argparse
import math
from pathlib import Path
import sys

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from reimagined_industrial import Kit, export, rect, inset, plane, _field  # noqa: E402
from reimagined_tracked import FINISH, SADDLE_TILT, flash_pair, running_gear  # noqa: E402


# Oxidised steel, chalking paint, woven covers and laminated glass.
PAINTS = {
    **FINISH,
    "oat": ("d6cebd", .56, .12, "paint"),
    "canvas": ("6b6458", .84, .015, "paint"),
    "slip": ("766d5d", .69, .14, "paint"),
    "clay": ("bfb4a1", .58, .13, "paint"),
    "haze": ("c6c1b2", .52, .17, "paint"),
    "salt": ("e9e3ce", .54, .12, "paint"),
    "flake": ("e8dfc7", .59, .08, "paint"),
    "primer": ("a36442", .65, .25, "paint"),
    "ring": ("cba477", .40, .52, "steel"),
    "umber": ("924929", .54, .27, "paint"),
    "nickel": ("979791", .41, .67, "steel"),
    "tension": ("645f56", .43, .56, "steel"),
    "sill": ("535350", .57, .31, "steel"),
    "steel": ("716f68", .44, .60, "steel"),
    "shield": ("98988d", .56, .22, "paint"),
    "soft": ("323330", .76, .07, "rubber"),
    "lamp": ("efd7a7", .25, .16, "glass", .68),
    "tail": ("a8311c", .39, .24, "glass", .57),
    "lens": ("234653", .19, .45, "glass", .074, "698e93"),
    "foil": ("91a4a7", .26, .47, "glass"),
    "worn": ("e1ded4", .49, .11, "team"),
    "wash": ("dfdcd0", .48, .10, "team"),
    "squad": ("c7c5bd", .52, .14, "team"),
    "id": ("d3ac67", .62, .10, "paint"),
}


def wear(pos, n, occ, edge, solid, team, lattice, cols, rough, metallic):
    """Sun and dust on the deck. Abrasion and dark runoff low on the sides."""
    import numpy as np

    def clamp(v):
        return np.clip(v, 0, 1)

    def mix(to, amount):
        cols[:] += (np.asarray(to, dtype=np.float32) - cols) * amount[..., None]

    z = pos[..., 2] * 32
    plane_up = clamp((n[..., 2] - .12) * 1.24)
    heel = clamp((6.3 - z) / 5.2)
    flank = clamp(abs(n[..., 0]) + .41 * abs(n[..., 1]))
    broad = _field(lattice, pos, (.145, .085, .19), 13)
    stone = _field(lattice, pos, .029, 42)
    grit = _field(lattice, pos, .0057, 37)
    iron = _field(lattice, pos, (.0041, .085, .0043), 21)
    vertical = _field(lattice, pos, (.009, .015, .116), 24)
    catch = clamp(1 - occ)
    wind = clamp(.54 + .46 * n[..., 1] + .23 * n[..., 0])
    weathered = (.97 - .47 * team) * solid
    film = clamp(.54 + broad * .28 + stone * .31 + grit * .27)
    build_up = (.62 * heel + .46 * catch + .35 * plane_up + .14 * wind) * film * weathered
    streak = clamp((vertical + stone * .21 + .12 * grit - .19) * 1.7)
    scratch = clamp((iron * .76 + grit * .41 + .27 * stone - .46) * 3.4)
    corner = clamp(edge * .84 + .33 * stone + .33 * grit + .5 * scratch - .32) * solid
    # Block temperature varies with exposure. Keep shadowed steel cool.
    cols *= (1 - .30 * flank * streak * weathered - .09 * catch * solid)[..., None]
    mix((.68, .555, .398), .58 * build_up)
    # Sun-bleached upper panels must still separate from the ground at game zoom.
    exposed = (.21 + .79 * plane_up) * occ * clamp((z - 4.2) / 4.1)
    mix((.86, .827, .751), clamp(.086 + .079 * stone + .15 * broad) * exposed * weathered)
    mix((.295, .257, .224), corner * .82)
    rubbed = clamp(corner * 1.14 + scratch * .57 - .28) * clamp(edge + .34)
    mix((.63, .63, .605), rubbed)
    # Muted markings. The house shader multiplies this coverage by the player colour.
    team *= clamp(.815 + .119 * film - .358 * corner - .19 * catch)
    rough += .148 * build_up - .18 * rubbed + .035 * stone
    metallic += .42 * rubbed - .11 * build_up
    return .083 * build_up - .11 * corner - .069 * scratch * solid


def staple(p, at, span, r=.058, height=.28, rotation=0):
    """Bent grab rail with returns into the deck."""
    with p.pose(at, rot=rotation):
        path = [(-span * .5, 0, -.044), (-span * .44, 0, height), (span * .44, 0, height), (span * .5, 0, -.044)]
        for a, b in zip(path, path[1:]):
            p.rod("steel", a, b, r, n=6)


def louvres(p, centre, width, length, count, colour="tension", border="sill", horizontal=True):
    """A recessed heat grille with angled vanes and an interrupted centre strip."""
    x = width / 2
    y = length / 2
    with p.pose(centre, rot=0 if horizontal else math.pi * .5):
        p.box(border, -x, x, -y, y, -.12, .047, corner=.14)
        p.box("gasket", -x + .083, x - .083, -y + .085, y - .085, -.05, .065, corner=.064)
        step = (length - .21) / count
        for i in range(count):
            u = -y + .125 + step * i
            p.plate(colour, [(u, .046), (u + step * .14, .046), (u + step * .60, .17),
                             (u + step * .39, .17)], -x + .13, x - .13, "x")
        if width > 2.4:
            p.box(border, -.064, .064, -y + .05, y - .05, .05, .175)


def running_lights(b, long):
    """Recessed lamp windows in the pack's existing night light positions."""
    x, y, z = (7.40, 11.55, 5.95) if long else (7.70, 9.93, 5.90)
    with b.pose((x, y, z)):
        b.box("sill", -1.11, 1.12, -.77, -.088, -.466, .45, .082, .18)
        b.plate("gasket", rect(-.89, .91, -.33, .274, .134), -.122, -.008, "y")
        b.plate("lamp", rect(-.51, .51, -.18, .14, .073), -.06, .016, "y")
        b.box("iron", -.044, .044, -.053, .041, -.213, .214)
        b.box("lens", .57, .79, -.054, .019, -.17, .143)
        b.plate("oat", [(-.98, .316), (.184, .301), (.173, .402), (-.836, .595)],
                -1.143, 1.13, "x", .027)
    x, y, z = (3.60, -10.45, 6.70) if long else (9.90, -10.459, 3.45)
    with b.pose((x, y, z)):
        b.box("iron", -.67, .67, .05, .47, -.39, .38, .052, .08)
        b.plate("soft", rect(-.57, .57, -.276, .266, .071), -.014, .12, "y")
        b.box("tail", -.404, .386, -.026, .085, -.122, .122)
        b.box("steel", -.62, .62, -.08, .11, .248, .326)


def siltscreen(b, long):
    """Overlapping flexible panels and short metal caps above the moving belt."""
    x = 9.66 if long else 10.49
    start, stop, count = (-9.99, 9.42, 4) if long else (-7.15, 6.78, 3)
    pitch = (stop - start) / count
    for i in range(count):
        a, c = start + i * pitch, start + (i + 1) * pitch
        drop = (2.78, 2.92, 3.13, 2.84)[i] + .1 * (not long)
        outline = [(a - .09, 5.24), (a + .12, drop + .63), (a + .43, drop + .04), (c - .37, drop),
                   (c - .026, drop + .26), (c + .11, 5.58)]
        xx = x + .036 * i
        b.plate("soft", [(y - .18, z + .14) for y, z in outline], xx - .26, xx - .081, "x")
        b.plate("slip" if i % 3 == 2 else "shield", outline, xx - .09, xx + .046, "x", .037)
        b.plate("clay", [(a - .16, 5.18), (a + .08, 4.59), (c - .07, 4.64), (c + .182, 5.47)],
                xx - .33, xx + .121, "x")
        for u in (a + .27, c - .28):
            b.disc("tension", (u, 4.92), .101, xx + .066, xx + .169, "x", 6)
        b.plate("sill", [(a + .56, drop + .14), (c - .36, drop + .12), (c - .34, drop + .19),
                         (a + .4, drop + .226)], xx + .024, xx + .075, "x")


def field_roll(p, at, length, radius, rotation=0):
    """Folds in a lashed canvas roll, cinched down at the two buckles."""
    k = radius
    sections = []
    cuts = [
        (-.5, .76), (-.47, 1.01), (-.376, .963), (-.326, .87), (-.278, .879),
        (-.23, .991), (-.096, 1.015), (.063, .974), (.226, 1.036), (.273, .912),
        (.329, .882), (.371, 1.034), (.472, .966), (.498, .814),
    ]
    n = 12
    with p.pose(at, rot=rotation):
        for u, scale in cuts:
            row = []
            for j in range(n):
                theta = math.tau * j / n
                f = 1 + .051 * math.cos(5 * theta + 6 * u) + .043 * math.sin(14 * u + theta)
                d = k * f * scale
                row.append((u * length, 1.10 * d * math.sin(theta), .88 * d * math.cos(theta)))
            sections.append(row)
        p.loft(["slip", "canvas", "canvas", "sill", "canvas", "canvas", "canvas",
                "canvas", "canvas", "sill", "canvas", "canvas", "slip"], sections)
        for s in (-1, 1):
            with p.pose(mirror=s):
                p.lathe(["tension", "iron", "canvas", "slip"], (0, 0), [
                    (.485 * length, .505 * k), (.508 * length, .538 * k),
                    (.513 * length, .379 * k), (.497 * length, .34 * k),
                    (.502 * length, .19 * k)], "x", n)
                p.box("steel", .258 * length, .339 * length, -.32 * k, .29 * k, .694 * k, .859 * k, .029)
                p.box("sill", .275 * length, .325 * length, -.17 * k, .17 * k, .828 * k, .88 * k)
        p.rod("slip", (-.239 * length, -.869 * k, .567 * k), (.22 * length, -.836 * k, .548 * k),
              .089 * k, n=5)


def id_marks(p, at, size, material="salt", first="3"):
    """Tiny paired stencil numerals on a patch of flat paint."""
    def stroke(points):
        p.plate(material, [(u * size, v * size) for u, v in points], -.069, .017)
    with p.pose(at, rot=math.pi):
        if first == "3":
            stroke([(-.744, .49), (-.254, .49), (-.124, .361), (-.124, .136),
                    (-.243, .024), (-.515, .024), (-.515, .132), (-.31, .178),
                    (-.31, .321), (-.744, .321)])
            stroke([(-.515, -.022), (-.237, -.022), (-.124, -.13), (-.124, -.363),
                    (-.253, -.49), (-.758, -.49), (-.758, -.316), (-.307, -.316),
                    (-.307, -.159), (-.515, -.129)])
        else:
            for s in (-1, 1):
                with p.pose((-.436 * size, 0, 0), mirror=s):
                    stroke([(.046, .491), (.211, .491), (.345, .33), (.345, -.33),
                            (.211, -.491), (.046, -.491), (.046, -.324), (.154, -.324),
                            (.154, .324), (.046, .324)])
        stroke([(.136, .491), (.781, .491), (.781, .337), (.626, .044), (.423, .044),
                (.572, .316), (.136, .316)])
        stroke([(.385, -.029), (.587, -.029), (.346, -.495), (.133, -.495)])


def siege_flank(b):
    # A thin tapered mudguard wraps over the track ends. Deep seams are confined to joints.
    f = [(-12.39, 5.19), (-10.86, 5.63), (9.94, 5.63), (11.57, 5.21),
         (11.49, 5.64), (9.42, 6.42), (-10.78, 6.38), (-12.37, 5.74)]
    b.plate("iron", f, 5.39, 9.77, "x", .061)
    b.plate("clay", [(-12.61, 5.47), (-10.98, 6.41), (9.66, 6.4), (11.58, 5.69),
                     (11.47, 6.04), (9.65, 6.59), (-10.9, 6.64), (-12.53, 5.96)],
            5.31, 9.86, "x", .054)
    b.plate("haze", [(-10.96, 4.93), (-6.22, 4.83), (8.53, 4.96), (10.91, 5.26),
                     (10.52, 5.7), (9.05, 6.08), (-10.83, 6.08)], 9.34, 9.74, "x", .055)
    siltscreen(b, True)
    b.plate("sill", [(9.36, 5.14), (11.74, 4.77), (12.36, 5.39), (10.76, 5.85)],
            5.71, 9.53, "x", .038)
    with b.pose((0, 0, -.09)):
        b.plate("slip", [(9.55, 6.433), (11.41, 5.93), (11.52, 6.27), (10.15, 6.79)],
                5.57, 9.54, "x", .058)
    # A long run of interlocked sections, a reverse slope and a cooler at the rear.
    b.loft(["haze", "oat"], [
        plane(rect(5.05, 9.36, -7.19, 9.88, .43), 6.16),
        plane(rect(5.16, 9.25, -6.94, 9.15, .55), 6.88),
        plane(rect(5.39, 8.53, -6.62, 8.58, .48), 7.35),
    ], .068)
    b.plate("clay", [(4.12, 6.60), (9.54, 6.27), (9.66, 6.61), (6.09, 7.49),
                     (4.39, 7.44)], 5.12, 9.13, "x", .043)
    b.plate("wash", [(6.33, 6.75), (8.32, 6.33), (8.51, 6.976), (6.68, 7.43)],
            5.05, 9.21, "x", .04)
    b.plate("flake", [(6.07, 6.73), (6.32, 6.68), (6.53, 7.469), (6.31, 7.54)],
            5.063, 9.19, "x")
    for j in range(3):
        y = -6.45 + j * 3.64
        b.box("tension", 5.51, 8.47, y, y + 3.51, 7.22, 7.407, corner=.39)
        b.box("haze" if j == 1 else "oat", 5.56, 8.42, y + .064, y + 3.463, 7.32, 7.49, .04, .341)
        b.box("steel", 8.19, 8.67, y + .73, y + 1.48, 7.28, 7.557)
        b.rod("nickel", (8.42, y + .56, 7.531), (8.42, y + 1.62, 7.531), .084, n=6)
        b.box("sill", 6.242, 7.212, y + .417, y + .813, 7.342, 7.513, corner=.08)
        b.rod("nickel", (6.309, y + .602, 7.51), (7.179, y + .602, 7.51), .051, n=6)
    b.box("clay", 5.01, 9.32, -11.12, -6.91, 6.15, 7.03, .107, .47)
    b.box("squad", 5.14, 9.21, -11.36, -10.21, 6.14, 7.09, .069, .172)
    louvres(b, (7.14, -8.67, 7.036), 3.38, 2.71, 7)
    staple(b, (7.02, 4.06, 7.43), 1.59)
    for y in (-10.43, -5.62, 1.56, 8.31):
        b.box("steel", 9.49, 9.94, y, y + .67, 5.58, 6.49, .024)
        b.disc("nickel", (y + .335, 6.111), .111, 9.89, 10.02, "x", 6)
    running_lights(b, True)
    for y in (-8.314, -1.443, 5.303):
        b.rod("sill", (9.579, y, 5.411), (9.966, y, 5.09), .061, n=6)
        b.rod("steel", (9.959, y - .064, 5.091), (9.979, y + 2.031, 5.088), .065, n=6)
        b.rod("sill", (9.579, y + 1.99, 5.411), (9.975, y + 1.991, 5.091), .061, n=6)
    with b.pose((7.391, 9.268, 6.904), rot=math.radians(-16), axis="X"):
        b.box("sill", -1.309, 1.325, -.341, 1.246, -.396, .025, corner=.178)
        for x in (-.993, .993):
            b.disc("steel", (x, .852), .136, -.013, .081, n=6)
            b.box("nickel", x - .132, x + .132, -.388, .117, -.099, .121)
        b.box("tension", -.611, .611, .167, .338, -.028, .077)
        b.box("haze", -.88, .872, .454, 1.102, -.116, .063, corner=.083)
    for x in (6.384, 8.41):
        b.rod("sill", (x, 11.63, 5.569), (x, 11.84, 6.48), .058, n=6)
    b.rod("sill", (6.359, 11.838, 6.475), (8.42, 11.838, 6.475), .059, n=6)


def siege_lower(b):
    # Planes above and below the recessed centre deck break up the frontal mass.
    b.plate("sill", [(-10.76, 3.37), (-7.913, 1.42), (7.17, 1.42), (10.93, 3.22),
                     (10.91, 4.28), (7.14, 6.01), (-10.7, 6.612)], -5.82, 5.82, "x", .151)
    b.plate("clay", [(-10.43, 4.63), (10.91, 3.79), (11.12, 4.38), (8.146, 6.192),
                     (4.79, 7.254), (-9.89, 7.134)], -5.61, 5.61, "x", .106)
    b.plate("oat", [(4.64, 6.97), (10.91, 4.17), (11.01, 4.66), (8.08, 6.26),
                    (4.74, 7.37)], -5.17, 5.17, "x", .066)
    b.plate("sill", [(9.15, 4.18), (10.85, 3.02), (11.16, 3.45), (11.14, 4.37)],
            -4.97, 4.97, "x", .069)
    b.plate("squad", [(8.41, 5.96), (10.21, 5.08), (10.27, 5.19), (8.5, 6.13)],
            -4.98, 4.98, "x")
    with b.pose((0, 9.365, 5.693), rot=math.radians(-28), axis="X"):
        id_marks(b, (-2.997, .14, .024), 1.173)
        for x in (2.34, 2.827, 3.312):
            b.box("salt", x, x + .219, .017, .534, -.088, .038)
    b.plate("salt", [(9.90, 5.19), (10.05, 5.12), (10.17, 5.27), (10.01, 5.35)],
            -4.95, 4.95, "x")
    with b.pose((0, 6.73, 6.756), rot=math.radians(-18), axis="X"):
        b.box("sill", -4.65, 4.57, -1.6, 1.47, -.533, .105, .062, .37)
        b.box("haze", -4.54, 4.41, -1.55, 1.37, -.11, .164, .042, .34)
        louvres(b, (-2.67, -.017, .179), 3.23, 2.15, 5)
        b.plate("sill", [(-1.152, -.11), (1.121, -.251), (.99, .28), (.41, .631),
                         (-.91, .625)], -.18, 3.89, "x", .054)
        b.box("lens", .057, 3.72, .67, 1.101, .19, .477, .028, .072)
        b.plate("oat", [(-1.2, .38), (.83, .428), (1.14, .609), (.59, .692),
                        (-1.18, .681)], -.34, 3.99, "x", .049)
        b.box("nickel", 1.946, 2.046, .82, 1.126, .225, .547)
        b.box("foil", 2.343, 3.001, .878, 1.141, .324, .436)
    for s in (-1, 1):
        with b.pose(mirror=s):
            siege_flank(b)
            b.box("sill", 2.46, 3.53, 10.24, 11.32, 3.21, 4.65, .105)
            b.rod("tension", (2.99, 11.12, 4.03), (2.992, 11.91, 3.24), .185, n=6)
            b.rod("steel", (2.476, 11.88, 3.133), (3.77, 11.88, 3.133), .203, n=8)
            b.box("iron", 3.049, 5.19, -10.26, -6.93, 5.28, 7.051, .059, .345)
    b.box("sill", -5.33, 5.33, -10.36, -4.35, 5.91, 7.201, .08, .42)
    louvres(b, (-2.45, -7.56, 7.217), 4.25, 4.94, 10, "steel")
    louvres(b, (2.45, -7.56, 7.217), 4.23, 4.94, 10, "steel")
    b.box("iron", -2.63, 2.63, -10.97, -9.93, 3.45, 6.73, .069, .38)
    for j in range(5):
        h = 3.805 + .53 * j
        b.plate("tension", [(-11.249, h), (-10.75, h - .215), (-10.68, h), (-11.216, h + .161)],
                -2.441, 2.449, "x")
    # A raked spine carries the weight back to the arches. Only the small
    # bearing above its nose rotates, leaving the forward deck open.
    b.loft(["sill", "steel", "haze", "shield", "sill"], [
        plane(rect(-3.43, 3.43, -7.52, 1.15, .81), 6.78),
        plane(rect(-3.54, 3.54, -7.42, 1.274, .93), 7.61),
        plane(rect(-3.033, 3.033, -6.841, .798, .814), 8.53),
        plane(rect(-2.898, 2.898, -5.343, 1.094, .794), 10.384),
        plane(rect(-2.65, 2.65, -4.463, 1.92, .903), 11.314),
    ], .102)
    b.lathe(["tension", "nickel", "iron"], (0, 0),
            [(10.63, 2.49), (11.143, 2.863), (11.404, 2.788), (11.58, 2.71)], n=20)
    b.plate("iron", [(.641, 7.522), (1.338, 7.32), (1.279, 9.91), (1.78, 10.613),
                     (.911, 10.523)], -1.948, 1.948, "x", .074)
    with b.pose((0, 1.267, 8.979), rot=-math.pi / 2, axis="X"):
        louvres(b, (0, 0, 0), 3.51, 2.141, 5, "steel")
    b.box("tension", -2.166, 2.166, 1.369, 4.397, 7.018, 7.32, .043, .291)
    b.box("clay", -1.997, 1.997, 1.485, 4.27, 7.267, 7.451, .037, .232)
    for x in (-1.31, 1.31):
        staple(b, (x, 3.65, 7.42), .971, .061, .197)
    for i in range(3):
        b.box("steel", -.741, .741, 1.976 + .351 * i, 2.106 + .351 * i, 7.4, 7.509)
    for s in (-1, 1):
        with b.pose(mirror=s):
            siege_arch(b, s)


def siege_arch(b, side):
    # Recessed fluting and stepped ribs catch a line of sunlight along each arch.
    def arc(radius, angle):
        a = math.radians(angle)
        return (-5.85 + radius * math.sin(a), 8.29 + radius * math.cos(a))

    def band(x, radius):
        return [(x, y, z) for y, z in [(-9.96, 7.09), *(arc(radius, a) for a in range(-90, 91, 15)),
                                      (-1.88, 7.09)]]

    b.box("sill", 2.58, 6.63, -10.32, -1.67, 6.95, 8.24, .12, .48)
    b.loft(["sill", "steel", "tension", "sill", "tension"],
           [band(x, r) for x, r in [(2.69, 3.82), (3.03, 4.09), (3.39, 4.129),
                                   (6.34, 4.129), (6.62, 3.89), (6.82, 3.63)]])
    for j in range(7):
        a = -87.5 + j * 25
        angles = [a + v for v in (2.07, 8, 17, 22.93)]
        def ribs(x, r):
            yz = [arc(r, a0) for a0 in angles] + [arc(4.09, a0) for a0 in reversed(angles)]
            return [(x, y, z) for y, z in yz]

        paint = "wash" if j == 2 else ("clay" if j in (0, 6) else "oat")
        b.loft(["shield", paint, paint, "clay"],
               [ribs(x, r) for x, r in [(2.85, 4.10), (3.02, 4.32), (3.37, 4.48),
                                        (6.34, 4.48), (6.71, 4.03)]])
    # Recessed side doors set inside the arch, with asymmetric intakes.
    door = [(-8.89, 7.65), (-8.72, 9.91), (-7.81, 11.03), (-6.46, 11.76),
            (-4.65, 11.57), (-3.421, 10.77), (-2.62, 9.19), (-2.634, 7.82)]
    b.plate("tension", door, 6.37, 6.984, "x", .093)
    b.plate("clay", [(-8.632, 7.61), (-8.592, 9.552), (-7.68, 10.93), (-6.29, 11.469),
                     (-5.06, 11.31), (-3.633, 10.436), (-3.06, 9.181), (-3.062, 7.61)],
            6.936, 7.29, "x", .072)
    b.plate("steel", [(-8.912, 7.303), (-8.691, 8.847), (-7.66, 9.319),
                      (-5.644, 9.34), (-2.201, 7.773), (-2.118, 7.307)], 6.88, 7.59, "x", .094)
    b.plate("oat", [(-8.737, 7.353), (-8.433, 8.764), (-7.632, 9.093),
                    (-5.779, 9.117), (-2.49, 7.644), (-2.41, 7.322)], 7.34, 7.77, "x", .079)
    b.plate("iron", [(-7.835, 9.587), (-7.43, 10.674), (-6.32, 11.137),
                     (-5.179, 10.972), (-4.118, 10.31), (-3.828, 9.617)], 7.171, 7.371, "x")
    for j in range(5):
        y = -7.546 + .622 * j
        z = (10.286, 10.749, 10.948, 10.85, 10.515)[j]
        b.plate("nickel", [(y, 9.593), (y + .229, 9.593), (y + .617, z),
                           (y + .42, z)], 7.312, 7.532, "x")
    for y in (-7.79, -6.24, -4.69):
        b.disc("tension", (y, 8.017), .158, 7.64, 7.896, "x", 6)
    b.plate("sill", [(-1.73, 7.24), (-2.42, 9.072), (-2.02, 10.47),
                     (-1.02, 11.068), (1.627, 7.289)], 2.71, 4.66, "x", .087)
    b.plate("clay", [(-1.23, 8.81), (-2.26, 9.622), (-2.099, 10.79),
                     (-1.11, 11.387), (1.756, 7.31), (.82, 7.326)], 2.946, 4.803, "x", .077)
    b.plate("squad", [(-.913, 10.32), (-.14, 9.155), (.546, 9.373),
                      (-.339, 10.426)], 3.282, 4.837, "x", .038)
    with b.pose((4.77, -10.19, 8.09), rot=math.pi / 2, axis="X"):
        louvres(b, (0, 0, 0), 3.166, 1.46, 4, "steel")
    b.plate("oat", [(-2.51, 8.52), (-1.39, 7.16), (1.19, 7.32), (-.18, 8.58),
                    (-2.569, 9.23)], 3.68, 6.28, "x", .081)
    with b.pose((4.87, -.28, 8.58), rot=math.radians(-18), axis="X"):
        b.box("wash", -1.07, 1.07, -1.0, .811, -.38, .08, .049, .191)
        staple(b, (0, .109, .049), 1.41)
    b.rod("steel", (6.35, -1.11, 7.49), (6.82, -1.107, 8.23), .083, n=6)
    b.rod("tension", (6.81, -1.124, 8.21), (6.82, -2.539, 8.54), .081, n=6)
    b.rod("steel", (6.81, -2.519, 8.54), (6.28, -2.921, 8.59), .083, n=6)
    if side == 1:
        with b.pose((4.86, -.4, 8.63), rot=math.radians(-18), axis="X"):
            for i in range(3):
                y = -.816 + i * .226
                b.box("salt", .581, .889, y, y + .109, .02, .089)


def siege_crown(t):
    # A narrow, swept shell. The rear colour band is visible from every
    # angle, and a slot separates the tail from the hull when seen side on.
    t.lathe(["steel", "tension", "nickel", "sill"], (0, 0),
            [(11.592, 2.66), (11.873, 2.687), (12.437, 2.566), (12.863, 2.832),
             (13.58, 2.827)], n=20)
    t.plate("tension", [(-11.474, 14.33), (-8.74, 13.43), (-3.27, 13.12),
                        (-1.68, 11.85), (1.66, 11.85), (2.788, 13.56),
                        (1.2, 15.26), (-11.489, 14.924)], -1.834, 1.834, "x", .129)
    t.plate("sill", [(-10.12, 14.08), (-5.67, 13.26), (-1.13, 14.22), (.31, 16.49),
                     (-9.73, 16.84), (-10.12, 16.28)], -1.64, 1.64, "x", .131)
    t.loft(["tension", "clay", "haze", "oat"], [
        plane(rect(-2.39, 2.39, -7.46, 1.09, .672), 13.29),
        plane(rect(-2.91, 2.91, -7.33, 1.47, .713), 13.94),
        plane(rect(-2.94, 2.94, -7.164, 1.78, .72), 16.49),
        plane(rect(-2.78, 2.78, -6.68, 1.42, .61), 17.76),
        plane(rect(-2.327, 2.327, -6.14, .992, .61), 18.179),
    ], .077)
    # Taper the projecting tail into a dark horizontal grille. The two
    # long bands of worn steel underneath keep it readable edge-on.
    t.loft(["steel", "tension", "shield", "tension", "iron"], [
        plane(rect(-1.61, 1.61, 14.19, 16.103, .312), -15.576, "y"),
        plane(rect(-1.82, 1.82, 14.093, 16.392, .328), -15.337, "y"),
        plane(rect(-1.818, 1.818, 13.933, 16.188, .29), -14.234, "y"),
        plane(rect(-1.88, 1.88, 13.823, 16.29, .241), -12.337, "y"),
        plane(rect(-2.146, 2.146, 13.737, 16.642, .331), -11.793, "y"),
        plane(rect(-2.163, 2.163, 13.73, 16.684, .342), -9.163, "y"),
    ], .073)
    with t.pose((0, -15.58, 15.178), rot=math.pi / 2, axis="X"):
        louvres(t, (0, 0, 0), 2.64, 1.39, 3, "nickel")
    t.box("clay", -1.51, 1.51, -14.164, -11.661, 16.061, 16.354, .047, .165)
    t.box("sill", -1.796, 1.796, -11.78, -9.481, 16.269, 16.742, .067, .263)
    t.box("haze", -1.478, 1.478, -11.623, -9.494, 16.401, 16.834, .057, .214)
    for s in (-1, 1):
        with t.pose(mirror=s):
            for y in (-14.82, -13.27):
                t.box("nickel", 1.607, 1.928, y, y + .239, 14.304, 15.93, .046)
            t.plate("nickel", [(-15.251, 14.035), (-11.629, 13.331), (-10.476, 13.223),
                               (-10.413, 13.798), (-14.93, 14.66)], .992, 1.411, "x", .056)
            t.box("iron", .536, 1.277, -13.944, -12.178, 16.306, 16.382, corner=.163)
    t.loft(["squad", "wash", "worn"], [
        plane(rect(-2.249, 2.249, -9.93, -7.46, .22), 13.84),
        plane(rect(-2.499, 2.499, -9.88, -7.33, .24), 14.473),
        plane(rect(-2.443, 2.443, -9.75, -7.211, .24), 16.587),
        plane(rect(-1.921, 1.921, -9.509, -7.09, .203), 17.38),
    ], .064)
    for s in (-1, 1):
        with t.pose(mirror=s):
            t.plate("sill", [(-5.96, 13.92), (-2.77, 13.45), (.962, 13.97),
                             (1.373, 15.939), (-1.52, 16.84), (-5.873, 16.81)],
                    2.614, 2.991, "x", .112)
            t.plate("oat", [(-5.982, 14.46), (-2.951, 14.01), (1.221, 14.69),
                            (1.055, 16.638), (-.81, 17.479), (-5.71, 17.247)],
                    2.737, 3.15, "x", .086)
            t.disc("steel", (.031, 15.69), 1.26, 3.021, 3.294, "x", 14, .073)
            t.disc("shield", (.031, 15.69), .974, 3.28, 3.433, "x", 12, .067)
            t.disc("sill", (.031, 15.69), .397, 3.38, 3.532, "x", 8)
            t.plate("wash", [(-4.83, 14.526), (-4.105, 14.433), (-2.968, 17.236),
                             (-3.747, 17.241)], 3.113, 3.188, "x")
            for y in (-5.529, -2.305):
                t.rod("tension", (3.061, y, 16.63), (3.406, y, 16.951), .064, n=6)
                for z in (14.977, 16.267):
                    t.disc("steel", (y, z), .108, 3.124, 3.236, "x", 6)
            t.rod("steel", (3.419, -5.562, 16.95), (3.419, -2.288, 16.95), .074, n=6)
            t.plate("nickel", [(-9.721, 14.887), (-7.513, 15.29), (-7.538, 15.651),
                               (-9.733, 15.281)], 2.402, 2.591, "x", .048)
            t.plate("nickel", [(-11.53, 14.34), (-9.64, 14.16), (-9.137, 14.79),
                               (-11.484, 15.37)], 1.801, 1.933, "x", .038)
    t.box("tension", -2.127, 2.127, -5.992, -1.399, 18.012, 18.23, .046, .331)
    t.box("oat", -2.04, 2.04, -5.884, -1.481, 18.092, 18.346, .057, .294)
    louvres(t, (-.508, -4.179, 18.339), 2.42, 2.589, 6, "steel")
    t.box("wash", .924, 1.831, -5.393, -2.051, 18.207, 18.381, .052, .123)
    for y in (-5.214, -4.849):
        t.box("salt", .963, 1.771, y, y + .161, 18.351, 18.413)
    staple(t, (-.546, -2.132, 18.308), 1.438, .064, .213)
    t.plate("tension", [(-1.197, 18.02), (.813, 17.733), (.834, 18.322),
                        (-1.08, 18.626)], -.131, 2.257, "x", .058)
    t.plate("lens", rect(-.051, 2.128, 18.031, 18.29, .053), .62, .871, "y")
    t.box("foil", .29, .931, .83, .913, 18.165, 18.238)
    t.plate("clay", [(-1.214, 18.337), (1.021, 18.318), (.871, 18.518),
                     (-.883, 18.718)], -.199, 2.332, "x", .051)


def siege_upper(t, detail):
    siege_crown(t)
    # A heavier silhouette while retaining the published animation anchors.
    with t.pose((0, .77624, 15.99354), rot=SADDLE_TILT, axis="X"):
        t.lathe(["iron", "canvas", "slip", "canvas", "slip", "canvas", "sill", "iron"],
                (0, 0), [(-.541, 2.26), (.64, 2.37), (1.24, 2.17), (1.551, 2.294),
                         (1.935, 2.024), (2.136, 2.131), (2.556, 1.956),
                         (2.717, 1.867), (2.68, 1.564)], "y", 16)
    with detail.pose((0, .77624, 15.99354), rot=SADDLE_TILT, axis="X"):
        detail.lathe(["sill", "nickel", "iron", "steel", "sill", "tension", "nickel", "sill",
                      "tension", "iron", "black"], (0, 0),
                     [(.017, 1.582), (2.441, 1.598), (3.381, 1.603), (3.476, 1.784),
                      (4.912, 1.756), (5.089, 1.613), (8.911, 1.481), (9.213, 1.606),
                      (10.538, 1.666), (10.703, 1.431), (10.701, 1.14), (9.431, 1.109)], "y", 20)
        detail.disc("nickel", (0, 0), 1.731, 4.981, 5.236, "y", 16, .055)
        detail.disc("burnt", (0, 0), 1.551, 8.373, 8.646, "y", 20, .031)
        detail.disc("steel", (0, 0), 1.69, 9.311, 9.401, "y", 20)
        for s in (-1, 1):
            with detail.pose(mirror=s):
                detail.plate("shield", [(3.516, -.47), (5.627, -.319), (6.396, .316),
                                        (3.52, .48)], 1.461, 1.82, "x", .048)


def siege(tint):
    kit = Kit("SIEGE_TANK", PAINTS, tint)
    b = kit.part("body")
    running_gear(kit, b, True)
    siege_lower(b)
    t = kit.part("turret", (0, 0, 15.8))
    detail = kit.part("barrel", (0, .77624, 15.99354), "turret")
    siege_upper(t, detail)
    kit.build()
    flash_pair(kit, "barrel", 0, (0, 11.1584, 18.58210), SADDLE_TILT)
    return kit


def short_flank(b, side):
    # A thin sheet follows the arc of the tread at either end. Recess the
    # storage lids behind the shoulder of the body instead of stacking blocks.
    b.plate("iron", [(-10.01, 4.657), (-8.089, 5.429), (7.77, 5.439), (9.94, 4.649),
                     (10.02, 5.052), (8.402, 5.954), (-8.111, 6.019), (-10.09, 5.17)],
            5.61, 10.553, "x", .057)
    b.plate("shield", [(-10.171, 4.926), (-8.113, 5.911), (8.278, 5.832), (10.069, 5.024),
                       (10.037, 5.307), (8.721, 6.033), (7.684, 6.231), (-8.169, 6.214),
                       (-10.201, 5.271)], 5.39, 10.672, "x", .043)
    b.box("slip", 10.027, 10.477, -7.623, 7.618, 4.788, 5.874, .073, .223)
    siltscreen(b, False)
    b.loft(["haze", "shield", "clay"], [
        plane(rect(5.641, 10.54, -8.67, 8.769, .627), 5.847),
        plane(rect(5.586, 10.661, -8.369, 8.97, .493), 6.29),
        plane(rect(5.742, 10.407, -8.096, 8.527, .704), 6.73),
        plane(rect(6.32, 9.883, -7.42, 7.91, .464), 6.906),
    ], .046)
    for y in (-7.942, -2.443, 1.691, 7.272):
        b.box("tension", 10.359, 10.731, y, y + .59, 5.541, 6.293, .025)
        b.disc("steel", (y + .298, 5.975), .113, 10.686, 10.778, "x", 6)
    b.plate("haze", [(-9.948, 5.153), (-8.17, 5.97), (-8.28, 6.193),
                     (-9.718, 5.755)], 5.68, 10.095, "x", .051)
    # The tail lights keep their existing low location on a swept rear guard.
    b.plate("sill", [(-10.212, 3.064), (-9.172, 3.29), (-8.622, 5.67), (-9.047, 5.98),
                     (-10.007, 5.252)], 10.042, 10.592, "x", .047)
    b.plate("tension", [(-10.419, 3.112), (-10.263, 3.069), (-9.28, 4.903),
                         (-9.74, 5.356), (-10.329, 3.811)], 9.119, 10.558, "x", .044)
    running_lights(b, False)
    # Recessed front windows beneath a tapering brow.
    b.plate("haze", [(5.951, 6.43), (9.401, 5.722), (9.557, 6.113),
                     (8.019, 6.819), (6.287, 7.024)], 5.653, 9.982, "x", .058)
    b.plate("sill", [(7.681, 5.75), (9.916, 5.254), (9.761, 5.911),
                     (8.442, 6.463)], 6.469, 8.869, "x", .052)
    b.loft(["haze", "oat"], [
        plane(rect(4.480, 10.162, 2.013, 8.307, .618), 6.211),
        plane(rect(4.659, 10.073, 2.217, 8.055, .581), 6.717),
        plane(rect(5.716, 9.489, 2.181, 6.207, .466), 7.285),
    ], .069)
    b.plate("wash", [(6.171, 6.916), (7.802, 6.439), (7.949, 6.812), (6.341, 7.331)],
            5.923, 9.428, "x", .035)
    b.plate("salt", [(5.762, 7.142), (6.08, 7.098), (6.29, 7.315), (6.023, 7.406)],
            5.965, 9.428, "x")
    if side > 0:
        louvres(b, (7.751, 4.104, 7.281), 2.957, 3.026, 6, "nickel")
    else:
        b.box("sill", 5.955, 9.244, 2.633, 5.88, 7.151, 7.317, corner=.362)
        b.box("haze", 6.031, 9.177, 2.711, 5.802, 7.243, 7.432, .042, .306)
        for y in (3.104, 4.817):
            b.box("steel", 8.831, 9.351, y, y + .754, 7.267, 7.488)
            b.rod("nickel", (9.141, y - .12, 7.432), (9.141, y + .836, 7.432), .087, n=6)
        staple(b, (6.784, 4.237, 7.419), 1.508, rotation=math.pi / 2)
    b.plate("wash", [(6.33, -8.332), (9.871, -8.422), (10.209, -7.982),
                      (10.022, -6.183), (6.453, -7.294)], 6.471, 6.961, bevel=.041)
    b.box("sill", 7.179, 9.834, -7.095, -3.015, 6.651, 7.165, .06, .272)
    louvres(b, (8.526, -5.02, 7.161), 2.417, 3.719, 9)
    b.box("haze", 7.276, 10.071, -2.766, 1.727, 6.581, 7.118, .061, .206)
    for y in (-2.47, -.467):
        b.box("tension", 7.611, 9.827, y, y + 1.828, 6.93, 7.136, corner=.16)
        b.box("oat", 7.69, 9.769, y + .069, y + 1.761, 7.092, 7.236, .036, .165)
        b.box("steel", 9.02, 9.35, y + .526, y + 1.31, 7.189, 7.299)
    with b.pose((7.554, 7.086, 7.102), rot=math.radians(-18), axis="X"):
        if side > 0:
            id_marks(b, (-.355, 0, .018), .967, first="0")
        else:
            for x in (-.799, -.318, .157):
                b.box("flake", x, x + .19, -.503, .216, -.11, .049)
    for x in (6.567, 8.813):
        b.rod("tension", (x, 9.195, 6.369), (x, 9.919, 6.781), .065, n=6)
        b.rod("tension", (x, 9.919, 6.781), (x, 9.937, 5.284), .065, n=6)
    b.rod("tension", (6.513, 9.925, 6.768), (8.863, 9.925, 6.768), .072, n=6)


def short_lower(b):
    # The short chassis is broader and flatter. Its centre rises into a
    # low cabin with separate glass, a visor and two inset cheek panels.
    b.plate("iron", [(-9.095, 3.293), (-6.89, 1.343), (6.533, 1.343), (9.765, 3.188),
                     (9.446, 4.683), (6.799, 5.717), (-8.815, 5.986)], -5.863, 5.863, "x", .143)
    b.plate("shield", [(-9.417, 3.977), (9.033, 3.484), (9.852, 4.171), (8.887, 5.527),
                       (4.146, 6.56), (-8.313, 5.994), (-9.441, 5.077)], -5.637, 5.637, "x", .083)
    b.plate("clay", [(7.11, 3.29), (9.947, 3.647), (10.181, 4.362), (9.533, 4.923),
                     (8.079, 5.186)], -5.502, 5.502, "x", .083)
    b.plate("sill", [(7.814, 2.393), (9.921, 3.031), (10.135, 3.722), (8.549, 4.232)],
            -4.928, 4.928, "x", .076)
    b.plate("wash", [(8.819, 4.624), (10.129, 4.112), (10.25, 4.452), (8.919, 5.513)],
            -5.136, 5.136, "x", .05)
    b.plate("salt", [(9.955, 4.403), (10.181, 4.221), (10.273, 4.432), (10.12, 4.56)],
            -5.042, 5.042, "x")
    b.loft(["sill", "clay", "oat"], [
        plane(rect(-5.433, 5.433, 2.86, 9.697, .692), 4.79),
        plane(rect(-5.531, 5.531, 3.72, 9.375, .843), 5.576),
        plane(rect(-5.181, 5.207, 3.953, 8.534, .973), 6.316),
        plane(rect(-4.664, 4.407, 4.34, 7.386, .84), 6.708),
    ], .064)
    b.loft(["shield", "sill", "tension"], [
        plane(rect(-4.22, 3.712, 4.301, 8.787, .911), 5.916),
        plane(rect(-4.081, 3.519, 4.432, 8.344, .953), 6.523),
        plane(rect(-3.893, 3.327, 4.556, 7.646, .798), 7.332),
        plane(rect(-3.556, 3.131, 4.723, 7.216, .713), 7.908),
    ], .069)
    with b.pose((-.367, 7.918, 7.113), rot=math.radians(-49), axis="X"):
        b.box("gasket", -2.849, 2.806, -.661, .633, -.169, .152, .055, .218)
        for i in (-1, 1):
            with b.pose(mirror=i):
                b.box("lens", .064, 2.619, -.521, .473, .039, .179, .035, .159)
                b.box("foil", .184, 2.414, -.351, -.257, .123, .19)
                b.box("tension", 2.539, 2.721, -.217, .323, .112, .243)
        b.rod("iron", (-1.768, .51, .248), (-.471, -.194, .221), .051, n=5)
        b.rod("iron", (-1.451, -.193, .223), (.044, -.202, .223), .048, n=5)
    b.loft(["sill", "haze", "oat"], [
        plane(rect(-3.693, 3.239, 4.336, 7.227, .647), 7.352),
        plane(rect(-3.742, 3.226, 4.381, 7.783, .636), 7.768),
        plane(rect(-3.536, 3.142, 4.626, 7.506, .602), 7.963),
        plane(rect(-3.343, 2.757, 4.869, 6.559, .488), 8.124),
    ], .049)
    b.plate("squad", [(-3.056, 5.493), (-2.421, 4.821), (-.924, 4.821),
                       (-.968, 6.663), (-2.945, 6.592)], 7.834, 8.196, bevel=.041)
    for x in (-2.714, -1.491):
        b.disc("tension", (x, 6.187), .131, 8.109, 8.25, n=6)
    b.box("sill", -2.45, -1.753, 5.219, 5.622, 8.073, 8.238, corner=.086)
    b.box("sill", -.716, 2.467, 4.954, 6.549, 8.067, 8.166, corner=.182)
    b.box("haze", -.617, 2.391, 5.033, 6.446, 8.138, 8.264, .046, .163)
    staple(b, (1.041, 5.978, 8.216), 1.223, .063, .224)
    for s in (-1, 1):
        with b.pose(mirror=s):
            short_flank(b, s)
            b.box("steel", 3.409, 4.14, 9.479, 10.245, 2.851, 4.16, .104, .145)
            b.rod("tension", (3.832, 10.139, 3.783), (3.846, 10.906, 3.052), .158, n=7)
            b.rod("steel", (3.309, 10.877, 2.99), (4.383, 10.877, 2.99), .182, n=7)
            b.plate("haze", [(3.903, 5.825), (9.32, 5.214), (9.049, 5.891),
                             (6.781, 6.83), (4.155, 6.96)], 4.046, 5.821, "x", .069)
            with b.pose((4.92, 7.596, 6.446), rot=math.radians(-23), axis="X"):
                b.box("tension", -.674, .673, -1.348, 1.256, -.247, .129, corner=.147)
                b.box("shield", -.566, .589, -1.26, 1.103, .053, .203, .041, .107)
                staple(b, (0, .396, .186), .832, .061, .197)
    b.box("sill", -5.564, 5.561, -9.225, -6.148, 3.724, 5.614, .152, .463)
    b.box("iron", -4.84, 4.767, -9.504, -7.458, 3.412, 5.157, .072, .255)
    with b.pose((0, -9.469, 4.279), rot=math.pi / 2, axis="X"):
        for x in (-2.216, 2.216):
            louvres(b, (x, 0, 0), 4.097, 1.374, 3, "shield")
    for s in (-1, 1):
        with b.pose(mirror=s):
            b.rod("tension", (3.804, -7.715, 5.793), (3.929, -9.833, 6.387), .112, n=6)
            b.rod("tension", (3.929, -9.829, 6.377), (3.778, -9.169, 5.216), .105, n=6)
    b.rod("steel", (-3.937, -9.826, 6.386), (3.941, -9.826, 6.386), .11, n=7)
    b.box("tension", -5.16, 5.16, -9.633, -8.816, 5.085, 5.478, .049, .195)
    b.box("clay", -4.99, 4.99, -9.412, -6.647, 5.346, 5.851, .067, .28)
    field_roll(b, (-.56, -8.784, 6.364), 6.443, .75)


def short_corners(b):
    # Wrap-around corners link both shoulders to the louvred top spine.
    b.loft(["sill", "tension", "shield", "haze"], [
        plane(rect(-.943, .927, -2.849, 2.682, .316), -.923, "y"),
        plane(rect(-1.051, 1.029, -2.731, 2.677, .332), -.39, "y"),
        plane(rect(-.983, .971, -2.566, 2.612, .357), -.162, "y"),
        plane(rect(-.683, .666, -2.061, 2.148, .23), .051, "y"),
        plane(rect(-.587, .56, -1.636, 1.929, .216), .089, "y"),
    ], .046)
    for z in (-.81, -.487, -.161, .172, .526):
        b.box("tension", -.388, .376, .045, .117, z, z + .147)
        b.box("iron", -.322, .304, .078, .131, z + .064, z + .139)
    for z in (-1.396, 1.434):
        b.disc("steel", (0, z), .149, .055, .179, "y", 6)
    for s in (-1, 1):
        with b.pose(mirror=s):
            b.plate("tension", [(.189, 2.316), (1.238, 2.172), (1.706, 2.717), (4.454, 2.797),
                                (5.36, 2.31), (5.212, 2.967), (4.439, 3.281), (.289, 3.227)],
                    -1.004, -.084, "y", .034)
            b.plate("shield", [(.095, 3.179), (4.873, 3.23), (4.437, 3.463), (.318, 3.507)],
                    -1.406, -.377, "y", .04)
            b.plate("tension", [(.037, -3.322), (4.993, -3.257), (5.116, -2.931),
                                (4.547, -2.772), (.089, -2.852)], -1.138, -.037, "y", .057)
            b.rod("steel", (5.167, -.179, -2.721), (5.708, -.067, -1.013), .107, n=7)
            b.rod("steel", (5.705, -.069, -1.044), (5.676, -.047, .848), .108, n=7)
            b.rod("steel", (5.678, -.048, .827), (5.227, -.171, 2.37), .106, n=7)


def short_upper_wear(b):
    # Sloped blank on the outside panel and a cable in a pair of steel clips.
    b.plate("sill", [(-1.813, -9.121), (.527, -8.986), (1.449, -8.241),
                     (1.367, -3.162), (.448, -3.491), (-1.913, -4.383)], 3.309, 3.689)
    b.plate("clay", [(-1.766, -9.079), (.452, -8.917), (1.359, -8.202),
                     (1.297, -3.276), (.436, -3.584), (-1.86, -4.485)], 3.617, 3.781, bevel=.052)
    path = ((-.824, -8.06, 3.667), (-.927, -7.917, 4.033), (-.864, -6.333, 4.081),
            (.368, -5.124, 4.019), (.363, -4.464, 3.994), (.327, -4.306, 3.677))
    for shift, material in ((-.23, "sill"), (.081, "steel")):
        with b.pose((shift, 0, 0)):
            for a, end in zip(path, path[1:]):
                b.rod(material, a, end, .105, n=8)
    for x, y in ((-1.026, -7.272), (.289, -4.697)):
        b.box("shield", x - .411, x + .426, y - .086, y + .152, 3.735, 4.197, .029)
    b.box("sill", .318, 1.047, -7.927, -6.422, 3.751, 3.88, corner=.082)
    b.box("id", .457, .931, -7.793, -7.473, 3.857, 3.903)
    for y in (-7.239, -6.982, -6.739):
        b.box("steel", .446, .957, y, y + .091, 3.855, 3.904)


def short_housing(b, side):
    # A continuous graphite face, with shadow inside six small round recesses.
    # The upper and lower halves of the cover fold in at different angles.
    b.loft(["sill", "tension", "iron", "gasket"], [
        plane(rect(-2.154, 1.816, -2.984, 2.816, .52), -10.214, "y"),
        plane(rect(-2.484, 2.331, -3.259, 3.194, .809), -9.611, "y"),
        plane(rect(-2.626, 2.571, -3.305, 3.311, .788), -1.774, "y"),
        plane(rect(-2.554, 2.307, -3.277, 3.287, .863), -.628, "y"),
        plane(rect(-2.298, 2.016, -3.236, 3.166, .871), -.467, "y"),
    ], .068)
    face = rect(-2.186, 1.937, -3.191, 3.139, .891)
    b.rim("sill", face, -.49, -.189, .208, "y", .049)
    b.rim("tension", inset(face, .248), -.506, -.386, .07, "y")
    for j in (-1, 0, 1):
        z = j * 2.033
        b.lathe(["sill", "steel", "nickel", "tension", "ring", "black"], (0, z),
                [(-.519, .984), (-.171, .963), (-.096, .864), (-.043, .828),
                 (-.058, .742), (-.157, .612), (-.416, .592)], "y", 16)
        b.lathe(["black", "primer", "umber", "burnt"], (0, z),
                [(-.432, .527), (-.343, .514), (-.207, .423), (-.162, .305), (-.154, .217)], "y", 12)
        for x in (-1.334, 1.193):
            b.plate("tension", rect(x - .112, x + .113, z - .305, z + .302, .068), -.51, -.284, "y")
    b.plate("shield", [(-2.412, -1.931), (-2.016, -2.292), (-1.89, -2.24),
                       (-1.873, 2.188), (-2.052, 2.38), (-2.441, 2.071)], -2.012, -.053, "y", .046)
    b.plate("clay", [(1.483, -1.86), (2.12, -2.511), (2.476, -2.057), (2.476, 2.045),
                     (2.024, 2.321), (1.615, 2.079)], -2.52, -.111, "y", .048)
    b.box("sill", 1.899, 2.254, -.152, -.051, -1.45, 1.368, .025)
    b.box("id", 1.981, 2.121, -.124, -.025, .539, 1.069)
    # A stepped lip keeps the foreground edge thin and lets the centre line show.
    b.loft(["haze", "oat", "clay"], [
        plane(rect(-2.537, 2.348, -10.166, -.686, .595), 2.527),
        plane(rect(-2.422, 2.316, -10.015, -.23, .666), 3.116),
        plane(rect(-2.275, 1.786, -9.452, -.564, .471), 3.499),
        plane(rect(-1.999, 1.55, -9.309, -.917, .307), 3.584),
    ], .067)
    b.plate("oat", [(-2.464, -3.097), (-.107, -3.253), (-.098, -3.12),
                    (-.752, -2.899), (-2.481, -2.823)], -1.761, 1.73, "x", .038)
    b.plate("wash", [(-2.223, -2.912), (1.846, -2.491), (1.861, -1.037),
                     (-2.203, -1.36)], 3.179, 3.631, bevel=.036)
    b.plate("salt", [(-2.123, -3.246), (1.746, -2.821), (1.766, -2.632),
                     (-2.116, -3.054)], 3.249, 3.618)
    b.box("sill", -1.854, 1.421, -8.97, -3.277, 3.407, 3.633, corner=.221)
    b.box("haze", -1.751, 1.344, -8.843, -3.383, 3.511, 3.693, .038, .184)
    if side == 1:
        louvres(b, (-.163, -7.196, 3.688), 2.392, 2.544, 6, "tension")
        b.box("shield", -1.453, 1.1, -5.472, -4.01, 3.64, 3.764, corner=.127)
        staple(b, (-.164, -4.483, 3.73), 1.312, .067, .198)
    else:
        short_upper_wear(b)
    for x in (-1.721, 1.285):
        for y in (-7.893, -4.677):
            b.rod("tension", (x, y - .518, 3.707), (x, y + .558, 3.707), .093, n=6)
    b.plate("shield", [(-9.669, -.513), (-8.952, -1.713), (-4.948, -2.424),
                       (-1.516, -2.223), (-.621, -.45), (-.625, 2.02), (-1.491, 2.494),
                       (-8.826, 2.502), (-9.908, 1.624)], 2.012, 2.624, "x", .089)
    b.plate("oat", [(-8.954, .562), (-2.146, .535), (-1.437, 1.108), (-1.344, 2.004),
                    (-2.143, 2.722), (-8.816, 2.717), (-9.698, 1.614)], 2.254, 2.776, "x", .069)
    b.plate("wash", [(-2.848, -.475), (-1.503, -.113), (-1.487, 2.346), (-1.933, 2.687),
                    (-2.886, 2.704)], 2.41, 2.82, "x", .031)
    b.plate("salt", [(-3.189, -.396), (-3.021, -.36), (-2.987, 2.715),
                     (-3.138, 2.717)], 2.517, 2.806, "x")
    with b.pose((2.771, -7.398, 1.623), rot=math.pi / 2, axis="Y"):
        louvres(b, (0, 0, 0), 1.387, 3.417, 8, "nickel", "tension")
    b.plate("sill", rect(-5.369, -3.548, 1.048, 2.172, .156), 2.727, 2.819, "x")
    for i in range(3):
        y = -5.139 + .459 * i
        b.box("id", 2.769, 2.879, y, y + .219, 1.304, 1.991)
    b.box("shield", -2.063, 1.867, -10.419, -9.662, -2.983, 2.911, .149, .398)
    with b.pose((-.142, -10.393, .485), rot=math.pi / 2, axis="X"):
        louvres(b, (0, 0, 0), 3.216, 3.106, 7, "steel")
    b.box("squad", -1.4, 1.161, -10.497, -10.161, 2.206, 2.685, .037, .121)
    for x in (-1.41, 1.197):
        b.rod("sill", (x, -10.139, -2.039), (x, -10.759, -1.436), .122, n=6)
        b.rod("tension", (x, -10.744, -1.453), (x, -10.135, -.914), .118, n=6)


def short_bridge(b, s):
    with b.pose((-.4, 0, 0), mirror=s):
        b.plate("iron", [(-8.277, 5.669), (3.611, 5.519), (3.734, 6.245), (-2.651, 9.314),
                         (-6.238, 10.117), (-7.267, 9.798)], 3.479, 6.064, "x", .096)
        b.plate("tension", [(-7.326, 6.128), (1.84, 5.927), (-.571, 7.801),
                            (-5.025, 9.714), (-6.371, 10.43)], 5.033, 6.341, "x", .093)
        b.lathe(["iron", "sill", "steel", "haze", "shield", "tension"], (-5.84, 9.82),
                [(5.059, 1.688), (5.844, 1.814), (6.49, 1.674), (6.663, 1.583),
                 (6.684, 1.223), (6.886, 1.046), (6.918, .774)], "x", 10)
        b.disc("iron", (-5.84, 9.82), .562, 6.726, 6.964, "x", 8)
        b.disc("steel", (-5.84, 9.82), .327, 6.827, 7.037, "x", 6)
        for angle in range(0, 360, 60):
            a = math.radians(angle)
            b.disc("sill", (-5.84 + 1.389 * math.cos(a), 9.82 + 1.389 * math.sin(a)),
                   .104, 6.584, 6.741, "x", 5)
        b.plate("shield", [(-5.624, 9.688), (.78, 6.449), (.347, 7.642),
                           (-3.091, 10.787), (-5.513, 11.124)], 5.228, 6.131, "x", .06)
        b.rod("iron", (6.386, 2.934, 6.742), (6.36, -4.691, 10.127), .266, n=8)
        b.rod("steel", (6.392, 2.594, 6.882), (6.375, -.343, 8.193), .35, n=8)
        b.rod("nickel", (6.36, -4.563, 10.073), (6.37, -2.127, 8.987), .319, n=8)
        b.plate("tension", [(1.981, 6.61), (3.434, 6.408), (3.439, 7.291),
                            (2.984, 7.698), (2.284, 7.662)], 5.888, 6.713, "x", .086)
        b.disc("steel", (2.826, 7.322), .226, 6.663, 6.799, "x", 6)
        if s == 1:
            b.disc("sill", (8.187, -2.208), .342, 6.731, 7.58, n=8, bevel=.052)
            b.disc("steel", (8.187, -2.208), .178, 7.528, 7.944, n=8)
            b.rod("iron", (8.187, -2.208, 7.891), (8.325, -3.404, 15.573), .071, .035, 6)


def missile(tint):
    kit = Kit("MISSILE_TANK", PAINTS, tint)
    b = kit.part("body")
    running_gear(kit, b, False)
    short_lower(b)
    b.box("iron", -4.991, 4.664, -7.76, 3.544, 4.34, 6.263, .119, .467)
    b.plate("sill", [(-8.212, 4.979), (4.675, 5.864), (4.34, 7.044),
                     (-2.831, 9.347), (-7.368, 8.201)], -4.419, 4.172, "x", .151)
    lean = math.radians(24.25)
    # Paint the exposed shelf as one piece with the cheek panels.
    with b.pose((-.124, .92, 8.179), rot=-math.atan2(2.303, 7.171), axis="X"):
        louvres(b, (0, .173, .033), 4.894, 4.781, 7, "steel", "clay")
        for sign in (-1, 1):
            with b.pose(mirror=sign):
                b.box("clay", 2.585, 3.287, -2.467, 2.861, -.12, .142)
                b.box("haze", 2.817, 3.042, -1.773, 2.258, .128, .226)
    # The upper housings stand on the rear bridge. Both visual effects
    # inherit this same transform, including the side-to-side offset.
    origin = (-.4, -1.65, 13.93)
    with b.pose(origin, rot=lean, axis="X"):
        b.box("gasket", -1.856, 1.814, -9.965, -1.047, -2.43, 2.707, .16, .483)
        b.box("iron", -1.274, 1.301, -10.404, -.529, -.144, 3.135, .111, .36)
        b.box("haze", -.816, .813, -9.496, -.809, 2.436, 3.368, .081, .304)
        louvres(b, (0, -5.969, 3.364), 1.284, 6.062, 11, "steel")
        short_corners(b)
        for s in (-1, 1):
            with b.pose((s * 3.20, 0, 0), mirror=s):
                short_housing(b, s)
    for s in (-1, 1):
        short_bridge(b, s)
    kit.build()
    for i, x in enumerate((2.8, -3.6)):
        flash_pair(kit, "body", i, (x, origin[1], origin[2]), lean)
    return kit


BUILDERS = {"SIEGE": siege, "MISSILE": missile}
LOD_RATIOS = {"SIEGE": .266, "MISSILE": .266}


def design(house, brand=(.079, .19, .45, 1)):
    kit = BUILDERS[house](brand)
    kit.exposure = wear
    return kit


def preview(house, brand):
    return design({3: "SIEGE", 4: "MISSILE"}[house], brand).root


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vehicle", type=str.upper, choices=BUILDERS, required=True)
    parser.add_argument("--out", type=Path, required=True, help="staging pack root")
    parser.add_argument("--work", type=Path, help="keep the atlas images under this directory")
    parser.add_argument("--bake-size", type=int, default=1536)
    parser.add_argument("--samples", type=int, default=84)
    parser.add_argument("--lod", type=float, help="override the simplified mesh ratio")
    args = parser.parse_args(argv)
    if args.lod is None:
        args.lod = LOD_RATIOS[args.vehicle]
    if not 0 < args.lod < 1 or args.bake_size < 256 or args.samples < 1:
        parser.error("Use a positive sample count, atlas size >= 256 and a LOD ratio between 0 and 1.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = design(args.vehicle)
    work = (args.work or Path(bpy.app.tempdir)) / kit.key
    export(kit, args.out / "models/unit", work, args.bake_size, args.samples, args.lod, dust=1.02)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
