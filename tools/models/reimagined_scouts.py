"""Light vehicles for OpenD2K. Run in Blender using -- --out PACK --vehicle KEY.

All dimensions (including wheel centres and effect sockets) are in model pixels.
Every wheel is a rigid child rotating on its own axle. Body-mounted weapons have
two independent hardpoints. The launcher on the Quad is open at both ends.
"""
import argparse
import math
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from reimagined_industrial import Kit, export, plane, rect  # noqa: E402
from reimagined_tracked import flash_pair, windwash  # noqa: E402

VEHICLES = ("TRIKE", "RAIDER", "STEALTH_RAIDER", "QUAD")
FINISH = {
    "ivory": ("ede7d6", .39, .07, "paint"),
    "stone": ("c4bca7", .50, .14, "paint"),
    "sand": ("a0927d", .47, .24, "paint"),
    "shale": ("736f66", .48, .34, "paint"),
    "smoke": ("505654", .51, .28, "paint"),
    "carbon": ("333a3c", .51, .27, "paint"),
    "armour": ("242b30", .51, .27, "paint"),
    "heat": ("624737", .47, .54, "steel"),
    "brass": ("b57b45", .38, .56, "steel"),
    "rod": ("b8b8ac", .29, .72, "steel"),
    "steel": ("787d7c", .39, .65, "steel"),
    "iron": ("414447", .46, .63, "steel"),
    "gun": ("252a30", .47, .50, "steel"),
    "lip": ("4c5352", .46, .61, "steel"),
    "boot": ("161918", .77, .05, "dark"),
    "bore": ("080a0b", .91, .00, "dark"),
    "rubber": ("202022", .79, .025, "rubber"),
    "block": ("2c2b2a", .78, .025, "rubber"),
    "bead": ("393635", .72, .04, "rubber"),
    "team": ("e7e7e7", .42, .09, "team"),
    "band": ("bdbdbd", .46, .15, "team"),
    "safety": ("eda538", .43, .14, "paint"),
    "lamp": ("ffe4b9", .2, .15, "glass", .88),
    "tail": ("ff371b", .22, .18, "glass", .68),
    "lens": ("122932", .158, .42, "glass", .025, "387385"),
    "tint": ("122d36", .17, .50, "glass", .015, "416c76"),
    "mirror": ("14242d", .174, .37, "glass", 0, "285c59"),
    "signal": ("65e1cf", .21, .22, "glass", .38),
}


def tyre(kit, name, centre, radius, width, spokes=6):
    """Stagger the tread, recess the brake and dish the rim. Centre forks show both faces."""
    w = kit.part("wheel_" + name, centre)
    a, r = width / 2, radius
    with w.pose(centre):
        w.lathe(["rubber", "bead", "rubber", "rubber", "rubber", "rubber", "rubber", "bead", "rubber"],
                (0, 0), [(-a*.83, r*.45), (-a*.96, r*.52), (-a, r*.68), (-a*.94, r*.82),
                         (-a*.68, r*.95), (a*.68, r*.95), (a*.94, r*.82), (a, r*.68),
                         (a*.96, r*.52), (a*.83, r*.45)], 'x', n=24)
        count = 20 if width > 3.25 else 18
        # The leading edge of each lug sweeps back around the shoulder.
        for j in range(count):
            for side in (-1, 1):
                with w.pose(rot=math.tau * (j + side * .107) / count, axis='X', mirror=side):
                    w.loft(["block", "block", "rubber"], [
                        [(x*a, y+off, z*r) for y, z in
                         [(-.27, h-.082), (.26, h-.082), (.235, h), (-.22, h)]]
                        for x, off, h in ((.035, .22, .998), (.66, -.12, .994), (.976, -.19, .858))])
        for sign in (-1, 1):
            with w.pose(mirror=sign):
                w.lathe(["iron", "steel", "lip", "iron", "boot"], (0, 0),
                        [(a*.75, r*.495), (a*.97, r*.52), (a*1.014, r*.49),
                         (a*1.014, r*.434), (a*.78, r*.4), (a*.78, r*.16)],
                        'x', n=20)
                if centre[0] * sign >= 0:
                    for j in range(spokes):
                        with w.pose(rot=math.tau*(j+.16)/spokes, axis='X'):
                            p = [(-.21, r*.13), (.19, r*.13), (.27, r*.445), (-.03, r*.445)]
                            w.plate("lip", p, .765*a, .979*a, 'x')
                            if j == 0:
                                w.box("safety", a, a*1.023, -.13, .13, r*.444, r*.517)
                    w.lathe(["iron", "steel", "iron", "heat"], (0, 0), [
                        (.69*a, r*.214), (.965*a, r*.214), (1.025*a, r*.187),
                        (1.025*a, r*.112), (1.06*a, r*.112)], 'x', n=10)


def sectioned(b, mat, sections, corner=.3, bevel=0):
    """Cross-sections perpendicular to the vehicle's longitudinal axis."""
    b.loft(mat, [plane(rect(-w, w, low, high, corner), y, 'y') for y, w, low, high in sections],
           bevel=bevel)


def arch(b, mat, r, width, start, end, lip, segments=11, inset=.17):
    # A thin rolled mudguard. Each end is tucked in to leave the tyre shoulders visible.
    rings = []
    for i in range(segments + 1):
        a = math.radians(start + (end - start) * i / segments)
        x = width * (.5 - (inset if i == 0 or i == segments else 0))
        rings.append([(u, math.sin(a)*v, math.cos(a)*v)
                      for u, v in rect(-x, x, r, r+lip, lip*.35)])
    b.loft(mat, rings)


