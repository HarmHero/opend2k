"""Reimagined light production halls. Use reimagined_factory_floor.py --light --halls.

The diagonal service lane is fixed to the outlet used by the game. A canopy
spans the assembly station. The workshop coordinates follow the floor rig
with the positive X axis across the gate and negative Y towards the exit.
"""
from math import atan2, cos, pi, sin, sqrt, tau

from reimagined_factory import louvres
from reimagined_sand import Sand

Q = sqrt(.5)
BAY = (0, 32, 0)
HALF = pi / 4


def mix(a, b, t):
    return a + (b - a) * t


def sweep(b, point, mat, start, end, side, far, bottom, top, steps=12, widths=1, radius=0):
    """Closed panel between two curves with a rolled lip along each edge."""
    def ring(u):
        xs = [i / widths for i in range(widths + 1)]
        if radius:
            xs = sorted(set(xs + [.056, .944]))
        result = []
        for v in xs:
            x, y, z = point(u, mix(side, far, v))
            h = z + top - (radius if v in (0, 1) else 0)
            result.append((x, y, h))
        for v in reversed(xs):
            x, y, z = point(u, mix(side, far, v))
            result.append((x, y, z + bottom))
        return result

    b.loft(mat, [ring(mix(start, end, j / steps)) for j in range(steps + 1)])


def bulb(b, centre, z, r, skin, collar, height=1.0, count=16, base=.18):
    """A pressure vessel with a retaining strap, a broad neck and a valve plate."""
    b.disc("boot", centre, .72 * r, base, z - .39 * r * height, n=count, bevel=.17)
    b.disc(collar, centre, .81 * r, z - .73 * r * height, z - .56 * r * height, n=count)
    b.lathe(skin, centre, [(z + r * height * sin(t), r * cos(t)) for t in
                           (-.94, -.66, -.36, 0, .35, .63, .87, 1.14, 1.32)], n=count)
    b.disc(collar, centre, r * 1.018, z - r * .043, z + r * .043, n=count)
    top = z + r * height * .963
    b.disc("panel", centre, r * .29, top - .08, top + .14, n=10)
    b.disc(collar, centre, r * .177, top + .1, top + .31, n=8)


def spurs(site, east, south=True):
    """Stone laid against the feet of the frame. Leave the south-east corner open."""
    b = site.base
    rows = ([(31, 40, 4.7, 7.1), (37.36, 43.8, 5.63, 18.39), (40.31, 36.87, 3.37, 8.85),
             (38, 34.51, 2.96, 4.2), (42.37, 44.13, 3.54, 18.86), (33.4, 37, 5.2, 8.6),
             (34, 44, 4.2, 12.62), (28, 41, 2.71, 3.3), (35.2, 34.45, 4.4, 5.2),
             (31.7, 32.25, 3.45, 4.83), (42.06, 39.4, 1.94, 6.19)] if east else [])
    end = len(rows)
    rows += [
        [(-41.5, -14.6, 4.4, 4.4), (-37.47, -13.49, 3.32, 4.53), (-32, -17.64, 4.6, 4.67),
         (-23, -17.1, 4.2, 2.5), (-15.8, -14.04, 3.8, 2.55), (-9.1, -11.2, 3.7, 2.43)],
        [(-30.8, -15.9, 3.5, 3.1), (-23, -15.5, 4.2, 3.7), (-12.7, -16.6, 4.1, 4.17),
         (-8.35, -19.86, 4.41, 5.61), (-4.44, -19.43, 4.13, 5.37)],
        [(-26, -17.1, 3.7, 4.6), (-21, -16.9, 3.8, 4.8), (-15, -15.8, 4.21, 3.1),
         (-8.74, -17.38, 4.14, 3.12)],
    ][site.house]
    if not south:
        rows = rows[:end]
    # Stratified stone around each footing. Break up long edges with
    # discontinuous shelves and chips, clustered along the base.
    from random import Random
    noise = Random(749 + site.house)
    for j, (x, y, r, h) in enumerate(rows):
        if j >= end:
            h *= .73 if x < -30 else .82
            r *= 1.09
        warm = j < end or (site.house == 1 and x < -16)
        rock = ("sandstone" if j % 3 else "caprock") if warm else "limestone"
        if j < end:
            y += 4.64 if y < 39 else .0
            h *= .94 if y > 42 else .86
            # The end of the outcrop climbs towards the outer buttress.
            # Thin the shelf nearest the vault and leave an uneven saddle.
            if j in (1, 4, 6):
                h *= (.89 if j == 1 else .79 if j == 6 else .96)
                r *= .91
            if j == 4:
                x += .58
            rock = "sunstone" if j % 3 else "mesa"
            if j in (3, 7, 8, 9):
                r *= .69
        body = "redstone" if j < end else "ochre_stone" if warm else "fawn"
        # A shallow scree slope unites the loose slabs with the ground. Its
        # inner edge sits below the plinth, clear of the service lane.
        bound = 47.95 - 1.24 * r
        saddle = (min(bound, max(-bound, x)), min(bound, y + .33 * r), 0)
        with b.pose(saddle, rot=.63 if j < end else -.19):
            edge = [(-1.14, -.4), (-.72, -.83), (.15, -1.14), (.85, -.77),
                    (1.11, -.23), (.87, .73), (-.62, .83), (-1.09, .39)]
            b.loft(["basalt", "talus"], [
                [(r * a * size, r * c * size, max(.018, r * z * (1 + .21 * c))) for a, c in edge]
                for size, z in ((1.02, .0), (.97, .052), (.46, .39))])
        for k in range(4):
            radius = r * (1 if k == 0 else noise.uniform(.17, .46))
            height = h * (1 if k == 0 else noise.uniform(.22, .58))
            u = min(47 - radius, max(-47 + radius, x + (0 if not k else r * noise.uniform(-.94, .94))))
            v = y + (0 if k == 0 else noise.uniform(-.78, .7) * r)
            v = min(47 - radius * .89, v)
            sides = noise.choice([6, 7, 9])
            phase = noise.random()
            pts = []
            for n in range(sides):
                t = (n + phase + noise.uniform(-.22, .22)) * tau / sides
                pts.append((radius * cos(t) * noise.uniform(.72, 1.08),
                            radius * sin(t) * noise.uniform(.43, .96)))
            faces = []
            ledge = .77 if j < end and height > 13 else .49
            for z, size, offset in [(.0, 1, 0), (.26, 1.04, .06), (.54, .91, -.03),
                                    (.78, .81, -.096), (.84, .73, -.087), (1, ledge, -.1)]:
                faces.append([(u + x0 * size + offset * radius, v + y0 * size,
                               .026 + height * z * (1 + x0 / radius * .093 + noise.uniform(-.025, .024)))
                              for x0, y0 in pts])
            if not south and site.house == 2 and height > 4.:
                from reimagined_ordos_hangar import outcrop
                faces = outcrop(faces, u, v, radius, height)
            cap = "mica" if warm and (j + k) % 7 == 2 else rock
            b.loft(["basalt" if warm else "umber", body, rock, "talus", body if k == 2 else cap], faces)
    # Keep the pebbles in staggered groups, with dust accumulating towards
    # the edge of the sand bank. Never put them across a moving deck.
    for x, y, r, _ in rows:
        for i in range(6):
            extent = noise.uniform(.28, 1.04)
            centre = (max(-46, min(46, x + r * noise.uniform(-1.12, .91))),
                      y - r * noise.uniform(.39, 1.08), 0)
            with b.pose(centre, rot=noise.uniform(-.83, .91)):
                b.loft(["basalt", "talus" if i % 2 else "sandstone"], [
                    [(a * extent * size, c * extent * size, .016 + z * extent * (1 + c * .26))
                     for a, c in ((-.81, -.12), (-.41, -.58), (.57, -.45), (1, .2), (.14, .49), (-.77, .39))]
                    for z, size in ((0, 1.11), (.354, .91), (.54, .48))])


def apron(site, delivery, twin_roofs=False):
    """Recessed roadbed. The dust lip stops at the end of the service rails."""
    b, g = site.main, site.base
    trim, lit = [("copper", "ice"), ("bronze", "sodium"), ("brass", "turquoise")][site.house]
    if not delivery:
        with g.pose(BAY, rot=HALF):
            # A low ramp meets the sand before the unoccupied part of the tile.
            outline = [(-15, -29.8), (-9.8, -36.24), (9.67, -36.24), (14.8, -29.89),
                       (14.8, -6.4), (8, .3), (-13, .3), (-15, -2.3)]
            g.plate("boot", outline, .035, .46, bevel=.084)
            g.plate("road", [(x * .986, y * .995) for x, y in outline], .42, .61, bevel=.065)
            for i in range(6):
                y = -35.79 + 5.89 * i
                g.box("road" if i % 2 else "tread", -10.36, 10.36, y, y + 6.18, .54, .69, .045, .18)
            for side in (-1, 1):
                with g.pose(mirror=side):
                    g.box("tread", 4.15, 7.78, -35.94, -4.74, .62, .715)
                    g.box("iron", 10.45, 11.18, -33.76, -4.8, .49, .715)
                    g.box("silver", 10.56, 10.9, -33.22, -4.9, .69, .741)
                    for i in range(7):
                        y = -31.91 + 4.02 * i
                        g.box("gap", 11.55, 13.95, y, y + 3.92, .53, .68)
                        for j in range(3):
                            t = y + .12 + j * 1.29
                            g.box("panel", 11.66, 13.9, t, t + .74, .65, .73)
                        g.box("safety" if i % 3 == 0 else "bone", 9.17, 9.76, y, y + 1.41, .68, .731)
                    for k in range(2):
                        with g.pose((2.1, -35.64 + 1.65 * k, .718), rot=.37):
                            g.box("chalk", -1.79, 1.79, -.194, .194, -.06, .013)
    with b.pose(BAY, rot=HALF):
        limit = 25.27 if delivery else 29.93
        # Clear the return stroke of the diagonal rail on the paired hangars.
        inset = 1.98 if twin_roofs else 0.
        for side in (-1, 1):
            with b.pose((side * inset, 0, 0), mirror=side):
                # The tool elbow swings behind its rail. Carry the roof on
                # outriggers outside that arc with a free span over the lane.
                b.box("boot", 14.78, 19.89, -limit, -3.76, .07, 1.6, .18, .66)
                b.box("keel", 14.97, 19.8, -limit + .21, -4.2, 1.1, 4.75, .19, .45)
                b.box("iron", 14.76, 19.97, -limit - .13, -4.2, 4.04, 4.96, .14, .26)
                for i in range(3 if delivery else 4):
                    a = -limit + .09 + i * 6.28
                    b.box("boot", 14.63, 15.18, a, a + 5.87, 1.42, 3.67, .08)
                    b.box(trim, 14.54, 14.84, a + .17, a + 5.68, 3.02, 3.48)
                    if i % 2 == 0:
                        b.box(lit, 14.5, 14.71, a + .62, a + 3.39, 2.58, 2.91)
                for d in (15.41, limit - .32):
                    b.box("iron", 15.06, 18.59, -d - .44, -d + .44, 4.41, 5.12, .07)
                    b.box("panel", 15.26, 17.68, -d - .71, -d + .71, 3.8, 5.22, .084)
                    b.box(lit, 16.19, 16.98, -d - .8, -d - .56, 4.65, 5.24)
                if not delivery:
                    # Recessed guide on the ledge, below the wrist's return path.
                    b.rod(trim, (15.31, -29.36, 1.06), (15.31, -35.83, 4.85), .49)
                    b.box("panel", 14.58, 16.08, -36.81, -16.21, 4.78, 5.13, .057)
                    b.rod("silver", (14.84, -36.77, 5.07), (14.84, -16.23, 5.07), .154)
                    for j in range(8):
                        y = -35.81 + j * 2.64
                        b.box("safety" if j % 3 == 0 else "steel", 15.29, 15.91, y, y + .51, 5.06, 5.21)
    for x, depth, z in ((-10.9, 19, 5.9), (10.7, 22.8, 4.6), (-10.9, 34, 4.4), (10.3, 31.7, 9)):
        site.anchor("weld", ((depth + x) * Q, 32 + (x - depth) * Q, z), .84)
    if twin_roofs:
        # A ceiling lamp would project its halo through the low arch.
        from reimagined_twin_roofs import gallery_lights
        for point, size in gallery_lights(site.house):
            site.anchor("light", point, size)
    else:
        for x in (-8, 8):
            site.anchor("light", ((29 + x) * Q, 32 + (x - 29) * Q, 16.03), .74)
    if twin_roofs and site.house == 0:
        from reimagined_house_hangars import sandstone
        for i, ledge in enumerate(sandstone()):
            g.loft(["basalt", "redstone", "mesa", "redstone", "sunstone",
                    "mesa", "sunstone" if i % 3 else "mica"], ledge)
    else:
        spurs(site, site.house != 1, south=not twin_roofs)


def vault_clearance(curve):
    """Lift only the ribs crossing the diagonal drive-through at the back."""
    def roof(u, v):
        x, y, z = curve(u, v)
        # The underside carries the gutter and two deep light rails. Roll
        # their load into the side walls beyond the vehicle's shoulders.
        blend = min(1., max(0., (x + y - 5.41) / 8.86))
        blend *= min(1., max(0., (60.13 - x - y) / 9.26))
        z += blend * blend * (3 - 2 * blend) * .5 * (16.71 - z + sqrt((16.71 - z)**2 + 1.29))
        return x, y, z
    return roof


