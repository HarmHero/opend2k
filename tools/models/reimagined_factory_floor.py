"""Reimagined production bays with retractable doors and two articulated machines.

blender -b --factory-startup --python-exit-code 1 --python tools/models/reimagined_factory_floor.py -- --house ATREIDES --out DIR
Add --light for the light factory. Add --halls to select the newer architecture for either size. Use --halls --delivery for the sliding floor and hanging load.
Add --twin-roofs to the latter light hall variant for the paired hangars.
"""
import math
import sys
from pathlib import Path

from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).resolve().parent))
import reimagined_heavy_factory_v3 as heavy
import reimagined_light_factory_v3 as light
from reimagined_factory import Site, run

# Factory frame. X across the doorway, -Y towards the apron. Each industrial
# manipulator has its own glTF pivot, built along +Z and posed in the renderer.
SQ = math.sqrt(.5)
LIVERY = (
    ("chalk", "porcelain", "silver", "azure", "strip"),
    ("smoke", "shade", "gunmetal", "wine", "sodium"),
    ("sand", "brass", "bronze", "aquamarine", "turquoise"),
    ("smoke", "brass", "bronze", "slate", "strip"),
    ("ochre", "bone", "tarnish", "slate", "strip"),
)


def shutter(site, panels=None, delivery=False):
    """External bifold canopy and two smaller gates. Park both pairs of leaves clear of traffic.

    The first node pivots on the building, the second on the moving knuckle.
    ModelRenderer uses the distance between bind pivots as the length of each
    leaf. The back plates face each other in the open pose, clear of the arch.
    """
    shell, trim, metal, glass, lamp = LIVERY[site.house]
    head, track, span = 36.4, 29.6, 9.97
    b = site.main
    with b.pose(heavy.CENTRE, rot=heavy.ANGLE):
        # Linear guides with crescent brackets, a roller track and travel stops.
        # Leave the end of the powered slide clear at full extension.
        cheek = 23.97 if delivery else 23.26
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.plate(metal, [(-30.87, 16.28), (-25.61, 16.28), (-22.41, 23.8), (-21.61, 35.2),
                                (-24.17, 37.46), (-28.84, 37.46), (-30.87, 35.3)], cheek, 24.79, "x", .09)
                b.box("panel", 22.97, 24.82, -30.01, -28.15, 16.39, 36.95, .1, .3)
                b.box("silver", 23.09, 23.47, -30.26, -29.72, 16.78, 35.96, .07)
                b.box(trim, 23.62, 24.58, -30.62, -29.83, 16.49, 36.83, .11)
                for z in (17.08, 34.18):
                    b.box("iron", 22.89, 24.93, -30.85, -28.55, z, z + .78, .09)
                    b.box(lamp, 23.29, 24.61, -31.01, -30.59, z + .19, z + .51)
                b.rod("iron", (21.71, -track, head), (24.92, -track, head), 1.01, n=14)
                b.rod("brass", (24.89, -track, head), (25.17, -track, head), .73, n=14)
                b.rod("panel", (25.14, -track, head), (25.32, -track, head), .34)
                # Outboard hinge pin on the cheek of the pier.
                b.rod("iron", (26.37, -36.52, 1.37), (26.37, -36.52, 16.05), .48, n=10)
                for z in (1.42, 13.99):
                    end = -36.01 if panels and s < 0 else -31.7
                    b.box(metal, 26.04, 28.36, -36.72, end, z, z + 1.83, .15, .41)
                    b.rod("brass", (26.37, -36.52, z), (26.37, -36.52, z + .34), .62)

        # A light coping over the lintel breaks the tall doors into two storeys.
        fascia = ("porcelain", "enamel", "enamel", "enamel", "ochre")[site.house]
        lip = ("ivory", "bone", "gold", "brass", "bone")[site.house]
        # The top leaf swings above the bearing. Undercut the projecting lip.
        b.box(fascia, -23.46, 23.46, -28.35, -25.82, 37.41, 40.2, .14, .61)
        b.box(fascia, -23.46, 23.46, -31.22, -27.91, 38.56, 40.54, .17, .9)
        b.box(lip, -23.67, 23.67, -31.39, -25.94, 40.39, 41.06, .12, .77)
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.box(metal, 22.53, 24.49, -30.59, -24.24, 37.18, 41.22, .16, .57)
                b.box(lip, 22.64, 24.31, -30.74, -25.16, 38.56, 41.08, .11, .33)
        # The band returns along the loading hall, above the inset doors.
        with b.pose((28.31, -.72, 0), rot=math.pi / 2):
            b.box(lip, -20.62, 20.09, -.81, 2.97, 32.87, 36.88, .22, .71)
            b.box(fascia, -20.32, 19.8, -1.11, 1.24, 33.37, 36.41, .15, .41)
            for x in (-19.33, -10.37, 10.36, 18.81):
                b.box(metal, x - .42, x + .42, -1.32, .27, 33.03, 36.78, .09)
        # A continuous head bearing between the two piers.
        b.box(shell, -22.74, 22.74, -29.72, -22.34, 36.12, 37.51, .12)
        b.rod("panel", (-22.31, -track, head), (22.31, -track, head), .42, n=10)

    for upper in (True, False):
        post = (0, -(track if upper else track + span), head)
        b = site.part("bay_header" if upper else "bay_visor", heavy.pos(*post))
        with b.pose(heavy.CENTRE, rot=heavy.ANGLE):
            with b.pose(post, rot=(-1 if upper else 1) * math.pi / 2, axis="X"):
                b.box("iron", -22.64, 22.64, -.71, -.081, -span + .09, -.12, .09, .2)
                b.box("panel", -22.41, 22.41, -.98, -.43, -9.34, -.39, .13)
                b.box(trim, -.31, .31, -1.5, -.8, -9.45, -.41, .085)
                b.box(metal, -22.62, 22.62, -1.38, -.22, -9.86, -9.09, .08, .27)
                for s in (-1, 1):
                    with b.pose(mirror=s):
                        b.box(shell, 16.64, 22.42, -1.4, -.52, -9.11, -.41, .16, .43)
                        b.box(trim, 19.8, 21.64, -1.63, -1.26, -9.03, -.56, .11)
                        for z in (-7.68, -6.31, -4.94, -3.57, -2.2):
                            b.box("gunmetal", 17.22, 19.12, -1.59, -1.31, z, z + .57)
                        if panels:
                            panels(b, site.house, upper, s)
                        elif upper:
                            for x in (4.11, 12.19):
                                b.box(shell, x - 3.84, x + 3.87, -1.21, -.81, -9.22, -.44, .14)
                                b.box("panel", x - 3.07, x + 3.06, -1.33, -1.14, -8.97, -.62, .081)
                                coloured = site.house in (1, 3) or (site.house == 0 and x < 5)
                                b.box(metal if coloured else trim, x - 2.71, x + 2.71, -1.54, -1.19, -8.71, -.93, .12, .28)
                                b.box("enamel" if coloured else shell, x - 2.26, x + 2.26, -1.71, -1.42, -8.27, -1.31, .08, .25)
                                for z in (-7.96, -2.03):
                                    b.box(metal, x - 1.38, x + 1.38, -1.79, -1.59, z, z + .21)
                                if site.house == 3:
                                    for d in (-2.26, 2.26):
                                        b.box("brass", x + d - .19, x + d + .19, -1.69, -1.47, -8.51, -1.06)
                        else:
                            for x in (4.11, 12.19):
                                b.box(shell, x - 3.81, x + 3.87, -1.29, -.83, -8.92, -.52, .13)
                                b.box("gap", x - 3.19, x + 3.19, -1.42, -1.13, -7.91, -1.68, .1)
                                b.box(metal, x - 3.01, x + 3.01, -1.57, -1.23, -7.59, -1.93, .08)
                                b.box(glass, x - 2.72, x + 2.72, -1.66, -1.45, -7.22, -2.18)
                                b.box(shell if site.house != 2 else trim, x - 2.47, x + 2.47, -1.71, -1.54, -6.82, -4.74, .11)
                                b.box("window" if site.house != 2 else "aquamarine", x - 2.49, x + 2.49, -1.69, -1.56, -4.39, -2.72)
                                b.box(lamp, x - 2.41, x + 2.41, -1.76, -1.59, -3.22, -2.69)
                                b.box("bronze", x - 2.93, x + 2.93, -1.86, -1.51, -2.18, -1.71, .08)
                        if upper:
                            # Bearing barrels are visible along the leading edge, even from above.
                            for x in (1.0, 9.16, 17.29):
                                b.rod(metal, (x, 0, -span), (x + 4.81, 0, -span), .53, n=10)
                                b.rod("brass", (x + .28, 0, -span), (x + .74, 0, -span), .61, n=10)
                            b.rod("iron", (21.74, 0, -span), (22.88, 0, -span), .89, n=12)
                            b.rod(trim, (22.82, 0, -span), (23.12, 0, -span), .57, n=12)
                        else:
                            b.rod("steel", (22.31, 0, -span), (23.65, 0, -span), .56)
                            b.box("enamel", .3, 21.9, -1.56, -1.16, -9.78, -9.33, .061)

    for s, suffix in ((-1, "l"), (1, "r")):
        for first in (True, False):
            x0, y0 = 26.37, -36.52 if first else -40.73
            name = "bay_jamb_" if first else "bay_return_"
            b = site.part(name + suffix, heavy.pos(s * x0, y0, 0))
            with b.pose(heavy.CENTRE, rot=heavy.ANGLE):
                with b.pose(mirror=s):
                    with b.pose((x0, y0, 0), rot=(1 if first else -1) * math.pi / 2):
                        b.box("iron", -4.17, -.08, -.34, -.045, 1.28, 16.11, .073)
                        b.box(shell, -4.04, -.26, -.56, -.18, 1.74, 15.61, .095, .23)
                        b.box(trim, -3.74, -.51, -.65, -.41, 14.19, 15.42, .067)
                        b.box(metal, -4.15, -.19, -.61, -.19, 1.56, 2.83, .082, .25)
                        b.box("panel", -3.61, -.66, -.66, -.36, 3.25, 13.9, .057)
                        if first:
                            for z in (3.85, 5.67, 7.49, 9.31, 11.13, 12.95):
                                b.box(trim, -3.2, -1.09, -.8, -.49, z, z + .49, .064)
                            for z in (2.47, 7.92, 13.37):
                                b.rod("brass", (-4.21, 0, z), (-4.21, 0, z + 1.67), .31)
                        else:
                            b.box("enamel", -3.17, -1.12, -.77, -.53, 3.61, 13.48, .081)
                            b.box(lamp, -2.68, -1.61, -.81, -.68, 8.86, 13.11)
                            b.box("steel", -4.19, -3.78, -.71, -.27, 1.91, 15.67, .061)