def damper(b, top, root):
    b.rod('rod', root, top, .121, n=8)
    def pivot(t):
        return tuple(v*t + w*(1-t) for v, w in zip(top, root))
    b.rod('boot', pivot(.29), top, .239)
    b.rod('brass', pivot(.36), pivot(.81), .255)
    for t in (.26, .8):
        b.rod('iron', pivot(t), pivot(t+.083), .281)


def vent(b, x, y, z, width, pitch, count, colour="lip"):
    b.box("boot", x-width/2, x+width/2, y-.11, y+.01, z-.12, z+pitch*(count-1)+.09)
    for j in range(count):
        b.box(colour, x-width*.46, x+width*.46, y-.17, y, z+pitch*j, z+pitch*j+.077)


def jet(b, x, y, z, r):
    b.lathe(["iron", "heat", "steel", "iron", "bore"], (x, z),
            [(y+1.12, r*1.14), (y+.49, r*1.14), (y+.23, r*.93),
             (y, r), (y, r*.79), (y+.55, r*.72)], "y", n=12)
    b.disc("bore", (x, z), r*.74, y+.54, y+.6, "y", n=12)


def gun(b, x, start, tip, z, suppressed=False):
    """Floating barrel in a slotted jacket, back to a reciprocating slide."""
    with b.pose((x, start, z)):
        l = tip - start
        b.box("gun", -.49, .49, -.8, 1.52, -.53, .53, .055, .13)
        b.box("lip", -.38, .38, -.41, 1.24, .45, .598, .035)
        b.box("iron", -.558, .558, 1, 1.32, -.46, .46, .04)
        b.lathe(["steel", "gun", "iron", "gun", "lip", "gun"], (0, 0),
                [(1.26, .395), (1.97, .395), (2.1, .327), (l-2.48, .327),
                 (l-2.27, .255), (l-.69, .251), (l-.57, .298)], 'y', n=12)
        length = 1.43 if suppressed else .83
        r = .38 if suppressed else .323
        b.lathe(["iron", "gun", "lip", "gun", "bore"], (0, 0),
                [(l-length, r*.84), (l-length+.104, r), (l-.091, r), (l, r*.94),
                 (l, .195), (l-.48, .195)], 'y', n=12)
        b.disc('bore', (0, 0), .201, l-.49, l-.45, 'y')
        for side in (-1, 1):
            with b.pose(mirror=side):
                for i in range(int((l-4.78)/.54)):
                    b.box("bore", .313, .332, 2.34+i*.54, 2.683+i*.54, -.087, .087)
                if not suppressed:
                    for y in (l-.36, l-.60):
                        b.box("bore", .303, .331, y-.058, y+.068, -.099, .099)


def bike_gear(kit, b, stretched, black):
    """The steering yoke straddles the front tyre. Rear dampers sit inboard of the hubs."""
    y, f, x = (-8.302, 12.68, 6.508) if stretched else (-6.49, 11.46, 5.94)
    r = 3.9 if stretched else 3.74
    z = r - .065
    fr = 3.48 if stretched else 3.37
    fz = fr - .05
    tyre(kit, "front", (0, f, fz), fr, 2.71, 5)
    b.disc("iron", (f, fz), .35, -1.99, 1.99, 'x')
    for s, wheel in ((-1, "L1"), (1, "R1")):
        tyre(kit, wheel, (s*x, y, z), r, 3.76, 5)
        with b.pose(mirror=s):
            b.disc("gun", (y, z), .75, 2.52, x-.75, 'x')
            for d in (-1, 1):
                b.rod("iron", (3, y+1.93*d, 2.69), (x-.88, y, z-.29), .29)
            damper(b, (3.33, y+1.6, 6.21), (x-1.6, y, z))
            with b.pose((x, y, z)):
                arch(b, "gun", r+.19, 3.91, -55, 61, .22)
                arch(b, "carbon" if black else ("smoke" if stretched else "shale"),
                     r+.34, 3.89, -47, 41, .255, 8)
                arch(b, "team", r+.569, 3.83, -35, -13, .055, 4, .02)
                arch(b, "band", r+.573, 3.82, -9, -5, .047, 1, .02)
                if stretched:
                    arch(b, "team" if not black else "band", r+.566, 3.791, -3, 21, .049, 4, .019)
                for angle in (-39, 29):
                    with b.pose(rot=math.radians(angle), axis='X'):
                        for px in (-1.472, 1.472):
                            b.disc("iron", (px, 0), .106, r+.461, r+.614, n=6)
                b.rod("iron", (-2.79, 2.18, 3.12), (-.75, 1.02, r+.217), .163)
            with b.pose((0, f, fz)):
                # Swept cast fork and a telescopic section on each side.
                b.plate("carbon", [(-4.64, .19), (-4, 1.17), (-1.84, 1.36), (.32, .43),
                                    (.30, -.36), (-1.13, -.48), (-2.23, .12)],
                        1.53, 1.979, "x", .075)
                b.disc("iron", (0, 0), .589, 1.495, 2, 'x', n=12, bevel=.065)
                b.disc("brass", (0, 0), .316, 1.985, 2.053, 'x', n=8)
                b.disc("gun", (0, 0), .20, 2.039, 2.095, 'x', n=6)
                damper(b, (1.84, -2.91, 2.62), (1.84, -.031, .245))
                b.rod("iron", (1.83, -2.18, 2.5), (1.83, -.07, .243), .086)
                b.plate("smoke" if black else "stone",
                        [(-2.87, 2.45), (-2.01, 3.15), (-1.18, 3.15),
                         (-.36, 1.29), (-.71, .98), (-2, 1.91)], 1.54, 2.071, 'x', .046)
                b.rod("iron", (1.74, -.12, .09), (1.74, 1.1, 3.51), .098)
    with b.pose((0, f, fz)):
        arch(b, "gun", fr+.16, 3.59, -61, 58, .227)
        arch(b, "smoke" if black else "ivory", fr+.32, 3.95, -55, 54, .394)
        arch(b, "band", fr+.69, 3.902, 23, 31, .052, 2, .02)
        arch(b, "carbon", fr+.702, 3.897, 35, 38, .027, 1, .021)
        with b.pose(at=(0, 0, .385)):
            arch(b, "carbon" if black else "stone", fr+.268, 1.66, -41, 5, .15, 5)
        for sign in (-1, 1):
            with b.pose(mirror=sign):
                b.disc("iron", (-2.03, 2.64), .19, 2.035, 2.13, 'x', n=8)
                b.disc("brass", (-2.03, 2.64), .105, 2.086, 2.155, 'x', n=6)
                b.rod("iron", (1.914, -3.32, .908), (1.873, -2.04, 2.61), .165)
        b.box("gun", -.884, .884, 2.665, 3.27, 2.25, 2.91, .062, .15)
        b.box("mirror" if black else "lamp", -.694, .694, 3.245, 3.332, 2.39, 2.788, .058)
        b.box("gun", -.043, .043, 3.28, 3.359, 2.346, 2.865)
    return (0, f+3.332, fz+2.59)