def vault(outside, inside, crown, bow=0, flare=0):
    """Sweep a barrel between two splayed spring lines. The centre of the rib
    describes an ellipse in elevation. Its projection may bow over the gable.
    """
    def roof(u, v):
        span = .5 - .5 * cos(pi * u)
        arc = sin(pi * u)
        a = [mix(x, y, v) for x, y in zip(*outside)]
        b = [mix(x, y, v) for x, y in zip(*inside)]
        x, y, z = (mix(i, j, span) for i, j in zip(a, b))
        x += flare * arc * sin(v * pi)
        y -= bow * arc * (1 - v) ** 2
        rise = mix(*crown, v) - .5 * (a[2] + b[2])
        z += rise * arc + .48 * sin(v * pi)
        return x, y, z
    return vault_clearance(roof)


def siding(b, fn, u, v, w, h, metal, infill):
    for mat, s, base, top in (("keel", 1.12, -.18, .38), (metal, 1, .32, .67), (infill, .8, .63, .78)):
        sweep(b, fn, mat, u - w * s, u + w * s, v - h * s, v + h * s, base, top, 3, 2, .049)


def channel(b, west, east, edge, trim):
    """The two independent barrels drain into a deep, open box gutter."""
    def joint(u, v):
        a, c = west(1, v), east(0, v)
        x, y, z = (mix(i, j, u) for i, j in zip(a, c))
        return x, y, z - .96
    sweep(b, joint, "boot", -.08, 1.08, .002, .999, -1.02, .17, 4, 8)
    sweep(b, joint, "soot", -.04, .36, .002, .999, -1.73, -.56, 3, 8)
    sweep(b, joint, "gap", .023, .978, -.022, 1.02, -.79, .29, 3, 8)
    for i in range(10):
        v = .009 + .099 * i
        sweep(b, joint, "soot", .14, .86, v, v + .088, .27, .6, 2)
        sweep(b, joint, edge, .19, .81, v, v + .011, .38, .82, 2)
    for u in (-.021, .876):
        sweep(b, joint, edge, u, u + .156, -.037, 1.031, -.91, 1.17, 2, 8)
        sweep(b, joint, trim, u + .031, u + .126, -.026, 1.021, .97, 1.35, 2, 8)


def soffit(b, roof, edge, lamp, lined=False):
    """Segmented tie beams with recessed lights following the entry arch."""
    if not lined:
        sweep(b, roof, "soot", 0, 1, .003, .997, -2.13, -.26, 22, 4)
    for k in range(4):
        v = .076 + .29 * k
        sweep(b, roof, edge, .01, .99, v - .019, v + .019, -2.33, -1.84, 19)
        for t in (.279, .616):
            sweep(b, roof, "deep", t, t + .106, v - .024, v + .024, -2.46, -2.19, 4)
            sweep(b, roof, lamp, t + .01, t + .096, v - .011, v + .011, -2.51, -2.41, 4)
    for u in (.0, .962):
        sweep(b, roof, edge, u, u + .038, .0, 1, -2.18, -.07, 2, 7)


def supports(site, roof, trim, lamp):
    """Tie the eave into the footings beyond the sweep of the service arms."""
    b = site.main
    offset = (.34, .33, .38)[site.house]
    for end, sockets in ((.046, (.031,)), (.955, (offset, .74))):
        for v in sockets:
            x, y, z = roof(end, v)
            # Keep each upright beyond the knuckle of the stowed arm.
            if end > .5:
                delta = max(0, .5 * (57.93 - x - y))
                if delta > .51:
                    b.rod(trim, (x, y, z - 1.41), (x + delta, y + delta, z - 2.51), 1.05)
                    b.rod("iron", (x, y, z - 1.73), (x + delta, y + delta, z - 3.04), .51)
                x, y = x + delta, y + delta
            with b.pose((x, y, 0), rot=HALF):
                b.box("soot", -1.36, 1.36, -1.21, 1.61, .19, z - .84, .19, .29)
                b.box("iron", -1.62, 1.62, -1.54, 1.87, .21, 5.12, .17, .57)
                b.box(trim, -.87, .87, -1.5, .76, 4.94, z - 1.27, .12, .26)
                b.box("deep", -.68, .68, -1.68, -1.38, 6.12, z - 3.16, .08, .17)
                b.box(lamp, -.33, .33, -1.72, -1.46, 6.51, z - 3.57, .08)
                b.box("keel", -1.66, 1.48, -1.27, 1.73, z - 3.26, z - .77, .12, .26)
                b.box(trim, -1.63, 1.63, -1.45, 1.91, z - 2.98, z - 2.39, .07, .27)
    # A cantilevered footing couples the end post to the ledge. Leave an
    # uninterrupted slot on its inside face for the shoulder bearing.
    with b.pose(BAY, rot=HALF):
        reach = (24.92, 26.89, 27.1)[site.house]
        if site.house == 2:
            # Low, flared shoe outside the slide. It braces the far
            # springing and projects slightly beyond the retracted rail.
            b.box("boot", 16.23, 18.63, -30.18, -23.31, .02, 1.21, .12, .48)
            b.box("old_brass", 16.48, 18.41, -29.82, -23.83, .92, 1.81, .12, .51)
            for i in range(3):
                t = 25.49 + 1.56 * i
                b.box("brass", 16.54, 18.15, -t, -t + .42, 1.63, 2.01, .083)
        b.box("boot", 17.45, 21.21, -reach, -6.31, .052, .96, .14, .74)
        for i in range(3):
            y = -reach + 1.07 + 5.61 * i
            h = 2.8 + 1.63 * i
            b.box("old_brass" if site.house == 2 else "keel", 17.89, 21.47, y - .92, y + 5.28, .76, h,
                  .16, .53)
            b.box(trim, 18.06, 21.69, y - .76, y + 5.11, h - .51, h + .14, .14, .61)
            b.box("soot", 21.23, 21.62, y + .14, y + 3.78, 1.41, h - .9, .06)
    if site.house:
        # Ribbed cheek on the far jamb stays behind the travelling shoulder.
        with b.pose(BAY, rot=HALF):
            for i in range(4):
                t = 3.52 + i * 4.56
                h = 12.39 - i * .29
                b.box("keel", 20.09, 21.18, -t - 4.64, -t, .17, h, .13)
                b.box("oxide", 20.81, 21.44, -t - 4.44, -t - .23, .79, h - 1.14, .16, .51)
                b.box(trim, 19.83, 21.35, -t - .25, -t + .19, 1.63, h + .61, .095)
                b.box("soot", 20.96, 21.67, -t - 3.92, -t - .58, 4.61, h - 2.17, .086)
                b.box(lamp, 21.44, 21.73, -t - 3.62, -t - 1.05, h - 3.47, h - 3.11)
    # Stop the return at the edge of the diagonal tunnel.
    for i in range(9, 14):
        def section(u):
            x, y, z = roof(u, .959)
            return [(x, y, .21), (x, y + 2.15, .21), (x, y + 2.15, z - .87), (x, y, z - .87)]
        b.loft("soot" if i % 2 == 0 else "keel", [section(i / 14), section((i + 1) / 14)])
    for i in (3, 4):
        x, y, z = roof((1 + i) / 6, .959)
        b.box("iron", x - .59, x + .59, y - .12, y + 2.61, .45, z - 1.79, .085)
        b.box(trim, x - .31, x + .31, y + 2.41, y + 2.8, 3.11, z - 3.37, .06)


def bulkhead(b, roof, skin, trim, lamp, back=False):
    """Fill the arch with stepped plates. Set the plant access back under the rim."""
    v = .892 if back else .061
    for i in range(7 if back else 12):
        def section(u):
            x, y, z = roof(u, v)
            return [(x, y, .13), (x, y + 3.32, .13), (x, y + 3.32, z - .95), (x, y, z - .95)]
        b.loft("soot", [section(i / 12), section((i + 1) / 12)])
    if back:
        return
    for i in range(5):
        a, c = (i + .226) / 5.5, (i + 1.18) / 5.5
        xa, ya, za = roof(a, v)
        xb, yb, zb = roof(c, v)
        with b.pose(((xa + xb) * .5, (ya + yb) * .5, 0), rot=atan2(yb - ya, xb - xa)):
            w, h = .485 * sqrt((xa - xb) ** 2 + (ya - yb) ** 2), min(za, zb) - 1.72
            b.box("boot", -w, w, -.66, 2.4, .11, 1.66, .095, .18)
            b.box(skin, -w, w, -.52, 1.83, 1.47, h, .086, .24)
            if h > 5.9:
                louvres(b, .0, -.62, (h + .78) * .5, w * 1.65, (h - 3.56) * .83, 5, trim)
                b.box(lamp, -.6 * w, w * .6, -.71, -.34, h - 1.27, h - .87)


def band(b, fn, v, width, body, trim, rise=.5):
    sweep(b, fn, "soot", .001, .999, v - width * 1.24, v + width * 1.24, -.86, .25, 21)
    sweep(b, fn, body, .001, .999, v - width, v + width, -.55, rise, 21, 2, .111)
    sweep(b, fn, trim, .002, .998, v - width * .31, v + width * .31, rise - .21, rise + .16, 21)