def slide(site, large, delivery=False):
    # The rail runs parallel to the launch path. The smaller transfer workshops
    # have a short recessed slide on the two service columns under the eave.
    socket = heavy.CENTRE if large else (0, 32, 0)
    angle = heavy.ANGLE if large else math.pi / 4
    wall = 25.65 if large else 11.59
    start, end = (7.94, 28.76) if large else (16.53, 37.61)
    b = site.main
    h = 11.38 if large else 7.37
    if large and delivery:
        # Inside the jamb, above the fully raised running gear.
        wall, h, start, end = 23.66, 19.47, 4.07, 25.52
    scale = 1 if large else .55
    with b.pose(socket, rot=angle):
        for s in (-1, 1):
            with b.pose(mirror=s):
                b.box("panel", wall, wall + 2.56, -end, -start, h - 2.31 * scale, h + 2.27 * scale, .12)
                for v in (-1, 1):
                    z = h + v * scale * 1.39
                    b.rod("silver", (wall + .07, -start, z), (wall + .07, -end, z), .18 * scale)
                for j in range(8):
                    y = -start - (end - start) * (j + .5) / 8
                    b.box("safety" if j % 4 == 0 else "steel", wall - .07, wall + .19, y - .42, y + .42,
                          h - .8 * scale, h + .8 * scale)