def trike(b):
    # The engine is suspended between the two rear hubs, below the counterweight of the guns.
    sectioned(b, ["gun", "iron", "iron", "carbon"], [
        (-9.91, 2.64, 3.14, 5.01), (-8.49, 3.63, 1.84, 5.69), (-2.69, 3.68, 1.65, 5.93),
        (2.31, 2.57, 1.84, 4.93), (7.85, 1.41, 2.88, 4.67)], .61, .073)
    sectioned(b, ["band", "team", "team"], [
        (-9.88, 3.19, 4.55, 7.79), (-8.83, 3.76, 4.12, 9.18), (-5.06, 3.81, 4.58, 9.28),
        (-3.26, 3.18, 5.26, 8.29)], .62, .096)
    # A raked windshield sits in a continuous rubber seal within the pale cockpit sill.
    sectioned(b, "stone", [(-4.22, 3.53, 3.19, 6.33), (-1.15, 3.33, 2.69, 5.38),
                            (4.11, 2.46, 2.95, 4.5), (7.823, 1.72, 3.18, 4.61)], .468, .087)
    sectioned(b, "boot", [(-4.48, 3.09, 4.81, 8.42), (-2.67, 3.01, 4.84, 8.21),
                           (4.51, 2.16, 3.81, 5.469), (6.2, 1.78, 4.01, 4.78)], .641)
    sectioned(b, ["tint", "lens", "lens"], [
        (-4.13, 3.16, 5.46, 8.49), (-2.92, 3.07, 5.21, 8.41), (.97, 2.68, 4.908, 7.135),
        (3.84, 2.237, 4.56, 5.882), (5.66, 1.86, 4.46, 4.978)], .747, .047)
    # A spaced pair of cannons fixed to a bridge over the rear bulkhead.
    b.box("boot", -2.89, 2.89, -8.79, -3.48, 7.678, 9.431, .118, .61)
    b.plate("iron", [(-8.1, 8.93), (-8.05, 10.37), (-6.8, 10.96), (-2.11, 10.414),
                      (-1.57, 9.5), (-1.77, 8.973)], -1.712, 1.712, 'x', .105)
    b.box("team", -1.54, 1.54, -7.88, -3.7, 10.22, 11.15, .108, .282)
    b.box("iron", -.564, .564, -7.72, -4.43, 11.093, 11.196, .026)
    for i in range(6):
        b.box("boot", -.414, .414, -7.34+i*.472, -7.105+i*.472, 11.18, 11.22)
    # Periscope and cheek shields either side of the overhead mount.
    b.box("gun", -.413, .413, -2.674, -1.074, 9.564, 10.232, .046)
    b.box("lens", -.299, .299, -1.125, -1.034, 9.745, 10.074, .034)
    b.rod("gun", (-1.62, 3.815, 5.891), (1.62, 3.815, 5.891), .093)
    b.box("iron", -1.871, 1.871, -10.095, -9.56, 6.846, 7.376, .045)
    for i in range(8):
        b.box("boot", -1.65+.43*i, -1.403+.43*i, -10.125, -10.021, 6.949, 7.286)
    vent(b, 0, -9.91, 4.53, 3.53, .41, 6)
    b.box("iron", -2.91, 2.91, -10.131, -9.24, 2.31, 3.045, .12, .123)
    for s in (-1, 1):
        with b.pose(mirror=s):
            b.plate("team", [(-5.43, 4.87), (-3.508, 7.194), (-1.24, 6.72),
                             (-.27, 4.09), (-2.86, 2.891)], 3.14, 3.724, 'x', .087)
            b.plate("band", [(-5.36, 7.52), (-4.68, 8.93), (-2.92, 8.47),
                             (-2.51, 5.742), (-3.61, 4.719)], 2.904, 3.54, 'x', .067)
            b.plate("ivory", [(1.072, 4.262), (4.48, 4.631), (6.85, 4.96), (8.32, 4.77),
                                (8.16, 3.67), (5.17, 3.48)], 1.61, 2.18, 'x', .093)
            b.rod("gun", (3.491, -2.89, 2.96), (1.99, 6.059, 2.862), .22)
            b.rod("brass", (3.33, -.757, 3.12), (2.53, 3.68, 3.18), .11)
            # The rubber rail follows the double rake of the glass.
            for a, end in (((2.39, -3.04, 8.43), (1.98, .97, 7.135)),
                           ((1.98, .97, 7.135), (1.638, 3.84, 5.882)),
                           ((1.638, 3.84, 5.882), (1.601, 5.65, 4.97))):
                b.rod("gun", a, end, .126)
            b.disc("gun", (-2.56, 4.09), .31, 3.67, 3.79, 'x', n=10)
            b.disc("brass", (-2.56, 4.09), .18, 3.72, 3.825, 'x', n=8)
            for i in range(3):
                y = -2.86 + .361*i
                b.plate("boot", [(y, 6.124), (y+.188, 6.124), (y-.084, 5.327), (y-.271, 5.327)],
                        3.647, 3.746, 'x')
            b.plate("iron", [(5.577, 3.921), (7.675, 4.425), (7.824, 4.211), (5.741, 3.752)],
                    2.117, 2.209, 'x', .023)
            b.rod("iron", (3.16, -2.44, 5.28), (2.327, 4.02, 4.396), .17)
            b.plate("stone", [(-6.34, 8.36), (-5.36, 9.91), (-3.61, 10.13),
                               (-1.62, 9.64), (-1.36, 8.791), (-2.31, 8.1)], 1.47, 2.41, 'x', .079)
            b.disc("iron", (-3.64, 9.15), .621, 2.28, 2.51, 'x', n=12, bevel=.056)
            b.disc("brass", (-3.64, 9.15), .314, 2.46, 2.55, 'x', n=8)
            b.box("gun", 2.19, 3.11, -9.997, -9.381, 5.83, 6.834, .071)
            b.box("tail", 2.44, 2.823, -10.113, -9.834, 6.013, 6.683, .04)
            b.box("iron", 2.232, 2.93, -8.39, -5.69, 8.929, 9.341, .042)
            for i in range(4):
                b.box("boot", 2.226, 2.92, -8.39+i*.653, -8.19+i*.653, 9.298, 9.38)
            jet(b, 1.78, -10.428, 3.663, .574)
            b.rod("lip", (2.012, -9.933, 2.39), (2.012, -9.933, 3.12), .159)
            b.rod("steel", (2.07, -9.59, 2.56), (2.07, -10.483, 2.56), .136)
            gun(b, 1.04, -3.82, 5.94, 10.383)
    return (1.04, 5.94, 10.383), (2.6315, -10.113, 6.348)