def porcelain(site, west, east):
    b = site.main
    # Deep blue reveals and narrow ceramic facets running over both crowns.
    west_colours = (("linen", "chalk", "bone", "travertine", "fawn"),
                    ("bone", "travertine", "linen", "fawn", "fawn"),
                    ("linen", "linen", "travertine", "earth", "deep_blue"))
    east_colours = (("ivory", "linen", "parchment", "travertine", "keel"),
                    ("glacier", "sand", "kiln", "oxide", "kiln"),
                    ("bone", "earth", "keel", "kiln", "old_iron"))
    for roof, courses in ((west, west_colours), (east, east_colours)):
        soffit(b, roof, "umber", "strip", lined=True)
        for j in range(3):
            start, end = j / 3 + .024, (j + 1) / 3 - .021
            for i, (a, c) in enumerate(((.008, .22), (.226, .424), (.429, .605),
                                         (.611, .772), (.779, .994))):
                skin = courses[j][i]
                # Break the dark liner at the same joints as the ceramic.
                # A continuous liner can cut diagonally through a shallow
                # panel after the reduction for distant views.
                sweep(b, roof, "umber", a - .009, c + .009, j / 3 - .004, (j + 1) / 3 + .004,
                      -2.13, -.89, 5, 2)
                sweep(b, roof, skin, a, c, start, end, -1.02, .19, 6, 3, .104)
            for u in (.314, .701):
                x, y, z = roof(u, end - .031)
                b.disc("bronze", (x, y), .266, z - .13, z + .37, n=7)
            if roof is west:
                # The air holes sit near the low gutter. Leave the smooth
                # ceramic faces of the prominent forward sails uninterrupted.
                for i in range(5):
                    u = .145 + .015 * i
                    sweep(b, roof, "keel", u, u + .009, start + .074, end - .156, .02, .34, 1, 3)
            else:
                for i in range(4):
                    u = .639 + .016 * i
                    sweep(b, roof, "umber", u, u + .008, start + .08, end - .08, .02, .31, 1, 3)
        for i in range(4):
            band(b, roof, i / 3, .018, "umber", "bronze" if i else "ivory", .52)
    # Narrow service wall, stepped cast shoes and clips under the western lip.
    for j in range(9):
        def wall(d):
            x, y, z = west(.056, d)
            return [(x, y, .12), (x + 2.19, y, .12), (x + 2.19, y, z - .62), (x, y, z - .62)]
        a = j / 9
        b.loft("umber" if j % 3 else "earth", [wall(a), wall(a + .112)])
        x, y, z = west(.046, a + .055)
        with b.pose((x, y, .0), rot=.29):
            b.box("bronze", -.37, 1.49, -.48, .48, .18, z - .41, .079)
            b.box("oxide", -.57, 1.61, -.86, .86, .06, 1.3, .11, .26)
    for j in range(3):
        a = j / 3 + .03
        sweep(b, west, "bronze", .035, .071, a, a + .27, -.47, .33, 2, 4)
        for u in (.413, .607):
            for v in (a + .019, a + .25):
                sweep(b, west, "umber", u - .011, u + .011, v, v + .011, .04, .34, 2)
                sweep(b, west, "rivet", u - .008, u + .008, v, v + .007, .31, .46, 2)
    # Inclined inset gutters turn up around the outermost blade.
    for j in range(2):
        v = .306 + .337 * j
        sweep(b, west, "bronze", .16, .838, v - .023, v + .005, -.03, .49, 16, 2, .107)
        sweep(b, west, "glacier", .297, .795, v - .009, v + .029, .15, .71, 16, 3, .071)
        # Access clips sit proud of the enamel seam along the arch.
        for u in (.281, .461, .654, .788):
            sweep(b, west, "bronze", u, u + .018, v - .046, v + .054, .16, .78, 2, 3, .081)
            sweep(b, west, "ivory", u + .002, u + .014, v - .022, v + .041, .72, .87, 2, 2, .058)
    for i in range(3):
        a = .033 + i / 3
        siding(b, east, .113, a + (.087 if i == 0 else .138), .091, .124, "ivory", "glacier")
        sweep(b, east, "skyblue", .197, .218, a + .014, a + .228, .16, .49, 2, 3, .089)
    # A shallow ceramic cornice bridges the upper return of the intake.
    # The centre gutter is still open below it, between the two crowns.
    def coping(u, v):
        x, y, z = east(.164, v)
        edge = 1 - u
        flare = sin(pi * min(1., v * 1.21))
        return (x - (3.47 + flare) * edge, y + (.46 - 1.68 * flare) * edge,
                z + 1.59 * sin(1.91 * u) - .87 * edge)
    for j in range(3):
        a = .16 + .247 * j
        sweep(b, coping, "umber", -.056, 1, a - .009, a + .249, -2.91, .21, 6, 4)
        sweep(b, coping, "ivory" if j < 2 else "travertine", -.059, .98, a, a + .237, -.49, .49, 8, 4, .11)
        sweep(b, coping, "glacier" if j < 2 else "bluewash", -.061, .249, a - .005, a + .236, -.87, .63, 2, 4, .068)
        sweep(b, coping, "bronze", .05, .976, a - .018, a + .009, -.79, .63, 7, 2, .085)
        for u in (.29, .806):
            sweep(b, coping, "bronze", u, u + .068, a + .019, a + .044, .24, .62, 1, 2, .04)
            sweep(b, coping, "silver", u + .01, u + .051, a + .026, a + .039, .56, .71, 1, 1)
    sweep(b, coping, "skyblue", .117, .893, .147, .181, -.36, .697, 7, 2, .086)
    siding(b, east, .412, .58, .027, .113, "bronze", "deep_blue")
    for j in range(3):
        v = j / 3 + .024
        # The rib turns into a light-blue blade along the ridge of the collector.
        sweep(b, west, "umber", .848, .997, v, v + .283, -.49, .31, 5, 5, .15)
        sweep(b, west, ("skyblue", "glacier", "earth")[j], .77, .977, v + .016, v + .269,
              .21, .71, 8, 4, .14)
        sweep(b, west, "bluewash" if j < 2 else "umber", .761, .859, v + .034, v + .241,
              .57, .88, 4, 4, .057)
    for v in (.372, .678):
        sweep(b, west, "skyblue", .008, .139, v, v + .21, -.17, .49, 4, 4, .07)
    # Two curved branches meet on a plenum above the gutter. Leave the drain
    # visible in the fork and the slotted air returns exposed underneath.
    x, y = -6.21, 14.68
    with b.pose((x, y, 0), rot=.264):
        # Clear the vehicle envelope even if the distance mesh joins
        # the two bottom bevels with a single straight edge.
        b.box("umber", -2.04, 4.93, -3.58, 3.32, 14.16, 18.42, .41, .83)
        b.box("deep_blue", -2.11, 4.39, -2.72, 2.75, 17.44, 18.76, .23, .59)
        b.box("rivet", -1.86, 3.98, -1.99, 2.23, 18.31, 18.91, .13, .32)
        b.box("gap", -1.66, 3.64, -1.78, 2.08, 18.8, 19.01, .08, .31)
        for j in range(5):
            u = -1.34 + j * 1.014
            b.box("skyblue", u, u + .56, -1.47, 1.69, 18.61, 19.38, .08, .15)
    # A saddle over the confluence, with the inspection louvres still
    # exposed along the west edge. Leave the drain visible between the tips.
    def saddle(u, v):
        half = 1.6 + .93 * u + .33 * sin(pi * u)
        return (x + 2.71 + 4.65 * u, y + .24 + half * (2 * v - 1),
                19.25 + .96 * u + .43 * sin(pi * u) + .57 * sin(pi * v))
    sweep(b, saddle, "deep_blue", .0, 1, .0, 1, -2.71, .31, 5, 6, .132)
    sweep(b, saddle, "glacier", .037, .966, .072, .928, .16, .69, 6, 6, .101)
    for i in range(2):
        def shield(u, v):
            sign = 1 if i else -1
            width = (v - .5) * (4.26 + 1.13 * sin(pi * u))
            return (x + (9.94 if i else 10.02) * u - sign * width * .22,
                    y + sign * (1.72 + (7.51 if i else 7.07) * u) + width,
                    18.18 + (2.77 if i else .89) * u + .65 * sin(pi * u) + .62 * sin(pi * v))
        sweep(b, shield, "umber", .0, 1, .0, 1, -4.27, .29, 10, 4, .22)
        sweep(b, shield, "deep_blue", .051, .993, .017, .983, -1.62, .43, 10, 5, .15)
        sweep(b, shield, "glacier", .126, .929, .061, .937, .19, .87, 10, 5, .19)
        for u in (.127, .859):
            sweep(b, shield, "bronze", u, u + .042, .028, .951, .6, .981, 1, 5, .054)
            sweep(b, shield, "rivet", u + .016, u + .034, .034, .918, .89, 1.06, 1, 5)
        for u in (.209, .78):
            for v in (.11, .835):
                sweep(b, shield, "rivet", u, u + .049, v, v + .048, .74, .994, 1)
        for u in (.937, .982):
            sweep(b, shield, "skyblue", u, u + .029, .089, .912, .17, .664, 1, 5, .062)
    for j in range(2):
        a = .124 + j * .333
        for n in range(5):
            u = .708 + .022 * n
            sweep(b, west, "gap", u, u + .008, a, a + .107, .03, .38, 1, 2)
    for i in range(3):
        a = i / 3 + .011
        # The tips step back on the intake, from a rounded forward hood to a short aft lip.
        t = .995 - .049 * i
        sweep(b, east, "kiln" if i == 2 else "patina", .717, t, a, a + .309, -.24, .47, 8, 4, .18)
        sweep(b, east, "umber", t - .034, t, a, a + .309, .02, .75, 2, 4)
        sweep(b, east, "skyblue", t - .029, t - .006, a + .03, a + .26, .65, .81, 2, 4)
        for k in range(4):
            v = a + .049 + k * .058
            sweep(b, east, "gap", .748, .851, v, v + .029, .21, .71, 3)
            sweep(b, east, "bronze", .749, .861, v + .024, v + .041, .47, .83, 3)
    # Duct closing ribs support the entry lintel at both ends.
    for u in (.111, .848):
        for v in (.084, .894):
            x, y, h = east(u, v)
            b.disc("copper", (x, y), .51, h - .18, h + .81, n=8)
    bulkhead(b, west, "fawn", "umber", "ice", True)
    bulkhead(b, west, "fawn", "umber", "ice")
    # A short rolled lip finishes the long forward seam. Open up the
    # space under the high side so the circular pump stands clear.
    def nose(u, v):
        x, y, z = west(u, 0)
        bend = sin(.5 * pi * v)
        flare = 1 - cos(.5 * pi * v)
        return x + bend * .41, y - (2.86 - 1.94 * u) * bend, z - min(z - 1.63, 2.47 + 1.36 * u) * flare
    sweep(b, nose, "umber", .014, .995, .0, 1, -1.63, -.44, 14, 9)
    for i in range(4):
        a = .016 + i * .243
        sweep(b, nose, "chalk" if i < 3 else "bone", a, a + .238, .029, .991, -.51, .16, 6, 8, .09)
        # A curved lip protects the floor vent, with a folded seam
        # between the upper ceramic shield and the removable lower panels.
        sweep(b, nose, "linen", a + .008, a + .227, .606, .956, -.27, .32, 5, 5, .07)
        sweep(b, nose, "ivory", a + .006, a + .23, .589, .619, .04, .42, 4)
        for u in (a + .028, a + .201):
            sweep(b, nose, "umber", u, u + .015, .658, .692, .11, .38, 1)
    sweep(b, nose, "glacier", .25, .887, .089, .541, .049, .59, 18, 4)
    sweep(b, nose, "glacier", .716, .931, .131, .734, .049, .60, 6, 7, .116)
    sweep(b, nose, "skyblue", .291, .962, .45, .658, .15, .647, 18, 2)
    sweep(b, nose, "enamel", .012, .089, .201, .949, .14, .44, 3, 6)
    for i in range(4):
        u = .205 + i * .174
        sweep(b, nose, "bronze", u, u + .027, .763, .96, .07, .42, 1, 4)
    sweep(b, nose, "bronze", .037, .982, .956, 1., -1.51, .25, 17, 2)
    for i in range(5):
        u = .706 + .04 * i
        sweep(b, nose, "umber", u, u + .023, .532, .747, .025, .59, 1, 4)
        sweep(b, nose, "ice", u, u + .023, .551, .589, .43, .64, 1, 2)


def receiving_bay(site, twin_roofs=False):
    """A ribbed service gallery over the rear half of the vehicle lane."""
    b = site.main
    trim, light = (("copper", "ice"), ("rivet", "sodium"), ("old_brass", "turquoise"))[site.house]
    with b.pose(BAY, rot=HALF):
        # A roll-up service hatch reaches almost all the way to the back
        # edge of the occupied cells. The short end wraps round a pier.
        b.box("keel", -13.2, 7.79, 13.86, 14.51, .11, 14.91, .095, .24)
        b.box(trim, 7.74, 8.86, 13.52, 13.69, .1, 14.28)
        b.box("keel", 11.84, 12.26, 7.5, 10.11, .13, 14.43, .088)
        for i in range(8):
            z = .31 + 1.65 * i
            b.box("oxide", -11.94, 7.91, 13.68, 14.48, z, z + 1.5, .091)
            b.box(trim, -11.89, 7.8, 14.35, 14.61, z + .11, z + .39, .061)
        for x in (-12.45, -2.08, 7.34):
            b.box("iron", x - .56, x + .56, 13.67, 14.69, .1, 14.14, .12)
            b.box(light, x - .19, x + .19, 14.51, 14.75, 4.1, 7.45)
        for side in (-1, 1):
            with b.pose(mirror=side):
                length = 8.53 if side == 1 else 13.98
                b.box("keel", 12.02, 13.91, -4.7, length, .17, 15.07, .19, .37)
                for i in range(3):
                    d = -3.76 + i * 5.34
                    b.box(trim, 11.84, 14.08, d, d + .67, .18, 14.96, .06)
                    b.box(light, 11.74, 12.11, d + .18, d + .46, 8.32, 11.83)
        # Recess the liner under the shallow rear ledge. At distance its
        # dark top can otherwise show through the ledge's reduced bevel.
        recessed = twin_roofs and site.house == 2
        b.plate("soot", [(-14.21, -6.31), (13.81, -6.31), (13.81, 8.54),
                         (7.47, 14.86), (-13.72, 14.86)], 14.17, 14.92 if recessed else 15.13)
        for d in (-4.2, 2.8, 9.84):
            b.box(trim, -12.41, 12.11, d, d + .42, 13.94, 14.52, .064)
    # Fill the two rebates beyond the portal. The roller shutter leaves
    # a personnel entrance beneath the short end of the cooling plant.
    b.plate("boot", [(-34.2, 25.87), (-12.93, 25.87), (-15.42, 28.64),
                     (-27.81, 42.39), (-34.2, 42.39)], .11, 8.51)
    b.plate("keel", [(18.83, 30.2), (25.1, 30.2), (25.1, 33.25),
                     (13.62, 39.84), (9.99, 39.84)], 6.03 if twin_roofs else .16, 11.71)
    b.box("keel", -17.32, 11.35, 32.39, 43.27, 14.43, 15.15, .12, 1.21)
    for i in range(3):
        x = i * 9.43 - 17.12
        b.box(trim, x, x + 9.49, 42.29, 43.47, 14.36, 15.24, .085)
        b.box(light, x + 2.61, x + 6.93, 43.36, 43.54, 14.69, 14.89)


