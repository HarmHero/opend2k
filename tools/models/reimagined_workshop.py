"""Recessed service deck and tool guides for the production buildings.

The section in front of the smaller hall is a sliding apron. Its platform,
floor and guide rails share one carriage translation. The two inner leaves
lower onto rails under the outer carriers before the side wells open.
"""
import math

from mathutils import Matrix

import reimagined_heavy_factory_v3 as heavy
from reimagined_industrial import rect


def apron_travel(house):
    """Distance from the parked sill of each small hall to its service stop."""
    return (1.82, 8.86, 4.36)[house]


def ledge(part, notch, material, x0, x1, y0, y1, base, top, bevel=0, corner=0):
    """Keep the left rail and the floor leaves out of the empty north-west cell."""
    # In the heavy factory frame the free corner is x > 16 sqrt(2) + abs(y).
    # Make the two sides separate convex plates so even the distant mesh
    # cannot triangulate across the rebate.
    stop = 22.26
    if not notch or x1 <= stop + max(0, y0, -y1):
        part.box(material, x0, x1, y0, y1, base, top, bevel, corner)
        return
    outline = rect(x0, x1, y0, y1, corner)
    for sign in (-1, 1):
        points = outline
        for plane in (lambda x, y: sign * y, lambda x, y: stop + sign * y - x):
            clipped = []
            if not points:
                break
            prev = points[-1]
            a = plane(*prev)
            for point in points:
                b = plane(*point)
                if a * b < 0:
                    clipped.append(tuple(p + (q - p) * a / (a - b) for p, q in zip(prev, point)))
                if b >= 0:
                    clipped.append(point)
                prev, a = point, b
            points = clipped
        if len(points) >= 3:
            part.plate(material, points, base, top, bevel=bevel)