def raider(b, stealth):
    # A narrower centre spine leaves the two low-mounted receivers clear of the glass.
    casing = "smoke" if stealth else "stone"
    skin = "carbon" if stealth else "team"
    edge = "smoke" if stealth else "ivory"
    sectioned(b, ["iron", "gun", "iron", "lip"], [
        (-12.09, 2.71, 3.13, 5.53), (-8.9, 3.79, 1.59, 5.51), (-3.54, 3.52, 1.67, 5.29),
        (4.72, 2.237, 2.123, 4.65), (8.972, 1.53, 2.92, 4.512)], .57, .086)
    sectioned(b, ["band", skin, skin], [
        (-11.986, 3.678, 4.641, 7.12), (-10.66, 4.05, 4.095, 8.53),
        (-7.81, 3.837, 4.66, 8.913), (-3.87, 2.56, 4.506, 7.49)], .596, .067)
    sectioned(b, "carbon", [(-11.58, 2.087, 6.721, 8.183), (-10.721, 2.531, 7.407, 9.564),
                                (-7.32, 2.523, 7.54, 9.446), (-5.008, 1.9, 6.942, 8.397)], .399, .059)
    b.box("gun", -1.67, 1.67, -10.818, -7, 9.02, 9.62, .111, .36)
    for i in range(6):
        b.box("lip", -1.501, 1.501, -10.383+.53*i, -10.196+.53*i, 9.558, 9.718, .027)
    b.box("iron", -2.825, 2.825, -12.248, -11.48, 2.596, 3.222, .086)
    vent(b, 0, -12.044, 4.489, 3.892, .37, 6, "iron")
    # Wrap-around visor, recessed in an armoured coaming. An unbroken dark ridge
    # runs under the windshield to the steering head in both variants.
    sectioned(b, "gun", [(-7.176, 2.854, 4.91, 9.116), (-3.69, 2.299, 4.38, 7.944),
                          (4.18, 1.883, 3.87, 5.919), (8.935, 1.481, 3.37, 4.638)], .635)
    sectioned(b, "mirror" if stealth else "lens", [
        (-6.292, 2.316, 6.21, 9.266), (-3.69, 2.104, 5.2, 8.36), (2.79, 1.804, 4.24, 6.616),
        (6.81, 1.522, 4.18, 5.177)], .668, .036)
    b.rod("carbon", (-1.28, 2.786, 6.584), (1.28, 2.786, 6.584), .088)
    b.rod("carbon", (-1.11, 6.744, 5.206), (1.11, 6.744, 5.206), .112)
    b.box("gun", -.669, .669, 7.053, 8.41, 4.41, 5.116, .072, .122)
    for i in range(3):
        b.box("iron", -.453, .453, 7.172+i*.362, 7.293+i*.362, 5.011, 5.159)
    for s in (-1, 1):
        with b.pose(mirror=s):
            for a, end in (((1.716, -6.31, 9.235), (1.49, -3.69, 8.334)),
                           ((1.49, -3.69, 8.334), (1.213, 2.79, 6.594)),
                           ((1.213, 2.79, 6.594), (1.079, 6.8, 5.153))):
                b.rod("gun", a, end, .119)
            b.rod("steel", (3.57, -4.573, 2.536), (2.051, 5.422, 3.206), .132)
            b.rod("gun", (3.61, -4.879, 2.717), (1.889, 7.142, 3.605), .213)
            b.plate(casing, [(1.74, 3.25), (2.484, 4.149), (8.82, 4.942),
                            (9.01, 3.412), (5.652, 2.663)], 1.558, 2.049, 'x', .074)
            b.plate("iron", [(-6.326, 3.063), (-5.21, 5.733), (-3.093, 6.922), (2.266, 5.627),
                              (3.56, 3.86), (-1.05, 2.333)], 1.808, 3.052, 'x', .054)
            # Faceted side pods widen near the engine, ending in a hard chine.
            b.loft(["band", skin, skin], [
                plane(poly, x, 'x') for x, poly in (
                    (2.62, [(-7.078, 4.517), (-7.939, 7.924), (-3.898, 7.661),
                            (2.92, 4.877), (3.132, 3.399), (-1.687, 2.373)]),
                    (3.176, [(-6.867, 4.331), (-7.719, 7.832), (-3.429, 7.276),
                             (2.744, 4.68), (2.978, 3.526), (-1.426, 2.67)]),
                    (3.886, [(-6.128, 4.924), (-7.417, 6.84), (-3.266, 6.424),
                             (1.381, 4.602), (1.719, 3.776), (-2.031, 3.217)]),
                    (4.131, [(-5.601, 5.044), (-6.302, 6.618), (-3.713, 6.146),
                             (-1.187, 4.986), (-1.014, 4.303), (-2.158, 3.98)]))], bevel=.051)
            b.plate("band", [(-6.12, 5.493), (-4.685, 5.973), (-2.508, 5.531),
                             (-1.08, 4.688), (-2.409, 4.592)], 4.017, 4.176, 'x', .038)
            for i in range(4):
                b.rod("boot", (4.182, -4.866+i*.47, 5.779-.082*i),
                      (4.182, -4.589+i*.47, 4.892-.054*i), .091, n=5)
            b.rod("lip", (2.863, -4.401, 6.893), (2.389, .672, 5.311), .181)
            b.plate("carbon", [(-6.804, 6.773), (-5.605, 7.993), (-2.924, 7.943),
                               (-1.84, 6.973), (-2.677, 6.306)], 1.97, 3.198, 'x', .07)
            b.disc("steel", (-4.54, 7.432), .462, 3.13, 3.282, 'x', n=12, bevel=.063)
            b.disc("heat", (-4.54, 7.432), .228, 3.242, 3.328, 'x', n=8)
            b.rod("lip", (2.684, -2.372, 6.75), (2.684, 1.596, 5.168), .191)
            b.box("iron", 2.416, 3.123, -1.926, -1.381, 5.9, 7.196, .059)
            b.box("brass", 2.374, 3.165, -1.751, -1.536, 6.431, 6.901, .036)
            gun(b, 2.736, -3.229, 7.844, 7.484, stealth)
            b.rod("iron", (2.73, -1.47, 7.435), (2.462, -.323, 5.657), .192)
            b.box("gun", 2.238, 3.388, -12.126, -11.556, 5.233, 6.186, .061)
            b.box("tail" if not stealth else "heat", 2.458, 3.173, -12.206, -12.082, 5.549, 5.846, .036)
            jet(b, 2.684, -12.515, 4.209, .569)
            b.plate(edge, [(-10.642, 8.164), (-10.719, 8.613), (-9.469, 9.21),
                           (-6.718, 8.677), (-5.382, 7.899), (-8.169, 7.942)], 2.12, 2.64, 'x', .06)
            if stealth:
                # A continuous heat shield on each jacket. The two planar aerials
                # lie against their mounts, giving a low, broad shoulder from above.
                b.plate("armour", [(-2.141, 7.16), (-2.386, 7.881), (-1.773, 8.146),
                                   (2.935, 7.886), (3.63, 7.165)], 2.206, 3.239, 'x', .048)
                b.plate("band", [(-1.88, 7.72), (-.277, 7.88), (1.651, 7.529),
                                 (-1.588, 7.439)], 3.134, 3.271, 'x')
                b.loft(["gun", "band", "carbon"], [
                    plane(p, h) for h, p in ((7.73, [(2.339, -11.512), (3.818, -10.91),
                                                       (4.431, -6.433), (2.441, -4.802)]),
                                               (8.42, [(2.472, -11.948), (4.232, -11.073),
                                                       (4.652, -6.802), (2.605, -5.178)]),
                                               (8.716, [(2.414, -11.82), (4.396, -11.146),
                                                        (4.727, -6.937), (2.579, -5.558)]),
                                               (9.203, [(2.442, -11.28), (3.841, -10.574),
                                                        (4.053, -7.402), (2.488, -6.696)]))], bevel=.056)
                b.plate("team", [(2.709, -10.829), (3.579, -10.369),
                                 (3.758, -7.761), (2.762, -7.147)], 9.159, 9.239, bevel=.028)
            else:
                b.rod("iron", (3.148, -9.459, 8.351), (3.172, -10.428, 9.041), .165)
                b.rod("gun", (3.172, -10.428, 9.041), (3.168, -11.238, 10.186), .081, tip=.037)
    if stealth:
        b.plate("armour", [(-.81, -6.16), (-1.762, -6.612), (-1.921, -9.328),
                           (1.921, -9.328), (1.762, -6.612), (.81, -6.16)], 9.134, 9.89, bevel=.076)
        b.plate("band", [(-.742, -6.538), (-1.283, -7.091), (-1.474, -8.914), (1.474, -8.914),
                         (1.283, -7.091), (.742, -6.538)], 9.812, 9.929, bevel=.026)
        b.plate("gun", [(-.628, -6.863), (-.916, -7.332), (-1.058, -8.914), (1.058, -8.914),
                        (.916, -7.332), (.628, -6.863)], 9.899, 9.95, bevel=.016)
        b.box("gun", -.886, .886, -6.51, -5.863, 9.161, 9.707, .077)
        b.box("mirror", -.782, .782, -6.131, -5.782, 9.192, 9.571, .067)
        b.box("signal", -.53, .53, -6.132, -5.74, 9.283, 9.446, .031)
    return (2.736, 7.844, 7.484), (2.8155, -12.206, 5.697)