def rear(site, steel=False, twin=False):
    """Separate low plant rooms leave a valley between the tower and the pipework."""
    b = site.main
    lamp = "sodium" if steel else "ice"
    trim = "rivet" if steel else "copper"
    b.box("boot", -39.13, -27.82, 32.57, 43.22, .092, 2.71, .18, 1.71)
    # A recessed access step separates the pressure bottles from the
    # upright cooling block. Run the grille down to the lower landing.
    b.box("keel", -39.7, -28.42, 32.48, 42.39, 1.99, 8.16, .21, 1.51)
    with b.pose((-33.2, 42.51, .02), rot=pi):
        b.box("oxide", -4.81, 4.81, -.12, 1.46, 1.5, 8.38, .12, .48)
        louvres(b, 0, -.22, 4.53, 7.64, 4.01, 6, trim)
        b.box(lamp, -2.4, 2.4, -.29, .32, 7.01, 7.38)
    # Recessed cooling plant in the saddle at the back.
    for r, h0, h1, mat in ((15.08, 14.08, 14.68, "keel"), (14.84, 14.63, 15.26, trim),
                            (14.6, 15.01, 17.45, "soot"), (14.02, 16.93, 18.32, "oxide" if steel else "kiln")):
        points = [(-2 + r * cos(i * pi / 16), 31.7 + r * sin(i * pi / 16)) for i in range(17)]
        b.plate(mat, points, h0, h1, bevel=.124)
    site.fan(-7.74, 39.84, 18.38, 4.44, "keel", trim, 8)
    with b.pose((-.62, -1.62 if steel else -1.06, -2.94 if steel else -1.73)):
        b.box("soot", 1.36, 10.26, 34.21, 43.1, 17.12, 23.44, .42, 1.32)
        b.box(trim, 1.08, 10.49, 34.15, 43.24, 22.54, 23.94, .13, 1.3)
        b.box("old_iron", 1.66, 9.91, 34.57, 42.78, 23.77, 24.44, .16, 1.12)
        b.box("gap", 3.04, 7.85, 35.06, 42.33, 24.32, 24.67, .11, .44)
        for x in (2.12, 8.5):
            b.box(lamp, x, x + .59, 36.2, 40.89, 24.32, 24.59)
        for j in range(3):
            b.box("rivet", 10.11, 10.57, 35.52, 41.98, 16.66 + j * 2.14, 17.76 + j * 2.14, .09)
    site.anchor("light", (5.08, 41.71 if steel else 42.27, 17.86 if steel else 19.07), .67)
    if steel:
        middle = (-22.34, 33.62, 12.26, 3.72) if twin else (-25.78, 29.09, 11.69, 3.72)
        for x, y, z, r in ((-35.16, 39.13, 13.86, 4.59), middle, (-39.58, 27.1, 8.74, 4.19)):
            bulb(b, (x, y), z, r, "coal", "bronze", .97)
            b.disc("red", (x, y), .45, z + r + .07, z + r + .33, n=8)
        b.disc("kiln", (-30.71, 37.14), 2.67, 8.14, 14.75, n=14, bevel=.24)
        b.disc("bronze", (-30.71, 37.14), 2.76, 14.31, 15.18, n=14, bevel=.15)
        b.disc("gap", (-30.71, 37.14), 2.14, 14.93, 15.27, n=14, bevel=.09)
        # Induction manifold below the two stacks.
        pos = (-44., 11.12) if twin else (-41.78, 14.17)
        b.disc("soot", pos, 3.77, .19, 6.49, n=14, bevel=.286)
        b.disc("bronze", pos, 3.79, 6.21, 6.81, n=14, bevel=.12)
        b.disc("kiln", pos, 3.13, 6.46, 7.21, n=14)
        return
    for j in range(5):
        x = -14.91 + j * 2.58
        b.box("soot", x, x + 2.31, 32.03, 35.12, 18.02, 18.54, .071, .21)
        for i in range(3):
            b.box("iron", x + .24, x + 2.11, 32.36 + .84 * i, 32.79 + .84 * i, 18.47, 18.77, .077)
    tanks = ((-25.24, 33.52, 3.38), (-18.68, 35.8, 2.27)) if twin else (
        (-23.69, 28.64, 3.66), (-19.56, 29.45, 3.88))
    for x, y, r in tanks:
        bulb(b, (x, y), 12.21, r, "bone", "umber", .98)
        for k in range(4):
            t = pi * .25 * k
            with b.pose((x, y, 12.21), rot=t):
                for a in range(6):
                    def joint(u):
                        return (r * cos(u), 0, .98 * r * sin(u))
                    b.rod("bronze", joint(a * pi / 6), joint((a + 1) * pi / 6), .101, n=5)
    b.box("keel", -18.76, -12.56, 37.17, 44.12, 14.05, 15.98, .21, .94)
    louvres(b, -15.68, 37.52, 15.03, 5.81, 1.49, 3, "umber")
    for x, y, z, r in ((-37.17, 37.54, 19.47, 3.21), (-31.72, 33.12, 19.4, 2.91)):
        site.flue(x, y, z, r, 8.8, "chalk", "ash")
        b.lathe(["silver", "chalk", "linen", "silver"], (x, y),
                [(z - 6.73, r * .93), (z - 6.38, r), (z - 4.12, r * .984),
                 (z - 2.43, r * .968), (z - 2.3, r * .907)], n=18)
        b.lathe(["ivory", "chalk", "silver", "soot", "deep"], (x, y),
                [(z - 1.51, r), (z - .17, r * 1.058), (z + .09, r * 1.026),
                 (z + .12, r * .692), (z - .91, r * .683)], n=18, loop=True)
        # A lower row of pale refractory shields wraps the flue barrel,
        # with thin expansion gaps around the inspection collar.
        for i in range(10):
            with b.pose((x, y, z), rot=i * tau / 10):
                b.box("chalk" if i % 4 else "linen", -.275 * r, .275 * r, -1.02 * r, -.81 * r,
                      -9.32, -6.79, .085, .105)
    for x in (-37, -32.86):
        for i in range(3):
            b.disc("iron", (x, 42.97), .68, 4, 11.53 + i * .38, n=8)
            x += 1.66
    vents = ((-42.96, 26.36, 12.23), (-34.7, 28.32, 13.3)) if twin else (
        (-42.04, 22.67, 10.32), (-34.7, 27.1, 13.3))
    for x, y, h in vents:
        b.disc("umber", (x, y), 2.66, .32, h - 1.2, n=12)
        b.disc("glacier" if x < -40 else "bluewash", (x, y), 2.81, h - 7.24, h - .66, n=12)
        b.disc("ivory", (x, y), 2.89, h - 6.95, h - 6.55, n=12)
        b.lathe(["glacier" if x < -40 else "bone", "ivory", "chalk", "ash", "soot", "deep"], (x, y),
                [(h - .75, 2.85), (h + 1.49, 2.87), (h + 1.88, 2.58), (h + 1.88, 1.98),
                 (h + 1.52, 1.84), (h - .63, 1.67)], n=16, loop=True)
        b.disc("deep", (x, y), 1.76, h - .71, h - .36, n=16)
    # Guard the service deck on its two accessible sides.
    for x in (-38.5, -33.4, -28.93):
        b.disc("iron", (x, 42.33), .135, 7.92, 9.61, n=6)
    for z in (8.59, 9.59):
        b.rod("bronze", (-38.63, 42.33, z), (-28.86, 42.33, z), .121, n=6)


def pump(site, steel):
    b = site.main
    x, y = (-7.81, -10.98) if steel else (-8.98, -8.46)
    cap, ring = ("kiln", "rivet") if steel else ("old_iron", "deep_blue")
    b.lathe(["boot", "iron", "oxide", "rivet", "keel", ring, cap, cap], (x, y),
            [(.02, 6.05), (.88, 6.05), (1.66, 5.57), (5.66, 5.57), (6.12, 5.86),
             (6.46, 5.71), (6.76, 5.59), (7.94, 5.26), (8.75, 4.19)], n=20)
    for i in range(14):
        with b.pose((x, y, 0), rot=i * tau / 14):
            b.box("bronze", -.22, .22, -5.84, -5.09, 1.7, 5.75, .071)
            b.box("deep", -.68, .68, -5.68, -5.11, 2.74, 4.91)
    b.disc("enamel" if steel else "deep_blue", (x, y), 3.99 if steel else 3.31, 8.59, 9.02, n=14, bevel=.12)
    if not steel:
        b.lathe(["deep_blue"] * 3, (x, y), [(3.94, 5.79), (4.11, 5.91), (5.5, 5.91), (5.63, 5.79)], n=20)
    b.disc("steel", (x, y), 1.02, 8.98, 9.21, n=10)
    for i in range(2):
        sx = x - 1.27 + i * 2.54
        b.rod("bronze", (sx, y + 3.1, 4.35), (sx, -3.69, 4.35), .73)


def atreides(site):
    def west(u, v):
        # Three splayed ceramic sails sweep up from the low rock footing.
        # Each rib has a shallow shoulder, a long rising run and a short,
        # much steeper return into the valley between the two arches.
        span = .5 - .5 * cos(pi * u)
        arc = sin(pi * u)
        x = mix(-32.71 - 11.31 * v + .91 * sin(pi * v), 3.45 - 11.68 * v, span)
        x -= 1.15 * arc * sin(v * pi)
        y = mix(-15.27 + 39.43 * v, -1.72 + 33.04 * v, span)
        y -= arc * (4.11 - 3.58 * v)
        z = mix(3.87 + 1.64 * v, 10.54 + 2.78 * v, span)
        z += arc * (.106 + 1.46 * span) * (7.84 - 3.76 * v)
        turn = span * (1 - span) ** 2 * 6.75
        y -= turn * (4.32 + .75 * v)
        z -= turn * (2.43 - 1.34 * v)
        # Splay the leading blade over the footing, then tighten the
        # spacing as the rear pair climbs towards the flue gallery.
        y += (5.12 * sin(pi * v) + 2.78 * v - 1.66 - 1.28 * cos(v * pi)) * (1 - span)
        y += 1.73 * arc * sin(pi * v)
        return x, y, z

    east = vault(((7.01, -3.34, 13.61), (-4.03, 32.74, 14.68)),
                 ((36.3, 17.11, 12.68), (26.78, 32.17, 12.84)), (22.52, 19.07), 2.58, -1.57)
    west = vault_clearance(west)
    supports(site, east, "copper", "ice")
    porcelain(site, west, east)
    channel(site.main, west, east, "ash", "glacier")
    rear(site)
    pump(site, False)


def lozenge(b, roof, u, v, w=.074, h=.102, finish="enamel"):
    """Access door, with a raised sill, piano hinge and a latch at the far end."""
    def lid(s, t):
        return roof(u + w * (.571 * s + .429 * t), v + h * (.429 * s - .571 * t))
    for mat, extent, floor, top in (("gap", 1.1, -.66, .39), ("iron", 1.02, .28, .59),
                                    ("kiln", .91, .54, .74), (finish, .834, .69, .86)):
        sweep(b, lid, mat, -extent, extent, -extent, extent, floor, top, 4, 3, .047)
    for j in range(3):
        a = -.81 + j * .577
        sweep(b, lid, "rivet", a, a + .443, .827, 1.06, .42, .94, 2, 2, .07)
    sweep(b, lid, "iron", -.241, .264, -1.032, -.586, .52, .94, 2, 2, .07)
    sweep(b, lid, "bronze", -.162, .162, -.881, -.689, .87, 1.01, 2)


def armoured(b, roof, side):
    """High iron barrel, continuous raised standing seams and two compression bands."""
    soffit(b, roof, "iron", "sodium")
    sweep(b, roof, "gap", 0, 1, 0, 1, -.52, -.071, 27, 4)
    for i in range(14):
        a = i / 14
        base = ("carbon", "kiln", "coal", "soot", "oxide", "coal", "kiln")[i % 7]
        if side and i > 7:
            base = "carbon" if i % 2 else "soot"
        sweep(b, roof, base, a + .004, a + .067, .015, .995, -.31, .12, 3, 5, .091)
        sweep(b, roof, "iron", a - .002, a + .006, .012, .994, -.11, .26, 2, 5)
        for v in (.068, .928):
            sweep(b, roof, "bronze", a + .019, a + .042, v, v + .022, -.04, .31, 1)
    for i, t in enumerate((.018, .095, .526, .852, .987)):
        band(b, roof, t, .018 if i in (0, 4) else .011, "kiln", "bronze", .36)
    # Deep iron shroud turns down at the spring. The pale ceramic bands sit
    # either side of the channel so the two vaults remain legible in shadow.
    a = .784 if not side else .22
    sweep(b, roof, "soot", a - .086, a + .086, .044, 1, .05, .86, 5, 9)
    for i in range(6):
        v = .061 + .154 * i
        skin = (("pumice", "sand", "travertine", "rivet", "old_iron", "oxide") if side else
                ("rivet", "tobacco", "kiln", "rivet", "old_iron", "oxide"))[i]
        sweep(b, roof, skin, a - .062, a + .061, v, v + .151, .43, 1.24, 5, 3, .174)
        sweep(b, roof, "bronze", a - .071, a - .06, v, v + .143, .46, 1.17, 1, 2)
        sweep(b, roof, "rivet", a + .06, a + .071, v, v + .143, .46, 1.17, 1, 2)
    for i in range(7):
        a = .406 + i * .027
        sweep(b, roof, "soot", a, a + .021, .367, .476, .09, .27, 1, 2)
        sweep(b, roof, "rivet", a, a + .006, .368, .473, .21, .46, 1, 2)
    for u, v in (((.498, .079), (.544, .621)) if not side else ((.374, .792),)):
        if not side and v < .3:
            def pad(du, dv):
                x, y, z = roof(du, dv)
                return x, y, z + .91
            lozenge(b, pad, u, v, .084, .087)
        else:
            lozenge(b, roof, u, v, finish="shade" if not side else "enamel")


def furnace(site, roof):
    b = site.main
    # Cream-coloured insulated throat around a deep stepped air intake.
    # Its front face has a slotted grille, its rear is flush with the barrel.
    def mouth(u, v):
        x, y, z = roof(u, 0)
        return x, y - .24 - 1.93 * v, z + .59 * sin(v * pi)
    sweep(b, mouth, "soot", .031, .97, -.35, 1., -2.91, .21, 21, 6)
    for u in (.0, .145, .29, .435, .58, .725, .87):
        sweep(b, mouth, "rivet" if u < .63 else "kiln", u + .009, min(1., u + .138), -.21, 1.01, -2.33, .46, 5, 5, .18)
    sweep(b, mouth, "rivet", .031, .979, .937, 1.06, -2.29, .54, 25)
    for i in range(7):
        t = .293 + .055 * i
        a, c = mouth(t, 1), mouth(t + .037, 1)
        for x, y, z in (a, c):
            b.rod("bronze", (x, y, z - 2.26), (x, y, z - 5.3), .161, n=6)
    sweep(b, mouth, "deep", .252, .691, .72, .942, -5.81, -2.26, 14)
    sweep(b, mouth, "iron", .257, .694, .719, 1.055, -5.86, -5.26, 14)
    # Low, worn heat shield running down to the forecourt.
    def screen(u, v):
        # Roll the return under the inlet. The hatch above the inlet needs
        # a clear ledge even at the crest of the heat shield.
        height = 3.37 + 10.64 * v + 1.33 * sin(u * pi) + 2.76 * u
        height -= 12.94 * max(0, v - .69)
        return (-27.61 - 3.98 * v + 15.48 * u + 1.28 * u * v,
                -22.27 + 15.56 * v + (u - .345) * (3.17 + 3.74 * v), height - 1.03 * (1 - v))
    # Leave enough depth between the insulator and the face for the
    # straight chords of the simplified panels to clear the curved backing.
    sweep(b, screen, "oxide", .0, 1., -.012, 1.0, -2.38, -.81, 12, 6)
    for j in range(9):
        v = j / 9
        skin = ("linen", "bone", "linen", "sand", "linen", "bone", "pumice", "rivet", "sand")[j]
        sweep(b, screen, skin, .008, .999, v + .003, v + .108, -.84, .33, 12, 2, .15)
        for u in (.089, .89):
            sweep(b, screen, "iron", u, u + .022, v + .053, v + .081, .06, .48, 1)
    for u in (-.012, .991):
        sweep(b, screen, "rivet", u, u + .021, .011, .991, -.96, .37, 1, 8)
        def wall(v):
            x, y, z = screen(u, v)
            return [(x - .37, y, .09), (x + .37, y, .09),
                    (x + .37, y, z - .61), (x - .37, y, z - .61)]
        b.loft("kiln", [wall(.029), wall(.69), wall(.949)])
    for u in (.071, .315, .766):
        sweep(b, screen, "rivet", u, u + .014, .014, .975, -.27, .45, 1, 9)
    sweep(b, screen, "maroon", .539, .709, .001, .189, -.27, .54, 3, 5, .091)
    for v in (.025, .906):
        sweep(b, screen, "bronze", .006, .995, v, v + .032, -.47, .59, 12)
    for i in range(2):
        x, y = -42.85 + i * 5.61, 18.42 + i * 6.13
        site.flue(x, y, 15.62 - i * .51, 2.71, 5.76, "pumice", "iron")