def gantry(site):
    """Twin roof falls and a lifting beam. Both park behind the rolled-up door."""
    def part(label):
        pivot = heavy.pos(0, -12.1, 33.14)
        item = site.part(label, pivot)
        item.transform = Matrix.Translation(pivot) @ Matrix.Rotation(heavy.ANGLE, 4, "Z")
        return item

    beam = part("bay_hoist")
    beam.box("boot", -2.54, 2.54, -1.68, 1.68, .01, .52, .085, .39)
    beam.box("iron", -3.64, 3.64, -1.09, 1.09, .43, 1.72, .11, .26)
    beam.box("safety", -3.79, 3.79, -1.19, 1.19, .53, 1.35, .067)
    beam.box("steel", -3.91, 3.91, -1.21, 1.21, 1.36, 1.74, .054)
    beam.box("gunmetal", -1.14, 1.14, -1.41, 1.41, .32, 1.92, .13)
    beam.box("strip", -.82, .82, -1.46, -1.23, .95, 1.34)
    cables = part("bay_cables")
    for s in (-1, 1):
        with beam.pose(mirror=s):
            for x in (1.59, 2.62):
                with beam.pose((x, -1.23, .94), rot=-.45, axis="Y"):
                    beam.box("panel", -.21, .21, -.047, .16, -.41, .41)
            beam.box("bronze", 3.12, 4.04, -.77, .77, 1.27, 2.49, .15)
            beam.disc("iron", (3.58, 1.91), .76, -.97, .97, "y", 12, .08)
            beam.disc("brass", (3.58, 1.91), .46, -1.11, 1.11, "y", 10)
            beam.disc("panel", (3.58, 1.91), .23, -1.17, 1.17, "y", 8)
        for j in (-1, 1):
            cables.disc("gunmetal", ((3.58 + j * .36) * s, 0), .116, 0, 1, n=6)
        cables.disc("silver", (s * 3.58, 0), .19, 0, .35, n=8)