def weather_scouts(slots, ids, pos, occ, lattice, field, cols, team, rough, metallic):
    """The hull gets longitudinal grit. A rotating tyre carries its own sand around with it."""
    import numpy as np
    def limit(v):
        return np.clip(v, 0, 1)
    def is_a(*names):
        return np.isin(ids, [slots[n] for n in names if n in slots]).astype(np.float32)
    def dye(mask, colour):
        cols[:] += (np.asarray(colour, np.float32)-cols)*mask[..., None]

    # Large areas of oxide and sand, salt trails dragged to the rear, and pinprick impacts.
    cloud = field(lattice, pos, (.033, .071, .052), 6)
    scar = field(lattice, pos, (.0037, .049, .0056), 15)
    dot = field(lattice, pos, .0036, 25)
    stain = field(lattice, pos, .014, 37)
    grime = limit(.37 + .31*cloud + .42*stain + .31*dot)
    peel = limit((.78*scar + .93*dot + .48*stain + .38*cloud - .743)*1.61)
    body = is_a("ivory", "stone", "shale", "smoke", "carbon", "armour", "sand") + team
    dye((.23*grime + .51*peel)*body, (.345, .294, .259))
    dye(.44*limit(.97*scar + .71*dot - .65)*body, (.644, .586, .483))
    # Dirt in the porous tread is held in its recesses. The rubbed leading edges stay dark.
    tread = is_a("rubber", "bead", "block")
    pack = (.08 + .51*grime + .43*(1-occ))*tread
    dye(limit(pack), (.451, .356, .267))
    metal = is_a("steel", "iron", "heat", "rod", "brass", "lip", "gun")
    dye((.11 + .26*grime + .14*(1-occ))*metal, (.115, .092, .081))
    dye(.32*peel*metal, (.52, .47, .41))
    # Fine black ceramic and brake dust protect the value separation on the stealth fairings.
    ceramic = is_a("armour", "carbon", "smoke", "gun")
    dye(.37*ceramic, (.047, .065, .072))
    dye(.22*tread, (.047, .037, .031))
    dye(.126*is_a("shale", "steel", "lip"), (.095, .083, .067))
    # Streaked, coated glass darkens towards the sill, with light pooling on the crown.
    clear = is_a("lens", "mirror")
    y = pos[..., 1]
    crown = limit((pos[..., 2]-.135)*5.5)
    shade = limit(.81 - .39*crown + .12*cloud)
    dye(clear*shade, (.014, .042, .059))
    highlight = limit(1 - abs(y-.056 - abs(pos[..., 0])*.073)*80)
    dye(.26*clear*highlight, (.44, .67, .69))
    dye(clear*limit((.81-occ)*1.2)*grime, (.49, .359, .216))
    rough += (.13*grime-.21*peel)*body + .1*pack + .11*grime*metal
    metallic += .295*peel*body - .06*grime*metal
    return .087*pack + (.075*grime-.215*peel)*body + .057*metal*grime