def cowl(site):
    """Barrel cooler crossing the rear gutter, on two saddles with insulated rims."""
    b = site.main
    with b.pose((-2.08, 21.65, .49), rot=.437):
        def hood(u, v):
            angle = pi * u
            return -9.93 * cos(angle), v * 20.48 - 10.24, 16.25 + 10.79 * sin(angle)
        # Work in the local cross-section of the transverse drum.
        def curve(u, v):
            w, x, z = hood(u, v)
            return x, w, z
        sweep(b, curve, "carbon", .0, 1., .0, 1, -2.72, -.12, 24)
        for j in range(7):
            a = .013 + j * .139
            sweep(b, curve, "oxide" if j % 3 else "kiln", .013, .987, a, a + .134,
                  -.32, .14, 18, 2, .08)
        for v in (.119, .872):
            band(b, curve, v, .116, "pumice", "bone", .88)
            # Dark service panels continue around the shoulders of the
            # insulated drum. The lighter ribs separate them from the slats.
            a = .554 if v < .5 else .419
            sweep(b, curve, "iron", a - .084, a + .084, v - .09, v + .09, .69, 1.21, 6, 4, .11)
            sweep(b, curve, "shade" if v < .5 else "enamel", a - .071, a + .071, v - .082, v + .082,
                  1.09, 1.51, 5, 4, .11)
        for v in (.01, .982):
            sweep(b, curve, "soot", .102, .898, v - .019, v + .048, -6.03, -1.74, 17)
            for i in range(9):
                a = .177 + i * .079
                sweep(b, curve, "rivet", a, a + .016, v - .04, v + .05, -6.73, -1.61, 1)
        sweep(b, curve, "soot", .025, .401, .294, .733, -.26, .63, 12, 4, .11)
        for v in (.342, .702):
            sweep(b, curve, "iron", .035, .391, v - .019, v + .019, .43, .96, 12, 2, .068)
        # Four stepped, painted slats over the shadowed air return.
        for i in range(4):
            a = .042 + i * .085
            sweep(b, curve, "wine", a - .009, a + .062, .36, .697, .5, .82, 4, 3, .07)
            sweep(b, curve, "enamel", a, a + .064, .355, .701, .67, 1.16, 3, 3, .119)
            sweep(b, curve, "ivory", a + .05, a + .067, .354, .698, .94, 1.22, 1, 2)
        for v in (.344, .69):
            for u in (.063, .343):
                sweep(b, curve, "rivet", u, u + .019, v - .017, v + .017, .72, 1.2, 1, 2, .071)
        for y in (-7.81, 8.44):
            b.box("iron", -9., 9., y - 1.81, y + 1.87, 15.04, 17.68, .21, .45)
        for j in range(4):
            x = -4.96 + j * 2.67
            b.box("rivet", x, x + .59, -10.26, -8.47, 14.14, 20.08, .08)
        site.anchor("light", (2.15, 12.7, 18.7), .67)


def harkonnen(site):
    west = vault(((-38.12, -3.58, 5.1), (-44.27, 24.11, 6.28)),
                 ((1.16, -.72, 8.53), (-12.57, 34.05, 10.77)), (14.65, 16.35), 2.49, .66)
    east = vault(((5.92, -3.76, 15.18), (-6.89, 29.76, 12.07)),
                 ((40.34, 20.42, 13.95), (26.77, 33.11, 11.83)), (22.8, 18.85), -1.11, .38)
    b = site.main
    armoured(b, west, False)
    armoured(b, east, True)
    # A row of recessed, shuttered slots catches the side light on
    # the outer barrel. The sill follows the lip around the furnace.
    for j in range(6):
        u = .194 + .032 * j
        sweep(b, west, "coal", u, u + .031, .222, .47, -.16, .41, 2, 4, .083)
        sweep(b, west, "rivet", u, u + .022, .224, .464, .26, .66, 2, 4, .098)
        sweep(b, west, "sand", u, u + .01, .24, .45, .57, .763, 1, 4, .082)
    supports(site, east, "rivet", "sodium")
    channel(b, west, east, "iron", "bronze")
    bulkhead(b, west, "kiln", "iron", "sodium")
    bulkhead(b, west, "kiln", "iron", "sodium", True)
    furnace(site, west)
    cowl(site)
    rear(site, True)
    pump(site, True)
    # The iron rebates seat over the edge of the insulated strip, with a
    # sloping shoulder to join the lower sheets on both sides.
    def cover(u, v):
        x, y, z = east(u, v)
        edge = max(0, min(1, (abs(u - .22) - .06) / .067))
        return x, y, z + 1.27 - .87 * edge
    for n in range(2):
        x, y = .17 + n * .128, -.025 + n * .08
        def shoulder(s, t):
            return cover(x + .074 * (.571 * s + .429 * t), y + .079 * (.429 * s - .571 * t))
        sweep(b, shoulder, "kiln", -1.18, 1.18, -1.18, 1.18, -1.43, .22, 6, 4, .14)
        lozenge(b, cover, x, y, .082, .082)
    # Folded transmission cover beside the drum.
    with b.pose((-.46, -9.94, 0), rot=.178):
        b.box("boot", -3.76, 3.76, -6.55, 9.41, .11, 2.01, .16, .94)
        b.box("kiln", -3.35, 3.35, -6.16, 8.25, 1.81, 6.44, .21, .94)
        b.box("shade", -3.31, 3.31, -1.76, 8.37, 5.22, 6.45, .17, .81)
        for i in range(4):
            y = -4.18 + i * 2.92
            b.box("rivet", -3.7, 3.7, y, y + .5, 1.7, 7.07, .13)
        b.box("rivet", -3.24, 3.24, -6.13, -2.01, 5.83, 6.58, .12, .64)
        louvres(b, 0, -6.21, 3.79, 4.21, 2.22, 3, "rivet")


def pod(b, roof, entry):
    """Copper shells, tongue-and-groove scales and rolled lips."""
    soffit(b, roof, "tobacco", "strip")
    sweep(b, roof, "carbon", 0, 1, -.058, 1, -.52, -.16, 22, 6)
    for row in range(6):
        a = row / 6 + .012
        # The curved end of each shingle tucks under the next roll.
        def curve(u, v):
            y = v - (.081 + .005 * row) * sin(pi * u)
            x, d, z = roof(u, y)
            return x, d, z + .37 * sin((v - a) * pi * 6)
        for i in range(6):
            colour = ("earth", "old_brass", "smelt", "tobacco", "patina", "tobacco")[i]
            if not entry:
                colour = ("gilt", "smelt", "patina", "old_brass", "tobacco", "smelt")[i]
            sweep(b, curve, colour, i / 6 + .002, (i + 1) / 6 - .002, a, a + .161, -.48, .17, 4, 3, .082)
        sweep(b, curve, "carbon", .0, 1., a - .019, a + .022, -.64, .19, 23)
        sweep(b, curve, "old_brass", .0, 1., a - .008, a + .006, -.17, .42, 23)
        for u in (.29, .707):
            sweep(b, curve, "bronze", u, u + .027, a - .017, a + .024, -.03, .59, 2)
    for t in ((.05, .89) if entry else (.11, .926)):
        sweep(b, roof, "brass", t, t + .022, .0, 1, -.48, .54, 2, 9, .06)
    for j in range(2):
        band(b, roof, .989 if j else .004, .024, "old_brass", "honey" if j else "gold", .69)


def clerestory(site):
    """Raised observation spine, glazed in two fanlights with a shaded bridge."""
    b = site.main
    # The low foot overhangs the aisle, the glazed crown sits several feet back.
    with b.pose((5.72, 15.99, 0), rot=.802):
        def shell(u, v):
            s = 6.71 - 1.22 * v
            t = pi * u
            return (-s * cos(t) - 1.13 * sin(v * pi), -14.24 + v * 30.25,
                    18.33 + (6.97 + 1.06 * v) * sin(t) + 1.31 * v)
        sweep(b, shell, "tobacco", 0, 1, -.036, 1.035, -2.05, .21, 21, 6)
        for i in range(8):
            v = i * .125
            sweep(b, shell, "old_brass", .005, .997, v, v + .121, -.64, .29, 13, 2, .138)
        # A strip of pale cladding folds around the far side. Extend it
        # above the glass on the lip so the return is visible from the west.
        sweep(b, shell, "old_brass", .579, .9, -.027, 1.033, -.63, 1.69, 8, 8, .14)
        sweep(b, shell, "glacier", .592, .874, .147, 1.026, 1.31, 2.36, 8, 8, .116)
        for u in (.575, .866):
            sweep(b, shell, "honey", u, u + .016, -.034, 1.033, .63, 2.29, 2, 7, .12)
        sweep(b, shell, "glacier", .528, .701, .609, .928, 1.95, 2.81, 5, 5, .127)
        # A wrap over the front edge of the rooflight. The leading edge
        # turns upward so the paint catches the sun above the end mullion.
        def coping(u, v):
            a = (v - .244) / .157
            w = (u - .489) / .125
            x, y, z = shell(u + .061 * a * a, v)
            return x, y, z + min(1., max(0., w + .19 * a * a)) * .96
        sweep(b, coping, "honey", .471, .644, .103, .379, .64, 1.44, 7, 7, .132)
        sweep(b, coping, "frost", .491, .58, .188, .331, 1.1, 1.96, 7, 7, .086)
        # Slotted returns below the glazing. Keep the lower frame above
        # the shadow in the valley between the two vaults.
        sweep(b, shell, "carbon", .012, .228, -.024, 1.01, -1.32, .62, 6, 8)
        for i in range(8):
            v = .018 + i * .121
            sweep(b, shell, "tobacco", .086, .22, v, v + .102, .31, .87, 4, 2, .073)
            sweep(b, shell, "gap", .107, .191, v + .011, v + .087, .75, .94, 3, 2, .054)
            for u in (.121, .155):
                sweep(b, shell, "rivet", u, u + .013, v + .007, v + .093, .83, 1.24, 1, 2)
            sweep(b, shell, "honey", .012, .251, v - .019, v + .006, -.57, 1.18, 5, 2, .083)
        sweep(b, shell, "gilt", .193, .223, -.034, 1.038, .43, 1.22, 2, 7, .079)
        for j in range(2):
            v = .003 + .648 * j
            for i in range(3):
                t = v + i * .113
                sweep(b, shell, "honey", .216, .607, t, t + .106, -.18, .66, 10, 2, .11)
                for u in (.226, .416):
                    sweep(b, shell, "skylight", u, u + .182, t + .007, t + .098,
                          .48, 1.13, 5, 2, .074)
        for v in (.006, .376, .636, .996):
            band(b, shell, v, .016, "tobacco", "brass", .99)
        sweep(b, shell, "frost", .169, .571, .367, .631, .0, 1.26, 12, 4, .11)
        sweep(b, shell, "frost", .118, .216, .443, .562, .79, 1.48, 3, 4, .115)
        sweep(b, shell, "ivory", .206, .598, .39, .413, .89, 1.34, 11, 2, .09)
        for j in range(3):
            u = .36 + j * .076
            sweep(b, shell, "old_brass", u, u + .026, .43, .59, 1.11, 1.41, 1, 3)
        # The end projects from a short run of amber panes over the dark doorway.
        b.box("tobacco", -5.76, 5.76, -14.7, -11.08, 16.61, 20.48, .21, .94)
        for j in range(4):
            x = -4.24 + j * 2.69
            b.box("brass", x - 1.33, x + 1.33, -14.92, -13.14, 17.02, 20.17, .157, .27)
            b.box("window", x - 1.02, x + 1.02, -15.09, -14.16, 17.36, 19.98, .164, .22)
        site.anchor("light", (11.15, 8.91, 18.32), .61)