def deck(site, large):
    centre = heavy.CENTRE if large else (0, 32, 0)
    angle = heavy.ANGLE if large else math.pi / 4
    park = 0 if large else apron_travel(site.house)
    half = 10.77 if large else 5.51
    edge = 24.36 if large else 11.28
    near = -38.62 if large else -36.24
    far = 17.56 if large else -9.83
    level = .87 if large else .71
    width = far - near
    lamp = ("ice", "sodium", "turquoise", "sodium", "strip")[site.house]
    finish = ("copper", "bronze", "brass", "bronze", "brass")[site.house]

    def part(label):
        item = site.part(label, centre)
        item.transform = (Matrix.Translation(centre) @ Matrix.Rotation(angle, 4, "Z")
                          @ Matrix.Translation((0, park, 0)))
        return item

    tray = part("bay_apron")
    with site.base.pose(centre, rot=angle):
        g = site.base
        if large:
            g.plate("boot", [(-26.58, -36.57), (-22.81, -40.32), (22.46, -40.32),
                             (26.87, -36.69), (26.87, 21.87), (-21.54, 21.87),
                             (-21.54, -6.31), (-26.58, -11.38)], .019, .123)
            g.box("marl", -20.57, 22.05, 17.61, 21.66, .05, .61)
            g.box("limestone", -21.85, 21.85, -40.33, -38.66, .08, .73, .044, .36)
            g.box("chalk", -20.7, 20.7, -40.33, -39.06, .65, .81)
        else:
            g.box("boot", -14.41, 14.41, -9.91, .21, .03, .15, .06, .79)
        for side in (-1, 1):
            with g.pose(mirror=side):
                if large:
                    ledge(g, side < 0, "iron", 24.43, 26.65, -36.31, 16.9, .06, .58, .12, .43)
                    ledge(g, side < 0, "silver", 24.49, 25.18, -36.25, 16.61, .49, .85)
                else:
                    g.box("panel", 11.36, 14.36, -24.44, -3.72, .07, .42, .06, .45)
                    g.box("iron", 11.45, 12.59, -24.25, -3.84, .39, .68)
                    g.box("silver", 11.66, 12.04, -24.26, -4.06, .61, .71)
    # The dark well bed occludes the stowed lift. The two lines of lamps
    # inside it are visible only while its covers are apart.
    with tray.pose(mirror=-1):
        ledge(tray, large, "shaft", -edge, edge, near, far, .13, .224, .018, .41)
    seams = 9 if large else 6
    for side, suffix in ((-1, "l"), (1, "r")):
        leaf = part("bay_floor_" + suffix)
        outer = part("bay_rack_" + suffix)
        with leaf.pose(mirror=side), outer.pose(mirror=side), tray.pose(mirror=side):
            notch = large and side < 0
            for x in (half * .61, half * 1.41):
                tray.box("slideway", x - .57, x + .57, near + .27, far - .27, .205, .298)
                for j in range(seams):
                    y = near + width * (j + .28) / seams
                    tray.box(lamp, x - .25, x + .25, y, y + width * .41 / seams, .29, .317)
            for x in (half - .48, edge - .49):
                ledge(tray, notch, "slideway", x - .43, x + .43, near + .19, far - .18, .199, .281)
            # Ballast and side tracks. Narrow painted reveals make the
            # direction of travel readable even when the work lamp is off.
            for mesh, x0, x1 in ((leaf, .033, half - .032), (outer, half + .037, edge)):
                ledge(mesh, notch, "boot", x0, x1, near, far, level - .15, level - .06, .016, .13)
                for j in range(seams):
                    t = near + j * width / seams
                    face = ("steel" if j % 3 else "panel") if large else ("paving" if j % 3 else "paver")
                    ledge(mesh, notch, face, x0 + .05, x1 - .04,
                          t + .056, t + width / seams - .043, level - .082, level - .011, .018, .06)
            leaf.box("seal", .081, .56, near + .14, far - .12, level - .038, level + .018)
            leaf.box("iron", half - .75, half - .13, near + .14, far - .12, level - .036, level + .021)
            for i in range(seams):
                t = near + (i + .12) * width / seams
                leaf.box("safety" if i % 2 else "chalk", .59, 1.12, t, t + 1.14, level - .04, level + .019)
            x = .5 * (half + edge)
            outer.box("iron", x - 1.21, x + 1.21, near + .17, far - .11, level - .076, level + .021)
            for i in range(seams * 2):
                t = near + (i + .14) * width / (2 * seams)
                outer.box("seal", x - .93, x + .93, t, t + width / (3.4 * seams), level, level + .037)
            ledge(outer, notch, finish, edge - .66, edge - .12, near + .29, far - .13, level - .06, level + .024)
            for k in range(3):
                y = near + 1.49 * k + .45
                outer.box("safety", edge - 1.41, edge - .83, y, y + .95, level - .03, level + .04)
            if not large:
                # The forward section of the rail slides back under its
                # fixed mounting bracket with the end of the apron.
                tray.box("iron", 12.79, 14.43, -33.63, -15.75, .445, .86, .044, .24)
                tray.box("panel", 13.02, 14.34, -30.44, -28.49, .76, 1.32, .063, .19)
                tray.rod(finish, (13.73, -29.36, 1.06), (15.31, -35.83, 5.35), .45)
                tray.box("panel", 14.58, 16.08, -36.81, -16.21, 5.27, 5.62, .057)
                tray.rod("silver", (14.84, -36.77, 5.58), (14.84, -16.23, 5.58), .154)
                for j in range(8):
                    y = -35.81 + j * 2.64
                    tray.box("safety" if j % 3 == 0 else "steel", 15.29, 15.91, y, y + .51, 5.56, 5.71)
                tray.box("panel", 11.33, 14.52, -33.63, -24.51 - park, .08, .47, .05, .24)
                tray.box("silver", 12.95, 13.42, -33.29, -16.13, .82, .91)


def light_hoist(site):
    """Short lifting shoe beneath the entry arch, suspended on two falls."""
    h = math.sqrt(.5)
    origin = (27.7 * h, 32 - 27.7 * h, 14.15)

    def kit(name):
        item = site.part(name, origin)
        item.transform = Matrix.Translation(origin) @ Matrix.Rotation(math.pi / 4, 4, "Z")
        return item

    b, cables = kit("bay_hoist"), kit("bay_cables")
    b.box("rubber", -1.72, 1.72, -1.03, 1.03, .03, .26, .046)
    b.box("iron", -2.29, 2.29, -.71, .71, .23, .92, .08, .32)
    b.box("safety", -2.32, 2.32, -.74, .74, .35, .76)
    b.box("strip", -.46, .46, -.81, -.72, .39, .66)
    for side in (-1, 1):
        a = (side * 1.96, 0)
        cables.disc("silver", a, .115, 0, 1, n=8)
        cables.disc("steel", a, .18, 0, .35, n=8)
        b.disc("iron", a, .45, .68, 1.08, n=10, bevel=.052)