def service_lift(site, large, delivery=False):
    """The parked platen and its rams disappear into a hatch in the floor."""
    depth = 17.7 if large else 31.7
    if delivery and not large:
        from reimagined_workshop import apron_travel
        depth -= apron_travel(site.house)
    scale = 1 if large else .51
    angle = heavy.ANGLE if large else math.pi / 4

    def lift_part(key, height):
        origin = heavy.pos(0, -depth, height) if large else (depth * SQ, 32 - depth * SQ, height)
        p = site.part(key, origin)
        p.transform = Matrix.Translation(origin) @ Matrix.Rotation(angle, 4, "Z")
        return p

    top = lift_part("bay_lift", .12 if delivery else 1.33)
    top.transform = top.transform @ Matrix.Scale(scale, 4)
    top.box("boot", -4.46, 4.46, -5.76, 5.76, -1.02, -.35, .10, .81)
    top.box("steel", -4.72, 4.72, -6.05, 6.05, -.68, -.18, .09, .92)
    top.box("iron", -4.08, 4.08, -5.76, 5.76, -.39, -.13, .06, .81)
    top.box("rubber", -2.72, 2.72, -4.27, 4.27, -.25, 0, .04, .36)
    for s in (-1, 1):
        with top.pose(mirror=s):
            top.box("safety", 3.12, 4.16, -4.74, 4.74, -.33, -.03, .06)
            for i in range(-2, 3):
                with top.pose((3.64, i*1.82, -.11), rot=-.45):
                    top.box("panel", -.57, .57, -.31, .31, -.08, .11)
            for t in (-1, 1):
                top.box("bronze", .58, 2.79, t * 5.19 - .36, t * 5.19 + .36, -.22, .02, .06)
                top.box("strip", 2.96, 3.75, t * 6.09 - .07, t * 6.09 + .07, -.5, -.26)

    posts = lift_part("bay_jacks", .12)
    posts.box("panel", -.89 * scale, .89 * scale, -3.4 * scale, 3.4 * scale, 0, 1)
    for x in (-2.52, 2.52):
        for y in (-3.82, 3.82):
            a = (x * scale, y * scale)
            posts.disc("silver", a, .65 * scale, 0, 1, n=10)
            posts.disc("bronze", a, .89 * scale, 0, .52, n=10)
            posts.disc("iron", a, 1.02 * scale, 0, .24, n=10)