def atlas_scale(names):
    if names & {"lamp", "tail", "signal", "lens", "team"}:
        return 1.24
    return .85 if names <= {"rubber", "bead", "block", "boot", "bore"} else 1.


def rocket(b, x, z, tip):
    # The armoured canister rides in two saddles with an open, soot-blackened mouth.
    with b.pose((x, 0, z)):
        b.lathe(["iron", "smoke", "lip", "carbon", "shale", "iron", "gun", "lip", "gun", "bore"],
                (0, 0), [(-6.07, .849), (-5.85, 1.046), (-3.47, 1.046), (-3.217, .981),
                         (.138, .981), (.219, .87), (tip-2.34, .87), (tip-2.123, 1.014),
                         (tip-.171, 1.014), (tip, .909), (tip, .771), (tip-1.621, .737)], 'y', n=16)
        b.disc("bore", (0, 0), .768, tip-1.72, tip-1.59, 'y', n=16)
        b.lathe(["heat", "gun", "bore"], (0, 0),
                [(-5.84, .98), (-6.313, .942), (-6.313, .744), (-6.233, .704)], 'y', n=16)
        b.disc("bore", (0, 0), .719, -6.241, -6.133, 'y', n=16)
        for y in (-4.612, -1.285, 2.612):
            b.disc("gun", (0, 0), 1.134, y, y+.422, "y", n=12, bevel=.062)
            b.box("iron", -.767, .767, y-.089, y+.532, -1.61, -.59, .04, .08)
        b.disc("brass", (0, 0), .904, 7.627, 8.058, 'y', n=16)
        b.disc("steel", (0, 0), 1.03, tip-.667, tip-.55, 'y', n=16)
        b.box("lip", -.214, .214, 3.023, 7.303, .764, .993, .033)
        b.box("stone", -.694, .694, -3.991, -1.289, .686, 1.183, .091, .201)
        for i in range(4):
            b.box("carbon", -.381, .381, -3.573+i*.532, -3.386+i*.532, 1.136, 1.205)
        for j in range(6):
            with b.pose(rot=math.tau*j/6, axis='Y'):
                b.box("bore", -.129, .129, tip-1.823, tip-.99, .954, 1.023)