def distributor(site, roof):
    b = site.main
    def flange(u, w):
        x, y, z = roof(u, w)
        return x, y, z + .59 * max(0, 1 - 4 * w)

    # Four short cascade housings, with a bright player-coloured enamel cover.
    for t, v, w in ((.234, .37, .076), (.315, .231, .053), (.377, .119, .046), (.427, -.022, .04)):
        # Follow the change in pitch with wider brackets at the springing.
        def lid(a, c):
            spacing = 1.04 if t < .3 else .84
            return flange(t + w * (a + .43 * c * spacing), v + .053 * a - .052 * c * spacing)
        for mat, s, base, top in (("carbon", 1.18, -.89, .78), ("honey", 1.092, .49, 1.14),
                                  ("celadon", .986, .98, 1.37)):
            sweep(b, lid, mat, -s, s, -s, s, base, top, 5, 3, .094)
        for a in (-.81, .59):
            sweep(b, lid, "bronze", a, a + .28, .921, 1.32, .17, 1.46, 2, 2, .071)
        sweep(b, lid, "sea_glass", -.91, -.714, -.84, .83, 1.29, 1.47, 1, 3, .064)
        # Shorter gold returns on the high side keep the access doors
        # separate and tuck the final mount in behind the gutter.
        sweep(b, lid, "old_brass", 1.09, 2.17, -.97, .98, -.85, .91, 3, 3, .151)
        sweep(b, lid, "citrine", 1.017, 2.108, -1.033, 1.034, .82, 1.273, 3, 3, .116)
        sweep(b, lid, "gold", 1.97, 2.1, -.865, .876, .89, 1.19, 1, 2)
    # A broad enamel feed chute descends diagonally from the bronze
    # canopy. Its ribs run across the slope, with a folded rail on each
    # side and dark shutters set back under the low end.
    def hood(u, v):
        width = (u - .5) * (1 - .17 * v)
        height = 3.29 + 6.14 * v + (1.43 + .82 * v) * sin(u * pi)
        return (-28.39 + 12.33 * v + 12.84 * width,
                -20.67 + 15.45 * v - 10.26 * width, height + 1.63 * v)
    # Sink the continuous inner skin well below the three outer rolls.
    # The long chords across the throat must clear the underside of each
    # curved enamel plate after the distant mesh is simplified.
    sweep(b, hood, "tobacco", .0, 1, -.01, 1, -2.35, -1.32, 13, 4)
    sweep(b, hood, "gold", .047, .948, -.03, .028, -1.01, .51, 15, 2, .14)
    for i in range(3):
        v = i / 3
        sweep(b, hood, "sunflower", .01, .986, v + .007, v + .328, -1.47, .33, 14, 3, .137)
        sweep(b, hood, "honey", .012, .988, v - .009, v + .013, -1.41, .47, 14)
    sweep(b, hood, "old_brass", .763, .931, .174, .312, .17, .51, 4, 3, .089)
    sweep(b, hood, "juniper", .765, .93, .171, .331, .37, .706, 4, 3, .063)
    # Flat patches between the hinge plates. One roll of the feed
    # chute runs back underneath the inner arch.
    for v in (.104, .426, .783):
        for u in (.139, .798):
            x, y, z = hood(u, v)
            b.disc("honey", (x, y), .271, z + .11, z + .41, n=7, bevel=.052)
            b.disc("bronze", (x, y), .142, z + .31, z + .448, n=6)
    for u in (.041, .946):
        sweep(b, hood, "gold", u - .034, u + .037, .0, 1, -1.32, .91, 2, 6, .14)
        sweep(b, hood, "citrine", u - .026, u + .026, .019, .961, .67, 1.07, 2, 6, .053)
        for i in range(4):
            v = .061 + .239 * i
            sweep(b, hood, "bronze", u - .021, u + .021, v, v + .025, 1.03, 1.24, 1)
        def wall(v):
            x, y, z = hood(u, v)
            return [(x - .63, y, .09), (x + .63, y, .09),
                    (x + .63, y, z - .64), (x - .63, y, z - .64)]
        b.loft("old_brass", [wall(.04), wall(.99)])
    for i in range(9):
        x, y, z = hood(.147 + .089 * i, .09)
        with b.pose((x, y, 0), rot=-.712):
            b.box("tobacco", -.79, .79, -.09, 3.71, .02, z - .9, .12)
            b.box("brass", -.69, -.24, -.18, .44, .54, z - .72, .07)
    reservoirs(b, ((-42.25, 10.66, 4.93, 10.17), (-42.23, 19.94, 3.39, 10.55),
                   (-39.2, 27.1, 3.69, 10.63), (-8.16, -13.49, 3.73, 6.38),
                   (-4.29, -5.58, 3.43, 7.22)))
    for i in range(2):
        x = -15.79 + i * 7.63
        y = -8.13 - i * .3
        b.rod("bronze", (x, y, 4.1), (x, y - 7.94, 4.1), 1.38)
        b.rod("brass", (x, y - 7.21, 4.1), (x, y - 8.3, 4.1), 1.61)
        b.rod("tobacco", (x, y - 7.93, 4.1), (x, y - 8.64, 4.1), 1.04)


def reservoirs(b, bottles):
    for i, (x, y, r, h) in enumerate(bottles):
        skin = "aquamarine" if i == 4 else "electrum" if i == 0 else "honey"
        bulb(b, (x, y), h, r, skin, "old_brass", 1.08, base=4.31 if i == 0 else .18)
        if i == 0:
            b.rod("bronze", (x, y, 5.32), (x + 5.71, y, 5.32), 1.31)
            b.disc("brass", (x, y), 3.56, 4.22, 4.78, n=14)
        if i >= 3:
            # A broad band and two dark clamps keep the lower pressure
            # bottles readable, even with bright reflections on the glass.
            b.disc("bronze", (x, y), r * 1.027, h - .37, h + .21, n=16, bevel=.089)
            for a in range(2):
                b.box("tobacco", x - .45, x + .45, y - r - .34, y - r + .31,
                      h - .68 + .78 * a, h - .14 + .78 * a, .087)
        b.disc("turquoise", (x, y), .48, h + 1.08 * r, h + r * 1.08 + .15, n=8)


def ordos(site):
    outer = vault(((-39.52, 1.76, 5.22), (-40.51, 28.95, 6.41)),
                  ((.13, -5.11, 8.87), (-12.28, 33.44, 10.91)), (13.83, 16.61), 4.24, -1.12)

    def west(u, v):
        x, y, z = outer(u, v)
        # A scalloped return exposes the chute and clears the bulb tanks.
        # Let the sweep die away at the back and in the central gutter.
        opening = max(0., u - .413) / .587
        rise = sin(pi * (opening + .116 * sin(pi * opening))) ** 2 * (1 - v)
        return x, y + 8.31 * rise, z + 1.64 * rise

    # Keep the outer springing high over the arm. Even the longest
    # chord on a simplified ceiling must clear the wrist and link.
    east = vault(((7.16, -4., 16.89), (-7.29, 33.42, 17.54)),
                 ((37.56, 13.66, 15.78), (26.65, 32.43, 13.63)), (23.39, 20.28), 4.29, -2.77)
    b = site.main
    for side, roof in enumerate((west, east)):
        pod(b, roof, side)
    channel(b, west, east, "old_brass", "honey")
    supports(site, east, "honey", "turquoise")
    bulkhead(b, west, "tobacco", "bronze", "strip")
    bulkhead(b, west, "tobacco", "bronze", "turquoise", True)
    clerestory(site)
    x, y, z = east(.656, .657)
    b.disc("tobacco", (x, y), 2.93, z - .96, z + .51, n=14, bevel=.22)
    bulb(b, (x, y), z + 1.53, 2.34, "aquamarine", "brass", .93, base=z - .72)
    # A deep enamel insert in a separate cast shoe. Its proud face clears
    # the rolled eave even when the curved base is simplified at distance.
    sweep(b, east, "keel", -.021, .265, -.058, .103, -.41, .94, 5, 3, .11)
    sweep(b, east, "gilt", -.012, .253, -.05, .095, .55, 1.28, 5, 3, .08)
    sweep(b, east, "juniper", .002, .237, -.031, .073, 1., 1.87, 5, 3, .082)
    for j in range(3):
        u = .497 + j * .059
        sweep(b, west, "brass", u, u + .042, .812, .997, .18, 1.27, 3, 6, .17)
        sweep(b, west, "sun", u + .011, u + .036, .841, .966, 1.15, 1.42, 2, 6, .09)
    # The gutter turns out towards the crown. Sloping it away from
    # the spine keeps a thin line of green visible down in the valley.
    def gutter(u, v):
        x, y, z = west(u, v)
        return x, y, z + (u - .81) * (13.81 + 3.65 * v)
    sweep(b, gutter, "old_brass", .814, .935, .287, .991, -1.12, .91, 4, 8)
    sweep(b, gutter, "inlay", .828, .874, .462, .942, .56, 1.35, 5, 9, .052)
    for v in (.39, .648, .931):
        sweep(b, gutter, "brass", .817, .931, v, v + .019, -.41, 1.33, 5, 2, .058)
    # Brass elbows return over the rear pressure block.
    for i in range(3):
        x = -21.54 + i * 3.1
        y = 33.45 + i * 2.37
        b.disc("old_brass", (x, y), 2.19, 13.94 if i else 11.66, 15.02, n=10)
        b.rod("electrum", (x, y, 14.49), (x, y + 3.11, 17.14), 1.68, n=10)
        b.rod("electrum", (x, y + 3.11, 17.14), (x, y + 4.56, 14.03), 1.44, n=10)
    for i in range(2):
        v = .172 + .136 * i
        sweep(b, west, "gilt", .012, .157, v, v + .121, .18, 1.2, 4, 3, .11)
    distributor(site, west)
    sweep(b, east, "old_brass", .012, .202, .121, .439, -.67, .92, 5, 6, .183)
    sweep(b, east, "soot", .022, .191, .128, .428, .6, .98, 5, 6, .084)
    for i in range(3):
        v = .132 + .095 * i
        for u in (.038, .108):
            sweep(b, east, "window", u, u + .063, v + .009, v + .089, .8, 1.43, 3, 2, .053)
        sweep(b, east, "honey", .014, .197, v - .006, v + .008, .62, 1.28, 4, 2, .076)
    for u in (.001, .179):
        sweep(b, east, "brass", u, u + .021, .126, .447, .22, 1.32, 2, 4, .11)
    # The return skin crosses over the service gallery at the shoulder.
    # Split the brass into short straps, leaving a dark joint at each change of pitch.
    for j in range(4):
        t = .174 + j * .136
        v = .596 - j * .127
        sweep(b, west, "old_brass", t, t + .074, v, v + .151, -.09, .6, 3, 3)
        sweep(b, west, "gilt", t + .007, t + .057, v + .011, v + .041, .46, .78, 2, 1)
    # A pair of inspection valves by the foot of the projecting cowling.
    with b.pose((-8.27, -12.35, 0), rot=.29):
        b.box("keel", -3.72, 3.52, -4.26, 7.79, .09, 3.37, .246, .77)
        for i in (-1, 1):
            b.rod("old_brass", (1.42 * i, 3, 3.18), (1.42 * i, -3.77, 3.18), 1.01, n=10)
            b.rod("honey", (1.42 * i, -3.03, 3.18), (1.42 * i, -3.69, 3.18), 1.22, n=10)
            b.rod("tobacco", (1.42 * i, -3.77, 3.18), (1.42 * i, -4.03, 3.18), .81, n=10)
    condenser_bank(site)


def condenser_bank(site, paired=False):
    """Dark, enclosed northern battery under the spine. Rotors are visible from the back."""
    b = site.main
    b.box("boot", -39.21, -28.49, 33.83, 44.37, .08, 1.64, .21, 1.31)
    # Shorter return between the western cisterns and the fan housing.
    b.box("keel", -38.77, -28.49, 33.97, 43.71, 1.04, 8.54, .31, 1.37)
    b.box("keel", -38.77, -31.04, 33.97, 43.71, 7.24, 11.39, .31, 1.37)
    with b.pose((-33.8, 44.07, 0), rot=pi):
        b.box("bronze", -4.87, 4.87, .04, 1.18, 1.53, 10.45, .175, .64)
        # Seat the shutter backing in the paired hangar's rear wall.
        louvres(b, .0, .093 if paired else -.01, 5.54, 7.48, 5.33, 6, "umber")
        b.box("turquoise", -2.4, 2.4, -.1, .42, 9.01, 9.47)
    b.box("tobacco", -17.89, -8.57, 35.88, 45.63, 14.01, 16.94, .33, .71)
    site.fan(-13.23, 40.55, 16.94, 3.59, "tobacco", "brass", 7)
    # The paired Ordos hall has its own rear heat exchanger.
    for i, x in enumerate((-36.34,) if paired else (-36.34, -3.69, 3.98)):
        y = 39.05 if not i else 40.61
        h = (15.64, 16.74, 17.95)[i]
        b.box("old_brass", x - 3.71, x + 3.71, y - 4.05, y + 4.93, 14.05 if i else 10.17, h, .316, 1.81)
        b.box("tobacco", x - 3.82, x + 3.82, y - 4.11, y + 5.12, h - .64, h + .27, .165, 1.86)
        b.disc("brass", (x, y), 3.28, h, h + .56, n=14, bevel=.13)
        b.disc("soot", (x, y), 2.77, h + .35, h + .7, n=14)
        for j in range(5):
            a = (j - 2) * 1.05
            w = sqrt(7.46 - a * a)
            b.box("tobacco", x + a - .16, x + a + .17, y - w, y + w, h + .64, h + .92, .051)