def bearing(b, z, r, w):
    b.disc("panel", (0, z), r, -w, w, "y", 12, .17)
    for sign in (-1, 1):
        a = w * sign
        for mat, size, e in (("bronze", .77, .12), ("silver", .61, .26), ("gunmetal", .46, .33)):
            b.disc(mat, (0, z), r * size, a - sign * .07, a + sign * e, "y", 10)
        b.disc("ochre", (0, z), r * .27, a + sign * .28, a + sign * .41, "y", 6)


def link(b, length, second):
    # Ball-jointed castings, bronze bushes, hydraulic return line and a bright
    # inspection mark on the outer face. The pivot axis faces the doorway.
    w, r = (.93, 1.41) if second else (1.21, 1.68)
    far = length - 1.24
    b.plate("gunmetal", [(-w, .24), (w, .24), (w * .72, far + 1.17), (-w * .73, far + 1.17)], -.83, .83, "y", .083)
    b.plate("safety", [(-w, 1.07), (.29, .46), (w + .28, 1.27), (w + .24, far - .87), (.26, far + .14),
                       (-w * .85, far - .51)], -1.02, .99, "y", .15)
    for s in (-1, 1):
        b.box("panel", -.48, .58, .92 * s, 1.09 * s, 2.26, far - 1.11, .069)
        b.box("ochre", -.28, .36, 1.01 * s, 1.16 * s, 2.62, far - 1.38)
        for k in range(2):
            z = far - 2.75 + k * .67
            with b.pose((0, 0, z), rot=-.25, axis="Y"):
                b.box("ivory", -w * .81, .81 * w, s * .97, s * 1.18, -.14, .14)
    b.rod("bronze", (-w - .32, 0, 1.11), (-w - .32, 0, 5.34), .46)
    b.rod("silver", (-w - .32, 0, 4.94), (-w * .7, 0, far + .6), .29)
    b.rod("rubber", (w + .33, .24, 1.26), (w + .46, .24, far - .42), .17, n=6)
    b.rod("rubber", (w + .46, .24, far - .42), (.38, .24, length - .26), .17, n=6)
    bearing(b, 0, r, 1.22 if second else 1.38)


def robot(site, large, low_rail=False):
    scale = 1 if large else .55
    # Park each rigid mesh down a vertical channel behind the rails. The engine
    # poses the links independently with a common, unscaled joint frame.
    for sign, side in ((-1, "l"), (1, "r")):
        def make(name, depth):
            x = sign * (28.51 if large else 13.41)
            origin = heavy.pos(x, -depth, 2.52) if large else ((x + depth) * SQ, 32 + (x - depth) * SQ, 1.92)
            p = site.part("bay_" + name + "_" + side, origin)
            p.transform = Matrix.Translation(origin) @ Matrix.Scale(scale, 4)
            return p

        base = make("car", 25.11)
        base.box("boot", -1.04, 1.04, -2.37, 2.36, -1.91, 1.94, .19, .23)
        base.box("shade", -1.24, 1.26, -1.86, 1.86, -1.63, 1.68, .14, .34)
        base.disc("bronze", (0, 0), 1.65, -1.79, 1.79, "x", 12, .11)
        base.disc("iron", (0, 0), 1.36, -2.08, 2.08, "x", 12)
        if low_rail:
            with base.pose(mirror=sign):
                base.box("panel", .91, 4.16, -1.47, 1.47, -3.76, -.61, .15, .29)
                base.box("bronze", 2.08, 4.19, -1.53, 1.53, -4.51, -3.61, .107, .19)
                base.box("iron", 2.39, 3.86, -1.71, 1.71, -4.54, -3.92, .09)
        link(make("arm", 16.91), 10.36, False)
        link(make("link", 20.86), 9.83, True)

        b = make("wrist", 13.27)
        bearing(b, 0, 1.22, .96)
        b.lathe(
            ["gunmetal", "safety", "safety", "bronze", "panel", "silver", "copper", "ice"], (0, 0),
            [(.28, .86), (1.26, 1.17), (1.88, 1.17), (2.31, .87), (2.72, .87),
             (3.13, .57), (3.97, .44), (4.72, .22), (4.92, .16)], n=10)
        b.box("ice", -.51, .51, -1.22, -.8, 1.44, 1.76)
        for j in (-1, 1):
            # Two independent sliding fingers. The tip peeks out beyond the guards.
            p = make("jaw" + str(int(j > 0)), 19.13 if j > 0 else 21.67)
            with p.pose(mirror=j):
                p.box("panel", .7, 1.56, -.55, .55, 1.42, 2.65, .072)
                p.plate("silver", [(1.13, 2.53), (1.54, 2.07), (1.68, 3.32), (.83, 4.52), (.57, 4.41),
                                   (1.17, 3.14)], -.27, .27, "y", .081)
                p.box("bronze", .62, 1.09, -.34, .34, 3.94, 4.47, .049)