def quad(kit, b):
    # Four balloon tyres and open wishbones around a short, low armoured tub.
    r, x, fore, aft = 3.708, 7.416, 4.197, -5.686
    z = r - .057
    sectioned(b, ["gun", "carbon", "iron", "iron", "shale"], [
        (-8.844, 3.394, 3.24, 5.103), (-7.813, 4.195, 1.903, 5.92), (-2.723, 4.526, 1.697, 6.489),
        (2.326, 4.647, 1.667, 5.904), (5.583, 4.23, 2.054, 5.84), (6.704, 3.061, 3.062, 5.143)
    ], .596, .072)
    # A saddle between the racks. Interleave glazing and a reinforced ceramic brow.
    sectioned(b, "gun", [(-5.076, 2.439, 5.137, 7.393), (-2.647, 2.329, 4.742, 8.37),
                          (.668, 2.246, 4.744, 7.551), (4.72, 1.995, 4.617, 5.73)], .527)
    sectioned(b, "lens", [(-2.024, 1.47, 6.858, 8.377), (.175, 1.436, 6.321, 7.984),
                           (3.718, 1.271, 5.821, 6.338)], .29, .039)
    sectioned(b, "stone", [(-5.989, 1.291, 5.626, 6.913), (-4.07, 1.732, 6.066, 8.073),
                            (-2.391, 1.63, 6.911, 8.566), (-1.596, 1.46, 7.259, 8.477)], .36, .053)
    sectioned(b, "ivory", [(2.84, 1.71, 3.703, 6.602), (5.493, 2.106, 2.863, 5.627),
                            (6.923, 1.834, 3.222, 4.973)], .304, .079)
    b.rod("gun", (-1.283, .161, 7.983), (1.283, .161, 7.983), .096)
    b.box("iron", -3.628, 3.628, 6.137, 7.104, 2.208, 2.811, .115, .303)
    b.box("gun", -1.636, 1.636, 6.731, 6.973, 3.084, 4.197, .056)
    for i in range(6):
        b.box("lip", -1.427+.493*i, -1.27+.493*i, 6.929, 7.064, 3.224, 4.127, .029)
    b.box("carbon", -2.327, 2.327, -8.67, -6.321, 4.24, 6.4, .144, .36)
    for i in range(5):
        b.box("boot", -1.998, 1.998, -8.313+.398*i, -8.091+.398*i, 6.284, 6.427)
    vent(b, 0, -8.797, 3.528, 4.027, .357, 7)
    for s, suffix in ((1, "R"), (-1, "L")):
        for i, y in enumerate((fore, aft)):
            tyre(kit, suffix+str(i), (s*x, y, z), r, 4.543)
        with b.pose(mirror=s):
            for i, y in enumerate((fore, aft)):
                with b.pose((x, y, z)):
                    b.disc("gun", (0, 0), .633, -3.605, -1.224, 'x')
                    for d in (-1, 1):
                        b.rod("iron", (-3.6, d*1.728, -1.045), (-1.875, d*.21, -.154), .28)
                        b.rod("gun", (-3.57, d*1.21, 1.044), (-1.9, d*.26, .081), .193)
                    damper(b, (-3.343, 0, 2.251), (-2.371, 0, -.304))
                    # Rolled eyebrows follow the tread. Twin cheek plates are pinned to the inboard beam.
                    arch(b, "carbon", r+.175, 4.912, -55, 55, .254, 11)
                    arch(b, "shale", r+.338, 4.69, -46, 48, .294, 10)
                    arch(b, "team", r+.563, 4.41, -38, 36, .141, 9)
                    arch(b, "band", r+.698, 4.381, -22, -15, .043, 1, .05)
                    # Sacrificial leading edge, separate from the thin enamel panel.
                    arch(b, "iron", r+.595, 4.304, 31, 42, .143, 2, .07)
                    arch(b, "stone", r+.697, 4.292, 35, 40, .061, 1, .07)
                    for a in (-26, 24):
                        with b.pose(rot=math.radians(a), axis="X"):
                            for dx in (-1.704, 1.704):
                                b.disc("iron", (dx, 0), .148, r+.586, r+.74, n=8)
                                b.disc("steel", (dx, 0), .081, r+.701, r+.789, n=6)
                    for dx in (1.36, 1.725):
                        with b.pose((dx, 0, 0)):
                            arch(b, "sand", r+.67, .197, -13, 14, .06, 3, .017)
                    b.plate("iron", [(-2.494, 1.77), (-1.621, 3.75), (1.24, 3.843),
                                    (2.364, 2.21), (1.728, 1.545)], -3.956, -2.352, 'x', .074)
                    b.plate("stone", [(-2.204, 2.146), (-1.013, 3.842), (.886, 4.081),
                                      (1.932, 2.927), (1.469, 2.13)], -3.524, -2.234, 'x', .05)
            b.rod("steel", (4.39, -5.369, 2.93), (4.527, 3.617, 2.613), .199)
            b.rod("gun", (4.743, -2.37, 3.685), (4.743, 1.574, 3.685), .161)
            b.plate("stone", [(-3.921, 4.131), (-2.783, 5.967), (.943, 5.927), (2.011, 4.293),
                              (-1.225, 2.881)], 4.136, 4.969, 'x', .107)
            for i in range(4):
                b.box("carbon", 4.861, 5.001, -1.746+i*.51, -1.478+i*.51, 4.212, 5.531, .055)
            b.plate("stone", [(3.926, 3.602), (5.026, 5.998), (6.392, 5.423),
                               (6.754, 3.379), (5.72, 2.614)], 1.624, 3.876, 'x', .084)
            b.box("gun", 2.36, 3.795, 6.331, 6.719, 3.937, 4.762, .104)
            b.box("lamp", 2.565, 3.608, 6.654, 6.793, 4.149, 4.566, .044)
            b.box("gun", 2.204, 3.971, -8.657, -7.816, 4.386, 5.826, .113, .137)
            b.box("tail", 2.511, 3.592, -8.767, -8.614, 4.957, 5.404, .044)
            jet(b, 2.996, -9.352, 3.641, .552)
            b.rod("lip", (1.339, -1.802, 8.381), (1.305, .136, 7.982), .121)
            b.rod("iron", (1.305, .136, 7.982), (1.081, 3.242, 6.623), .115)
            b.rod("brass", (2.31, 6.947, 2.67), (3.17, 7.24, 2.909), .129)
            b.box("iron", 3.659, 4.519, -3.147, -.883, 5.607, 6.526, .105, .17)
            b.box("team", 3.778, 4.36, -2.937, -1.244, 6.453, 6.579, .043)
            b.box("carbon", 1.985, 3.841, -5.881, 3.754, 5.372, 6.126, .124, .354)
            rocket(b, 2.798, 7.523, 10.688)
    return (2.798, 10.688, 7.523), (3.0865, 6.793, 4.3575), (3.0515, -8.767, 5.1805)