def forecourt(site):
    """Low service plates and bedrock at the foot of the supply hatches."""
    from random import Random
    g = site.base
    h = site.house
    noise = Random(4581 + 4 * h)
    # Split the scree into separate sediment layers. Keep the highest
    # piece below the skirt of vehicles passing across the front row.
    ledges = (
        ((-45, -16.04, 2.67), (-40.94, -15.25, 4.12), (-35, -15.72, 4.45),
         (-29.45, -15.41, 5.02), (-19.56, -14.27, 4.63), (-12.37, -11.87, 4.16),
         (-7.27, -10.87, 4.15)),
        ((-30.38, -14.59, 3.64), (-18.63, -14.81, 3.83), (-11.91, -15.89, 3.71),
         (-7.62, -17.48, 4.39), (-3.81, -17.74, 4.18), (-.57, -16.95, 2.85)),
        ((-28.68, -14.63, 2.61), (-22.71, -15.68, 3.63), (-18.91, -13.69, 3.16),
         (-13.25, -14.05, 4.38), (-9.21, -16.44, 4.52), (-5.89, -12.17, 1.9)),
    )
    for i, (x, y, radius) in enumerate(ledges[h]):
        for j in range(4):
            size = radius if j == 0 else radius * noise.uniform(.22, .61)
            cx = x if j == 0 else x + radius * noise.uniform(-.72, .87)
            cy = y if j == 0 else y - radius * noise.uniform(.4, 1.01)
            height = noise.uniform(.66, 1.23) if j == 0 else noise.uniform(.26, .71)
            points = []
            for k in range(8):
                angle = tau * (k + noise.uniform(-.27, .27)) / 8
                points.append((size * cos(angle) * noise.uniform(.76, 1.22),
                               size * sin(angle) * noise.uniform(.71, 1.12)))
            skin = ("mica", "talus", "limestone", "pumice")[(i + 2 * j) % 4] if h != 2 else "ochre_stone"
            g.loft(["basalt", "caprock", skin], [
                [(max(-47.87, cx + dx * width), cy + dy * width, .03 + height * rise) for dx, dy in points]
                for width, rise in ((1.12, .0), (1.01, .41), (.86, .51), (.7, 1.))])

    def shoe(u, v):
        if h == 0:
            return (-32.89 + 15.67 * u + 2.1 * v, -13.01 + .29 * u - (4.33 + 3.59 * sin(pi * u)) * v,
                    1.23 - .62 * v + .12 * sin(pi * u))
        if h == 1:
            return (-28.98 + 15.22 * u + 1.6 * v, -13.31 + 2.77 * u - (9.17 - 2.76 * u) * v,
                    1.29 - .87 * v)
        return (-34.14 + 12.56 * u + .26 * v, -10.44 - 5.11 * u - (5.82 + 1.29 * u) * v,
                1.19 - .79 * v + .11 * sin(pi * u))

    trim, metal = (("old_brass", "chalk"), ("kiln", "linen"), ("honey", "sunflower"))[h]
    # Solid tread blocks stand clear of the lower bed. A thin skin
    # directly on the bed turns into dark triangles in the distant mesh.
    def bed(u, v):
        x, y, z = shoe(u, v)
        return x, y, .21 * z

    def side(u):
        top = []
        for v in (.014, .079, .482, .906, .964):
            x, y, z = shoe(u, v)
            top.append((x, y, z + (.067 if v in (.014, .964) else .15)))
        return top + [(x, y, .106) for x, y, _ in reversed(top)]

    sweep(g, bed, trim, 0., 1., 0., 1., -.068, .045, 6, 2)
    for i in range(5):
        start = i * .2 + .009
        face = metal
        if h == 0 and i == 2:
            face = "glacier"
        elif h == 1 and i >= 3:
            face = "maroon" if i == 3 else "kiln"
        g.loft(face, [side(start + .184 * j / 3) for j in range(4)])
    for u in (.011, .946):
        sweep(g, shoe, trim, u, u + .041, 0, 1, -.28, .218, 1, 2, .053)


class Cladding(Sand):
    """Erosion runs along the vaults, with silt trapped beneath each raised seam."""

    def __init__(self, house, twin_roofs=False):
        super().__init__("LIGHT", house)
        self.house = house
        self.twin_roofs = twin_roofs
        self.reflectance = (.37, .22, .21)[house]

    def __call__(self, point, normal, ao, edge, solid, livery, lattice, colour, rough, metal):
        import numpy as np
        from reimagined_industrial import _field

        def smooth(x, start, end):
            a = np.clip((x - start) / (end - start), 0, 1)
            return a * a * (3 - 2 * a)

        def deposit(rgb, amount):
            colour[:] += (np.asarray(rgb, np.float32) - colour) * amount[..., None]

        coat = colour.copy()
        relief = super().__call__(point, normal, ao, edge, solid, livery, lattice, colour, rough, metal)
        p = point * 32
        x, y, z = p.transpose(2, 0, 1)
        nx, ny, nz = normal.transpose(2, 0, 1)
        # Keep the bronze dark at the roots and let directional abrasion reveal
        # the parent alloy on the exposed shoulders. Clear glass stays transparent.
        facing = smooth(nz, -.23, .79)
        cheek = 1 - smooth(abs(nz), .12, .91)
        exposed = smooth(ao, .03, .76)
        dry = solid * (1 - .63 * livery)
        axis = np.stack((.944 * x + .33 * y, -.33 * x + .944 * y, z), axis=-1)
        patches = _field(lattice, axis, (5.18, 8.19, 3.8), self.offset + 5)
        broken = _field(lattice, axis, (1.42, 3.18, 1.3), self.offset + 11)
        runs = _field(lattice, p, (.47, .49, 5.2), self.offset + 22)
        gust = _field(lattice, axis, (6.4, .44, .54), self.offset + 26)
        dust = _field(lattice, p, .23, self.offset + 30)
        shoulder = smooth(z, 2.4, 8.1)
        pale = smooth(coat.min(axis=-1), .47, .84)
        pigment = smooth(coat[..., 0] - coat[..., 2], .15, .41)
        strength = np.minimum(.929, .49 + .26 * shoulder + .18 * pigment + .077 * pale)
        colour[:] += (coat - colour) * (strength * solid * (.72 + .28 * exposed))[..., None]
        # Fine, baked earth on the metal where the pigment is thin. Preserve
        # broad tonal changes between adjacent roof panels after downsampling.
        weight = smooth(shoulder, .48, .98) * dry * (1 - pale)
        if self.house == 2:
            shadow = smooth(y - .38 * x, 12, 38)
            mask = weight * (1 - smooth(coat[..., 0], .51, .77))
            colour[:] *= (1 - mask * (.064 + .092 * shadow))[..., None]
            # A thin layer of green-grey tarnish in damp rebates, worn
            # through in the centre of exposed plates.
            bloom = smooth(.64 * patches + .42 * broken + .25 * runs, .17, .81)
            deposit((.314, .315, .213), mask * (.23 + .51 * (1 - exposed)) * bloom)
        # Leeward deposits cross paint seams. On the high ribs the coarse grains
        # wear through the finish and leave satin bare metal next to dull oxide.
        weather = .45 * broken + .32 * dust + .37 * patches + .24 * gust
        scar = smooth(.81 * edge + weather + .22 * facing, .74, 1.27) * exposed * dry
        deposit((.467, .331, .217), scar * .84)
        deposit((.723, .608, .476), scar * smooth(.57 * broken + .42 * dust, .25, .79))
        wash = smooth(.42 * patches + .69 * runs + .41 * broken, .25, .86)
        oxide = wash * (.12 + .64 * cheek + .23 * (1 - ao)) * dry
        deposit((.283, .157, .085), oxide * .86)
        # Broader and softer at the foot of the wall, finer in the upper gutters.
        ledge = smooth(1 - ao, .06, .52) * smooth(ao, .14, .54)
        lee = smooth(-.74 * nx - .35 * ny, -.84, .74)
        toe = 1 - smooth(z + 3.14 * patches + 1.37 * broken, 1.1, 10.77)
        bank = smooth(1.02 * ledge + .46 * toe + .25 * facing + .28 * lee + .69 * weather, .36, 1.23)
        bank *= dry * smooth(nz, -.41, .31) * smooth(ao, .09, .66)
        bank *= np.minimum(1, .14 + .66 * toe + .81 * ledge)
        stripe = np.abs(np.abs((x + y - 32) * Q + .43 * broken) - 5.88)
        road = (1 - smooth(z, 1.08, 2.1)) * smooth(x - y + 32, 11., 26.)
        bank *= 1 - .81 * road * (1 - smooth(stripe, .94, 3.13))
        deposit((.731, .482, .284), .72 * bank)
        deposit((1., .806, .533), .61 * bank * smooth(.53 * dust + .69 * gust + bank, .49, 1.33))
        # Persistent carbon on the windward flues, particularly across the pale ceramic.
        stacks = (((-37.17, 37.54), (-31.72, 33.12)), ((-42.85, 18.42), (-37.24, 24.55)), ())[self.house]
        for sx, sy in stacks:
            plume = (1 - smooth((x - sx) ** 2 + (y - sy) ** 2, 4, 65)) * smooth(z, 8, 19)
            liner = smooth(coat.min(axis=-1), .36, .86)
            deposit((.161, .137, .118), plume * np.clip(.51 + .36 * weather, .21, .76) * (1 - .94 * liner) * dry)
        # Fine, oblique wind scores run across multiple ribs. Bare scuffed metal
        # and a drift at the lee edge keep the wear readable from farther out.
        streak = _field(lattice, axis, (7.4, .144, .249), self.offset + 42)
        sandblast = smooth(.71 * streak + .28 * gust + .44 * patches + .34 * broken, .39, .87)
        sandblast *= (1 - .57 * pale) * dry * exposed * (.34 + .41 * facing)
        deposit((.71, .53, .34), sandblast * .59)
        powder = smooth(.41 * ledge + .36 * facing + .73 * gust + .37 * patches + .38 * broken, .4, .959)
        deposit((.75, .496, .291), .45 * powder * dry * (.48 + .42 * bank))
        colour[:] *= (1 + dry * (.103 * patches + .093 * broken + .084 * gust + .129 * dust))[..., None]
        matte = np.clip(.28 + toe * .29 + bank * .53 + oxide * .46 + .12 * broken, 0, .94)
        rough[:] += (.91 - rough) * matte * dry * (1 - .63 * scar)
        metal[:] *= 1 - dry * matte * .68
        # Salt bloom and wind scouring leave light streaks across the grain.
        # Pale enamel on exposed housings weathers towards the primer, while
        # the deeper stamps inside the ribs retain their player tint.
        fleck = smooth(.66 * patches + .81 * broken + .57 * gust + .39 * dust, .57, 1.15)
        scour = dry * exposed * (.34 + .45 * facing) * fleck
        deposit((.71, .592, .448), scour * .56)
        unpainted = smooth(1 - ao, .06, .37) * (1 - pale) * dry
        deposit((.255, .161, .097), smooth(.4 * patches + .71 * broken + .53 * runs, .24, .79) * unpainted * .38)
        if self.house == 2:
            # Muted green enamel covers pale primer on the sun-facing lids.
            # The upper fascia uses a more faded coat across every faction.
            belt = smooth(z, 17.3, 21.63)
            bleach = smooth(x, 6, 14) * (1 - smooth(y, 12, 19))
            livery *= 1 - pale * (.092 + .212 * belt + .342 * bleach * belt + .092 * fleck)
            # A blue-grey primer shows through the bleached paint, including
            # on the small cascade covers. Leave shaded and dark bands intact.
            frost = np.minimum(1., livery * 2.34) * pale * solid
            deposit((.61, .787, 1.), frost * (.58 + .14 * fleck))
            # The small shaded covers and recessed enamel retain a denser
            # coat than the exposed top. Cool metal shows through along the edge.
            cover = (1 - smooth(x, -19., -13.)) * smooth(z, 8.6, 12.6)
            pocket = smooth(x, -17.9, -11.2) * (1 - smooth(x, -7.9, -5.7)) * smooth(y, 8., 14.)
            cold = np.minimum(1., livery * 1.82) * solid * np.maximum(.43 * cover, .32 * pocket)
            deposit((.339, .644, .966), cold * (.77 + .17 * broken))
            livery *= 1 - .27 * cold
            # Bleached paint on the upturned coping catches the cool sky.
            # Keep the transition over the central fanlight in the house tint.
            nose = smooth(x, 6.04, 10.83) * smooth(z, 19.8, 24.7) * (1 - smooth(y, 13., 18.))
            glaze = np.minimum(1., livery * 2.4) * solid * nose
            deposit((.956, 1., 1.), glaze * (.88 + .11 * facing) * (1 - .17 * fleck))
            ao[:] += (1 - ao) * glaze * .96
            metal[:] *= 1 - .86 * glaze
            # A chalky film builds up on the ridge, where the curved
            # glass meets the painted frame. The eave stays in shade.
            rim = np.minimum(1., 2.8 * livery) * solid * smooth(z, 22.8, 26.1)
            deposit((.854, .998, 1.), rim * (.64 + .14 * gust))
            livery *= 1 - .19 * rim
            eye = solid * livery * smooth(x, .1, 2.) * (1 - smooth(x, 12.5, 15.))
            eye *= (1 - smooth(y, 3.8, 8.3)) * smooth(z, 15., 18.)
            deposit((.197, .512, .712), eye * .43)
            colour[:] *= (1 - eye * .132)[..., None]
            # Patina and sand are brightest at the exposed lip and the
            # crown of the scallop. Allow some reflected light up from
            # the sand below the shadowed arch.
            inner = smooth(x, -25, -12) * (1 - smooth(x, 0, 5)) * smooth(y, -10, 4)
            ao[:] += (1 - ao) * solid * np.clip(.81 * inner * livery + .34 * pale, 0, .91)
            lip = smooth(z, 2., 6.) * (1 - smooth(y, -4., 7.)) * (1 - smooth(x, -10., 4.))
            deposit((.795, .509, .212), lip * dry * (.28 + .28 * ledge) * (1 - pale))
            # Sand packs the sheltered side of the inlet and the fractured
            # sandstone behind the shed. Exposed metal keeps its dark oxide.
            cliff = smooth(x, 31., 38.) * smooth(y, 32., 38.)
            alcove = smooth(x, -18., -13.) * (1 - smooth(x, -10., -7.))
            alcove *= (1 - smooth(y, 1., 5.)) * smooth(y, -7., -3.) * (1 - smooth(z, 8., 13.))
            sand = dry * (1 - livery) * np.maximum(.83 * alcove, .76 * cliff)
            deposit((.907, .617, .354), sand * (.61 + .3 * patches + .24 * broken))
            ao[:] += (1 - ao) * sand * .85
            metal[:] *= 1 - .89 * sand
        elif self.house == 0:
            livery *= 1 - pale * (.062 + .073 * exposed + .039 * fleck)
            # Pale ceramic edges pick up the sky, with the original warm
            # undercoat left visible between the chipped edges.
            glaze = smooth(coat.min(axis=-1), .52, .82) * solid * smooth(z, 3, 9)
            deposit((.97, .98, 1.), glaze * (.212 + .174 * facing) * (.78 + .22 * broken))
            # A bright porous edge on the ceramic catches dust. The
            # bottom pockets keep a dull brown rim after a sandstorm.
            skirt = glaze * (1 - smooth(y, 4, 15)) * (1 - smooth(x, -6, 3))
            deposit((.995, .967, .932), skirt * (.46 + .18 * facing) * (1 - .41 * wash))
            ao[:] += (1 - ao) * (.53 * skirt + .19 * glaze) * (.7 + .28 * facing)
            deposit((.436, .28, .164), glaze * smooth(.53 * broken + .62 * patches + .49 * gust, .34, .82)
                    * (.27 + .34 * (1 - exposed)))
            cinder = smooth(y, 22, 32) * smooth(z, 9, 14) * dry * (1 - pale)
            colour[:] *= (1 - cinder * .16)[..., None]
            # The porcelain retains a cool middle tone underneath the ochre
            # dust. Rubbed edges and the enamel on the ducts reflect the sky.
            shell = solid * smooth(coat.min(axis=-1), .36, .8) * (1 - .53 * wash)
            chip = smooth(.75 * gust + .61 * broken + .38 * dust, .39, .87)
            deposit((.976, .994, .928), shell * (.36 + .23 * facing) * (1 - .43 * chip))
            enamel = np.minimum(1., livery * 1.85) * solid * smooth(coat.min(axis=-1), .28, .81)
            deposit((.863, .959, 1.), enamel * (.68 + .18 * facing - .14 * fleck))
            livery *= 1 - .21 * enamel
            ao[:] += (1 - ao) * np.minimum(1., .56 * shell + .68 * enamel)
            metal[:] *= 1 - np.minimum(.9, .62 * shell + .39 * enamel)
        elif self.house == 1:
            # Faded leading edges on the drum. Keep the deeper enamel
            # red in the recessed hatches along both sides of the bay.
            hot = smooth(z, 18.4, 21.84) * (1 - smooth(x, 5.2, 8.7)) * smooth(x, -10., -4.)
            cap = (1 - smooth(z, 9.18, 12.21)) * (1 - smooth(y, -6.12, -1.2)) * livery
            deposit((.383, .176, .152), cap * (.89 + .09 * gust))
            livery *= 1 - hot * (.069 + .117 * facing + .084 * fleck)
            deposit((.987, .79, .708), hot * (.57 + .19 * facing) * livery)
            ao[:] += (1 - ao) * hot * (.51 * livery + .34 * pale)
            # Rust-red in the dents, sun-faded only across the upper slats.
            red = solid * livery * (1 - hot)
            colour[:] *= (1 - red * (.21 + .13 * fleck + .12 * cap))[..., None]
        # Coarse abrasion on each leading edge and vertical sand streaks
        # on the eaves. Keep glass and the lighter housings readable.
        pit = smooth(.59 * weather + .62 * dust + .39 * runs, .45, .73)
        stain = smooth(.68 * runs + .55 * broken + .31 * patches, .36, .86)
        deposit((.216, .132, .081), dry * (.49 * pit + .27 * stain * cheek) * (1 - .53 * pale))
        deposit((.847, .685, .439), dry * smooth(.53 * gust - .41 * broken + .35 * dust, .25, .66)
                * (.24 * edge + .19 * toe + .13 * bank))
        if self.house == 2:
            # Wind scours the convex nose of the ochre inlet back to the
            # bright enamel. The rim and the rib roots retain their patina.
            inlet = (1 - smooth(y, -7.65, -2.69)) * smooth(z, 2., 4.16)
            enamel = smooth(coat[..., 0], .84, .99) * smooth(coat[..., 1], .58, .77)
            scuffed = solid * inlet * enamel * (1 - .38 * pit)
            deposit((1., .957, .39), scuffed * (.74 + .25 * facing))
            # Dust collects along the lap joints. Let light reflected from
            # the pale chute reach its underside, preserving the deep seams.
            ao[:] += (1 - ao) * scuffed * (.58 + .28 * facing)
            metal[:] *= 1 - .79 * scuffed
        # A low basalt toe behind the projecting intake, dark at the
        # retaining wall. Broken, sand-coloured edges show on the outside.
        apron = (1 - smooth(z, 1.21, 1.93)) * (1 - smooth(y, -10.6, -7.7)) * dry
        bank_end = smooth(x + .83 * broken, -20.1, -14.9) * (1 - smooth(x, -3.1, 1.1))
        bank_end *= apron * (1 - .83 * pale) * (1 - .56 * livery)
        sunward = y + .98 * broken + 1.76 * patches + .82 * gust
        if self.twin_roofs:
            # The closed hangar has a sunlit threshold. The much deeper
            # intake on the other hall casts a baked shadow here.
            on_door = (1 - smooth(y, .06, 2.71)) * (1 - smooth(x, .12, 4.))
            face = smooth(coat[..., 0], .56, .87) * smooth(coat[..., 1], .45, .72)
            warm = solid * on_door * face * (1 - livery) * (1 - smooth(z, 13., 15.))
            sun = ((.949, .88, .745), (.817, .672, .469), (1., .856, .336))[self.house]
            deposit(sun, warm * (.56 + .09 * gust + .21 * cheek - .12 * pit))
            ao[:] += (1 - ao) * warm * (.51 + .34 * cheek)
            metal[:] *= 1 - .63 * warm
        elif self.house == 0:
            deposit((.342, .241, .175), bank_end * (.51 + .18 * patches))
            rim = apron * pale * (1 - smooth(x, -23.6, -17.9))
            deposit((.99, .925, .804), rim * (.64 + .14 * gust))
            ao[:] += (1 - ao) * rim * .59
        else:
            shade = smooth(sunward, -19.2, -13.1)
            umbra = bank_end * shade
            deposit((.214, .162, .108), umbra * np.clip(.76 + .22 * patches + .17 * broken, 0, 1))
            colour[:] *= (1 - umbra * (.21 + .12 * dust))[..., None]
            # The sandstone apron gets progressively lighter outside
            # the shadow. Keep a warm iron-rich edge on the bronze hall.
            grit = bank_end * (1 - shade) * (.44 + .24 * facing + .11 * gust)
            if self.house == 1:
                deposit((.859, .636, .413), grit)
            else:
                deposit((.516, .285, .163), grit)
            ao[:] += (1 - ao) * grit * .47
            tread = apron * (1 - smooth(x, -22., -18.)) * smooth(x, -34., -29.)
            enamel = smooth(coat[..., 0], .79, .97) * tread
            enamel *= 1 - .81 * livery
            sand_tint = (1., .843, .6) if self.house == 1 else (1., .963, .383)
            deposit(sand_tint, enamel * (.79 + .18 * gust))
            ao[:] += (1 - ao) * enamel * .84
        metal[:] *= 1 - .63 * scour
        rough[:] += (.89 - rough) * scour
        return .47 * relief + .18 * bank + (.13 * dust + .11 * broken + .12 * gust) * dry - .17 * scar - .12 * sandblast