def design(house=0, tint=(.062, .194, .46, 1), large=True, halls=False, delivery=False, twin_roofs=False):
    if twin_roofs and (large or not halls or not delivery):
        raise ValueError("The paired hangars need --light --halls --delivery")
    site = Site(house, "HEAVY" if large else "LIGHT", tint)
    if delivery and not halls:
        raise ValueError("The sliding deck needs a workshop built with --halls")
    if delivery:
        # The narrow lamps and smoked covers inside the lift well are
        # sheltered from the blowing sand that coats the exposed hatches.
        site.paints = dict(site.paints, shaft=("13191d", .87, .04, "glass"),
                           slideway=("3b4244", .59, .29, "glass"),
                           seal=("1a1818", .73, .08, "glass"))
    if large:
        if halls:
            from reimagined_hall_gates import panels
            from reimagined_halls import build

            build(site, delivery)
            shutter(site, panels, delivery)
        else:
            (heavy.atreides, heavy.forge, heavy.ordos, heavy.forge, heavy.mercenary)[house](site)
            shutter(site)
        gantry(site)
    elif halls:
        from reimagined_light_halls import build

        build(site, delivery, twin_roofs=twin_roofs)
    else:
        (light.atreides, light.harkonnen, light.ordos)[house](site)
    low_rail = halls and not large
    if not low_rail:
        slide(site, large, delivery)
    if delivery:
        import reimagined_workshop as workshop
        workshop.deck(site, large)
        if twin_roofs:
            from reimagined_twin_roofs import apron_lip
            apron_lip(site)
        if not large:
            workshop.light_hoist(site)
    service_lift(site, large, delivery)
    robot(site, large, low_rail)
    site.build()
    if twin_roofs:
        from reimagined_twin_roofs import pin_markings
        pin_markings(site)
    site.isolated_ao = [obj for key, obj in site.objs.items() if key and key.startswith("bay_")]
    return site


if __name__ == "__main__":
    large = "--light" not in sys.argv
    if not large:
        sys.argv.remove("--light")
    halls = "--halls" in sys.argv
    if halls:
        sys.argv.remove("--halls")
    delivery = "--delivery" in sys.argv
    if delivery:
        sys.argv.remove("--delivery")
    twin = "--twin-roofs" in sys.argv
    if twin:
        sys.argv.remove("--twin-roofs")
    ratios = (.18, .171, .155, .159, .148) if large else (.274, .252, .24)
    if halls:
        ratios = (.136, .139, .129, .139, .152) if large else (.207, .184, .166)
    if delivery:
        # Preserve the thin well bed and budget the rest of the mesh for distance.
        ratios = (.127, .131, .119, .13, .14) if large else (.128, .14, .116)
    if twin:
        ratios = (.155, .155, .171)
    run(lambda house: design(house, large=large, halls=halls, delivery=delivery, twin_roofs=twin),
        heavy=large, lod_ratios=ratios)