def design(key, brand):
    kit = Kit(key, FINISH, brand)
    b = kit.part("body")
    if key == "QUAD":
        muzzle, head, rear = quad(kit, b)
    else:
        stealth = key == "STEALTH_RAIDER"
        head = bike_gear(kit, b, key != "TRIKE", stealth)
        muzzle, rear = trike(b) if key == "TRIKE" else raider(b, stealth)
    kit.build()
    kit.texel_scale = atlas_scale
    kit.exposure = windwash
    kit.panel_finish = weather_scouts
    kit.preserve_material_ids = True
    sockets = {}
    for kind, (x, y, z), size in (("muzzle", muzzle, 1), ("light_head", head, .75), ("light_tail", rear, .53)):
        for i in range(2 if x else 1):
            name = f"fx_{kind}_{i}"
            at = ((-1 if i else 1)*x, y, z)
            if kind == "muzzle":
                flash_pair(kit, "body", i, at, 0.)
            else:
                kit.marker(name, at, "body")
            sockets[name] = (at, size)
    return kit, sockets


def preview(key, brand, lod=False):
    return design(key, brand)[0].root


def settings(key, sockets):
    lines = [f"[{key}]", f"anchor2d_dy = {3.3 if key == 'QUAD' else 2.8}"]
    for name, ((x, y, z), strength) in sockets.items():
        lines.append(f"anchor.{name} = {x/32:.6f} {z/32:.6f} {-y/32:.6f} {strength:g}")
    return "\n".join(lines) + "\n"


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="output pack root")
    parser.add_argument("--vehicle", choices=VEHICLES, type=str.upper, required=True)
    parser.add_argument("--work", type=Path, help="keep the atlas images under this directory")
    parser.add_argument("--samples", type=int, default=48)
    parser.add_argument("--bake-size", type=int, default=1536)
    parser.add_argument("--lod", type=float, default=.30)
    args = parser.parse_args(argv)
    if not 0 < args.lod < 1 or args.bake_size < 256 or args.samples < 1:
        parser.error("Use a positive sample count, atlas size >= 256 and a LOD ratio between 0 and 1.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit, sockets = design(args.vehicle, (.06, .192, .45, 1))
    out = args.out / "models/unit"
    out.mkdir(parents=True, exist_ok=True)
    work = (args.work or Path(bpy.app.tempdir)) / kit.key
    work.mkdir(parents=True, exist_ok=True)
    export(kit, out, work, args.bake_size, args.samples, args.lod, scale=.85, dust=1.16)
    (work / "models.ini").write_text(settings(kit.key, sockets), encoding="utf-8")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