def build(site, delivery=False, twin_roofs=False):
    site.exposure = Cladding(site.house, twin_roofs)
    site.paints = dict(site.paints,
                       linen=("f6deb1", .73, .13, "paint"),
                       travertine=("c8a576", .75, .21, "paint"),
                       chalk=("fffde4", .74, .07, "paint"),
                       celadon=("ecd2e3", .76, .13, "team"),
                       sea_glass=("c6c2d5", .74, .11, "team"),
                       frost=("f3ecf8", .77, .12, "team"),
                       glacier=("fffaff", .62, .15, "team"),
                       electrum=("f6ce78", .69, .21, "steel"),
                       sandstone=("97623c", .86, .02, "paint"),
                       sunstone=("d87a40", .94, .02, "paint"),
                       mesa=("e79552", .9, .02, "paint"),
                       redstone=("b8633a", .93, .01, "paint"),
                       paving=("d7c7ae", .88, .04, "paint"),
                       paver=("c2b49e", .85, .09, "steel"),
                       talus=("a9774a", .93, .02, "paint"),
                       mica=("d5ae78", .78, .08, "paint"),
                       pumice=("c79c71", .72, .24, "paint"),
                       bluewash=("d4dcdf", .58, .18, "paint"),
                       parchment=("e0c895", .46, .14, "paint"),
                       fawn=("98755a", .56, .26, "paint"),
                       honey=("ad6f2c", .58, .38, "steel"),
                       umber=("48321a", .65, .3, "steel"),
                       soot=("29201c", .73, .24, "steel"),
                       keel=("3d3329", .63, .28, "steel"),
                       kiln=("402d20", .66, .32, "steel"),
                       carbon=("30261e", .71, .31, "steel"),
                       coal=("332719", .66, .34, "steel"),
                       oxide=("784f38", .64, .31, "steel"),
                       rivet=("947454", .47, .54, "steel"),
                       road=("484649", .67, .27, "track"),
                       tread=("282d30", .63, .3, "track"),
                       basalt=("6b4932", .8, .03, "paint"),
                       ochre_stone=("a5633e", .79, .04, "paint"),
                       caprock=("9c6441", .81, .02, "paint"),
                       patina=("5f4028", .78, .23, "steel"),
                       old_iron=("231c15", .73, .24, "steel"),
                       gilt=("d7ac62", .54, .41, "steel"),
                       sunflower=("ffcb51", .74, .098, "paint"),
                       skyblue=("e2e4df", .51, .12, "team"),
                       deep_blue=("827b67", .62, .22, "team"),
                       smelt=("70492b", .76, .23, "steel"),
                       old_brass=("775530", .72, .29, "steel"),
                       tobacco=("65452a", .77, .23, "steel"),
                       sun=("ffc645", .42, .39, "paint"),
                       skylight=("ecc36c", .46, .22, "glass", .08),
                       limestone=("b98758", .89, .04, "paint"))
    site.paints.update(inlay=("b6aea2", .58, .17, "team"),
                       gold=("ffcf69", .56, .36, "steel"),
                       brass=("d29b4d", .57, .33, "steel"))
    if site.house == 0:
        site.paints.update(glacier=("effaff", .77, .06, "team"),
                           skyblue=("c9e6ff", .73, .08, "team"),
                           deep_blue=("8994a8", .68, .18, "team"))
    elif site.house == 1:
        site.paints.update(enamel=("fff5ec", .64, .1, "team"),
                           maroon=("764a44", .79, .14, "team"),
                           shade=("804c49", .75, .16, "team"),
                           carbon=("302c29", .77, .23, "steel"),
                           kiln=("543f34", .75, .28, "steel"),
                           coal=("483c33", .76, .27, "steel"))
    elif site.house == 2:
        site.paints.update(old_brass=("694a2e", .78, .25, "steel"),
                           gold=("dda353", .69, .22, "steel"),
                           brass=("ba884d", .68, .25, "steel"),
                           honey=("af7d44", .72, .27, "steel"),
                           sunflower=("fff57d", .79, .033, "paint"),
                           electrum=("ffde79", .69, .11, "steel"),
                           citrine=("c8893f", .79, .13, "paint"),
                           aquamarine=("0f3a34", .48, .24, "glass", .023, "298778"),
                           celadon=("97b5ff", .81, .068, "team"),
                           sea_glass=("8288e6", .8, .07, "team"),
                           frost=("dae8ff", .8, .06, "team"),
                           juniper=("466797", .8, .1, "team"),
                           inlay=("235677", .8, .1, "team"),
                           window=("dd7632", .58, .18, "glass", .124),
                           skylight=("ffc974", .64, .18, "glass", .081))
    apron(site, delivery, twin_roofs)
    if not twin_roofs:
        (atreides, harkonnen, ordos)[site.house](site)
    receiving_bay(site, twin_roofs)
    # A recessed aircraft warning lamp on the highest rear housing.
    x, y, z = ((7.53, 36.44, 22.65), (7.53, 35.86, 21.42), (4.11, 44.21, 18.17))[site.house]
    if twin_roofs:
        from reimagined_house_hangars import beacon
        x, y, z = (-4.92, 44.06, 20.61) if site.house == 2 else beacon(site.house)
    site.main.disc("iron", (x, y), .76, z - .36, z + .28, n=10)
    site.main.disc("red", (x, y), .45, z + .24, z + .73, n=10)
    site.anchor("beacon", (x, y, z + .76), .37)
    # Fit the low wing and its stonework to the solid two rows. A shallow
    # apron continues to the traffic row, where the wheels must pass freely.
    for part in (site.main, site.base):
        for vertex in part.bm.verts:
            p = vertex.co
            if p.y < -5.72:
                lip = -p.y - 5.72
                p.y += .52 * lip
                p.z *= 1 - .023 * min(lip, 18.)
    if twin_roofs:
        from reimagined_twin_roofs import build_pair
        build_pair(site)
    else:
        forecourt(site)


def preview(house=0, tint=(.062, .194, .46, 1)):
    from reimagined_factory_floor import design
    return design(house, tint=tint, large=False, halls=True).root
