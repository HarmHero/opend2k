"""Paired Light Factory hangars for the working deck.

The transverse coordinate runs along a half ellipse. The second coordinate
runs from the doors to the plant at the back. A shared gutter separates the
closed service hangar from the working assembly lane.
"""
from dataclasses import dataclass
from math import asin, cos, pi, radians, sin, sqrt


BOTTLES = ((-42.42, 16.68, 3.42, 8.67), (-40.51, 25.36, 3.36, 10.1))


@dataclass(frozen=True)
class Span:
    house: int
    open_bay: bool
    yaw: float
    middle: float
    radius: float
    length: float
    spring: float
    rise: float
    start: tuple
    finish: tuple

    def at(self, s, d, z):
        x, y = cos(self.yaw), sin(self.yaw)
        dx = s - self.middle
        a, b = self.start
        front = (a + x * dx, b + y * dx)
        if d <= 0.:
            return (front[0] - y * d, front[1] + x * d, z)
        v = d / self.length
        u = .5 + .5 * dx / self.radius
        end = tuple(l + (r-l)*u for l, r in zip(*self.finish))
        return (*(f+(e-f)*v for f, e in zip(front, end)), z)

    def section(self, v):
        # The back intersects the raised gallery. Trim the inner
        # edge of the ellipse at that junction, leaving the curve alone.
        t = min(1., max(0., (v - .023) / (.38 if self.open_bay else .602)))
        sill = self.spring
        rise = self.rise + (18.71 - self.spring - self.rise)*max(0., min(1., v*1.41))
        return rise, asin((14.98-sill)*t*(2.-t)/rise)

    def __call__(self, u, v, offset=0.):
        rise, angle = self.section(v)
        across = cos(pi*u)
        s = self.middle - (self.radius + offset)*across
        # The seams stay straight even where the inner eave meets the gallery.
        f = .5 * (1. + (across if self.open_bay else -across))
        radial = f * (1. + cos(angle)) - 1.
        z = self.spring + (rise + offset)*sqrt(max(0., 1.-radial*radial))
        return self.at(s, v * self.length, z)


def pair(house):
    # Both low mouths are cut on one front plane.
    yaw, gap, span, low, high, end = (
        (18., 2.67, 38.2, 15.43, 18.59, (-39.4, 25.)),
        (17., 3.04, 37.6, 15.65, 18.54, (-38.3, 24.)),
        (18., 2.8, 39., 15.76, 18.55, (-36.4, 23.8)),
    )[house]
    yaw = radians(yaw)
    x, y = cos(yaw), sin(yaw)
    q = 2 ** -.5
    rx = 21.1 / ((x + y) * q)
    work = ((33.92-1.04)*q, 32.-(33.92+1.04)*q)
    front = (work[0] - (rx + gap + span*.5)*x, work[1] - (rx + gap + span*.5)*y)
    inner, outer = (-6.9, 32.), (30.4, 44.65)
    join = (inner[0]-gap*x, inner[1]-gap*y)
    return (Span(house, False, yaw, -.5*(gap+span), .5*span, 33., 1.27, low-1.27, front, (end, join)),
            Span(house, True, yaw, .5*gap+rx, rx, 33., 1.57, high-1.57, work, (inner, outer)))


def coating(bay, u, v):
    if bay.house in (0, 1):
        from reimagined_house_hangars import coating as coat
        return coat(bay, u, v)
    from reimagined_ordos_hangar import coat
    return coat(bay, u, v)


def layout(bay, u, v):
    """Flow the lattice around the swept stripes and armour."""
    if bay.house == 0:
        # A fine pair of swept stripes running out from the central spine.
        inside = u if bay.open_bay else 1.-u
        v -= .11 * sin(pi * v) * sin(inside*pi*.96)
        u += (.037 if bay.open_bay else -.037) * sin(pi * u) * sin(2*pi*v)
    if bay.house == 1 and not bay.open_bay:
        u += .043 * sin(pi * u) * sin(pi * v)
    if bay.house == 2 and not bay.open_bay:
        from reimagined_ordos_hangar import course
        u = course(u, v)
    return u, v


def panels(bay):
    """Share vertices across the paint and return each exposed edge to the lining."""
    def first(j):
        if bay.house == 2 and not bay.open_bay and 4 <= j < 20:
            return 10  # Outer eave above the service equipment.
        return 0

    def sample(i, k):
        u, v = layout(bay, i / 40, k / 24)
        return u, v, bay(u, v)
    for i in range(40):
        for j in range(24):
            if i < first(j):
                continue
            q = sample(i, j), sample(i+1, j), sample(i+1, j+1), sample(i, j+1)
            border = (j == 0 or i < first(j-1), i == 39, j == 23 or i < first(j+1), i == first(j))
            yield coating(bay, (i + .5) / 40, (j + .5) / 24), q, border


def skin(bay):
    for name, corners, _ in panels(bay):
        yield name, corners


def paint_anchors(bay):
    """Keep paint junctions and the full lattice under narrow diagonal inlays."""
    around = {}
    for name, corners in skin(bay):
        for i, (_, _, xyz) in enumerate(corners):
            around.setdefault(xyz, [None] * 4)[i] = name
    for xyz, pigments in around.items():
        a, b, c, d = pigments
        corner = (a != b or c != d) and (b != c or a != d)
        # Long collapses across the curve stretch the painted sweep.
        striped = "celadon" in pigments
        if corner or striped:
            yield xyz


def pin_markings(site):
    # Main has been bevelled and transformed into mesh space. Leave the
    # long unpainted arcs free to simplify.
    from mathutils import Vector
    main = site.objs["main"]
    points = {tuple((Vector(p) - site.main.origin) * site.scale)
              for bay in pair(site.house) for p in paint_anchors(bay)}
    points.update(tuple((Vector(p) - site.main.origin) * site.scale)
                  for p in getattr(site, 'cowl_pins', ()))
    protected = {v.index: tuple(v.co) for v in main.data.vertices if tuple(v.co) in points}
    if set(protected.values()) != points:
        raise ValueError(f"{site.key} lost a painted corner before simplification")
    pins = set(protected)
    # Retain the through-bolts supporting the overhead guide rails.
    posts = site.main.names.index("suspension")
    pins.update(v for f in main.data.polygons if f.material_index == posts for v in f.vertices)
    if site.house == 2:
        # Thin leaves above the sloping sill must stay clear of its backing.
        base = site.objs["base"]
        deck = site.base.names.index("slipway")
        corners = {v for f in base.data.polygons if f.material_index == deck for v in f.vertices}
        base.vertex_groups.new(name="lod_pins").add(sorted(corners), 1., "REPLACE")
    else:
        from reimagined_house_hangars import pin_fittings
        pin_fittings(site, pins)
    main.vertex_groups.new(name="lod_pins").add(sorted(pins), 1., "REPLACE")


def shell(part, bay):
    # Make the single continuous sheet watertight, with a matching inner
    # surface. The two sides of a paint seam share their edge and normal.
    vertices = {}

    def vertex(u, v, inside):
        key = (u, v, inside)
        if key not in vertices:
            vertices[key] = part.bm.verts.new(bay(u, v, -.64 if inside else 0.))
        return vertices[key]

    def face(name, verts):
        part.bm.faces.new(verts).material_index = part.colour(name)

    for name, corners, border in panels(bay):
        outer = [vertex(u, v, False) for u, v, _ in corners]
        inner = [vertex(u, v, True) for u, v, _ in corners]
        face(name, outer)
        face("soot", inner[::-1])
        for a, exposed in enumerate(border):
            if exposed:
                b = (a+1) % 4
                face("keel", [outer[b], outer[a], inner[a], inner[b]])


def frame(b, bay, depth, width, material, height, bottom=-.72):
    """Return a rolled rim to the inner face of the roof."""
    def section(u):
        base = max(-.76, bottom) if bay.open_bay else bottom
        return [bay(u, (depth + v * width) / bay.length, radius) for v, radius in (
            (-.5, base), (-.5, height - .1), (-.37, height), (.37, height),
            (.5, height - .1), (.5, base))]
    b.loft(material, [section(i/40) for i in range(41)])


def seal(b, bay, material, start, end, width=.24, depth=.096):
    """A narrow joint on the same lattice as the cladding."""
    i, j = start
    di, dj = end[0]-i, end[1]-j
    steps = max(abs(di), abs(dj))
    du = 0 if di else width / (2 * pi * bay.radius)
    dv = 0 if dj else width / (2 * bay.length)

    def section(t):
        x, y = (i + t*di)/40, (j + t*dj)/24
        return [bay(*layout(bay, x+du*m, y+dv*m), z)
                for m, z in ((-1, -.136), (-1, depth), (1, depth), (1, -.136))]
    b.loft(material, [section(k/steps) for k in range(steps+1)])


def gutter_floor(left, right, u, v):
    a, b = left(1., v), right(0., v)
    x, y, z = (i + (j-i) * u for i, j in zip(a, b))
    return x, y, z - .78


def drain(b, left, right, trim):
    from reimagined_light_halls import sweep

    def floor(u, v):
        return gutter_floor(left, right, u, v)

    sweep(b, floor, "soot", -.09, 1.09, -.009, 1.008, 0, .48, 2, 16)
    for u in (-.05, .86):
        sweep(b, floor, "keel", u, u+.19, -.006, 1.005, .21, 1.06, 1, 16)
        sweep(b, floor, trim, u+.06, u+.14, -.009, 1.007, .96, 1.19, 1, 16)
    for v in (.04, .49, .96):
        sweep(b, floor, "iron", .11, .89, v-.009, v+.009, .39, .66, 1, 1)

    for bay in (left, right):
        u = 1 if bay.open_bay else 0
        def shoe(v):
            p, q = (bay(t, v) for t in (u, u + (.068 if not u else -.068)))
            return [(*p[:2], .16), (*q[:2], .16), (*q[:2], 1.88), (*p[:2], 1.88)]
        b.loft("boot", [shoe(.0), shoe(1.)])


def sill_edge(x, travel):
    """The diagonal nose reaches the mouth even with the floor parked."""
    # A straight stop on the left allows the inner leaf to slide under
    # its neighbour without protruding. The right edge follows the mouth.
    return 35.77 + travel + .514 * max(0., x)


def lip_sections(travel, finish, trim):
    """Continue the floor up to the diagonal front of the hangar.

    Only the well bed travels with the carriage. Two inner panels slide
    beneath the outer pair, then both pairs can lower past the well bed.
    """
    def panel(x0, x1, z0, z1, edge=0., lip=False):
        def row(x):
            end = sill_edge(x, travel) - edge
            start = end - .43 if lip else 36.34
            return [(x, -start, z0), (x, -end, z0), (x, -end, z1), (x, -start, z1)]
        return [row(x0), row(x1)]

    for side, suffix in ((-1, "l"), (1, "r")):
        for part, inner, outer in (("floor", .033, 5.478), ("rack", 5.547, 11.28)):
            node = "bay_" + part + "_" + suffix
            a, b = sorted((side * inner, side * outer))
            yield "bay_apron", "shaft", panel(a, b, .13, .224)
            yield node, "boot", panel(a, b, .56, .65)
            yield node, finish, panel(a+.044, b-.044, .628, .697, .11)
            yield node, trim, panel(a, b, .62, .721, lip=True)


def apron_lip(site):
    from reimagined_workshop import apron_travel
    trim = ("copper", "bronze", "brass")[site.house]
    finish = ("paver", "sand", "paver")[site.house]
    travel = apron_travel(site.house)
    for node, material, rows in lip_sections(travel, finish, trim):
        site.parts[node].loft(material, rows)

    bed = site.parts["bay_apron"]
    lamp = ("ice", "sodium", "turquoise")[site.house]
    for side in (-1, 1):
        for x in (side * 3.36, side * 7.77):
            extent = sill_edge(x, travel) - .55
            bed.box("slideway", x-.49, x+.49, -extent, -36.41, .21, .29)
            for i in range(int((extent-36.41) / 3.8)):
                d = 37.35 + i * 3.8
                bed.box(lamp, x-.25, x+.25, -d-1.42, -d, .28, .317)


def shoulders(g, trim):
    """Footings below the barrel and beyond both edges of the sliding floor."""
    from reimagined_light_halls import BAY, HALF
    with g.pose(BAY, rot=HALF):
        # The bed runs out to 16.08 on each side.
        g.plate("boot", [(16.38, -44.62), (19.87, -46.41), (21.14, -45.49),
                         (31.7, -13.27), (31.6, -11.42), (16.38, -8.67)], .05, 1.07)
        g.plate("boot", [(-23.76, -24.21), (-16.38, -27.54), (-16.38, -2.13),
                         (-31.83, -1.96)], .05, .96)
        # Low sill beneath the exposed runners when the carriage extends.
        g.box("soot", 11.32, 16.65, -34.42, -22.52, .015, .062)
        g.box("soot", -16.65, -11.32, -27.13, -22.52, .015, .062)
        # A fixed step outside the floor leaves and beyond the sliding rail.
        g.plate("road", [(11.43, -33.89), (11.43, -41.46), (16.71, -44.62),
                         (16.71, -33.89)], .05, .73)
        g.plate(trim, [(11.6, -40.86), (11.6, -41.52), (16.42, -44.43),
                       (16.42, -43.72)], .55, .81)
        for side in (-1, 1):
            with g.pose(mirror=side):
                edge = 44.01 if side > 0 else 27.1
                g.box("tread", 16.49, 18.18, -edge, -8.3, .92, 1.31, .092)
                g.box(trim, 16.52, 16.98, -edge, -8.4, 1.19, 1.42)
                for i in range(4 if side > 0 else 2):
                    d = edge - 1.34 - i*3.68
                    g.box("boot", 16.62, 18.17, -d-.24, -d+.24, 1.26, 1.36)
    g.plate("boot", [(-37.49, -7.21), (-11.91, .21), (-19.6, 31.52),
                     (-37.24, 31.83)], .08, .74)


def gallery_posts():
    """Positions of the four uprights on each side of the assembly lane."""
    for depth in (6.2, 9.4, 12.6, 15.8):
        yield max(12., 12.12 + .47 * (depth-8.)), depth


def gallery_lights(house=2):
    """Keep both work lamps behind the angled wall at low camera angles."""
    q = sqrt(.5)
    # The outer wall cuts across the right rack. Move its lamp one post
    # toward the entrance to leave room for the flare above the lamp.
    posts = tuple(gallery_posts())
    # The low cooling plant has a shelf at 11.71. Aim at the middle of
    # the luminous strip below it, leaving the full glow under the shelf.
    z, size = (8.91, .44) if house == 2 else ((7.16+8.65)*.5, .407)
    for side, (x, depth) in ((-1, posts[1]), (1, posts[2])):
        s = side * (x-.24)
        yield ((depth+s)*q, 32.+(s-depth)*q, z), size


def gallery(b, house, trim, lamp):
    """Steel liners close the backs of the machines outside the arm envelope."""
    from reimagined_light_halls import BAY, HALF
    from reimagined_workshop import apron_travel
    with b.pose(BAY, rot=HALF):
        # The back edge of the floor rests here when the carriage is in.
        stop = 9.83 - apron_travel(house) - .16
        b.plate("road", [(-12.72, -stop), (12.74, -stop), (12.74, 9.71),
                         (8.13, 14.19), (-12.72, 14.19)], .08, .73)
        for side in (-7.15, 7.15):
            b.box("tread", side-1.42, side+1.42, .07-stop, 13.42, .62, .78)
        for side in (-1, 1):
            with b.pose(mirror=side):
                # Leave pockets on either side for the two travelling rails.
                b.plate("kiln", [(12.23, -3.27), (12.23, -8.13), (17.35, -19.11),
                                 (18.35, -19.11), (14.03, -3.27)], 6., 9.18)
                b.plate("kiln", [(12.23, -3.27), (12.23, -6.34), (16.42, -6.34),
                                 (16.42, -3.27)], .19, 6.1)
                b.box("soot", 16.42, 17.89, -19.11, -5.82, .18, 6.1)
                b.box("soot", 17.31, 18.61, -25.42, -17.9, 3.83, 8.44, .11)
                for x, d in gallery_posts():
                    b.box(trim, x-.19, x+.38, -d-.23, -d+.23, 6.01, 10.03, .05)
                    b.box(lamp, x-.32, x-.14, -d-.13, -d+.13, 7.16, 8.65)
        b.plate("keel", [(-13.19, 10.77), (-21.9, 13.79), (-26.63, 12.38),
                         (-16.23, 1.69), (-13.19, 1.69)], .33, 8.94)

        # The travelling cables in the light workshop terminate at 16.15.
        # Leave the lower faces of the two rails flush with their ends.
        for s in (-1.96, 1.96):
            b.box("iron", s-.42, s+.42, -32.61, -24.16, 16.15, 16.47, .049)
            b.box("keel", s-.17, s+.17, -32.58, -24.21, 16.41, 17.19)
            b.box(trim, s-.38, s+.38, -32.63, -24.11, 17.09, 17.37, .04)
            for d in (25.31, 29.67):
                b.box("suspension", s-.29, s+.29, -d-.41, -d+.41, 16.23, 18.21)

    # Frame the narrow maintenance opening where the lane reaches the
    # edge of the pad. Neither side enters the reserved vehicle volume.
    b.plate("iron", [(-4.79, 45.98), (-4.19, 46.44), (-2.82, 47.73),
                     (-2.82, 47.9), (-4.79, 47.9)], .2, 14.37)
    b.plate("iron", [(.64, 47.79), (2.03, 46.51), (4.72, 44.16),
                     (5.76, 44.32), (3.33, 47.79)], .2, 14.27)
    b.box("keel", -6.31, 4.34, 43.01, 47.87, 13.84, 14.99, .13)
    b.box("boot", -5.38, 5.38, 39.32, 47.71, .12, 1.13, .11)
    b.box(lamp, -2.97, .81, 47.74, 47.96, 14.15, 14.47)


def shutter(b, bay):
    """Full-height door set inside the front arch."""
    skin = ("linen", "sand", "rolled")[bay.house]
    v = (.024, .031, .021)[bay.house]
    inset = .68
    spring = bay.spring
    radius = bay.radius
    height = bay.rise
    depth = v * bay.length

    def panel(t):
        s = (radius - inset) * cos(pi * t)
        z = spring + (height - inset) * sin(pi * t)
        return [(s, depth, .25), (s, depth+1., .25), (s, depth+1., z), (s, depth, z)]

    def arch(material, low, high, reach):
        def ring(t):
            def at(r, d):
                return ((radius-r)*cos(pi*t), depth+d, bay.spring+(height-r)*sin(pi*t))
            return (at(low, .07), at(low, -reach), at(high, -reach), at(high, .07))
        b.loft(material, [ring(i/32) for i in range(33)])

    b.loft(skin, [panel(i / 32) for i in range(33)])
    w = radius - 1.48
    for sign in (-1, 1):
        with b.pose(mirror=sign):
            b.box("keel", w-.49, w+1.12, -.18, depth+.92, .16, spring+.41, .106)
            b.box("bronze", w-.12, w+.62, -.25, depth+.42, .37, spring-.26, .084)
    b.box("boot", -w, w, depth-.19, depth+.42, .18, 1.34, .075)
    arch("soot", .64, 1.61, .49)
    if bay.house == 2:
        from reimagined_ordos_hangar import shutter as service_gate
    else:
        from reimagined_house_hangars import service_gate
    service_gate(b, bay, depth, arch)


def lintel(b, bay):
    """Turn the back of each roof into a gable, leaving the gallery clear."""
    for i in range(24):
        ends = [bay(t/24, v, -.56) for t in (i, i+1) for v in (.948, .992)]
        side = [x+y for x, y, _ in ends]
        # Leave space for the main lane and for the sliding side beams.
        if max(side) < 8.82 or min(side) > 55.18:
            foot = .19
        elif max(side) < 14.9 or min(side) > 49.1:
            foot = 6.04
        else:
            foot = 14.19

        def segment(u):
            a, c = bay(u, .948, -.56), bay(u, .992, -.56)
            return [(*a[:2], foot), (*c[:2], foot), c, a]
        b.loft("kiln", [segment(i/24), segment((i+1)/24)])


def portal(b, bay, trim, lamp):
    for i in (4, 36):
        seal(b, bay, trim, (i, 1), (i, 4), 1.19, .23)
        seal(b, bay, lamp, (i, 1), (i, 3), .66, .32)
    for u in (0., 1.):
        x, y, z = bay(u, .0)
        with b.pose((x, y, 0), rot=bay.yaw):
            b.box("keel", -1.42, 1.42, -1.23, 1.6, .06, 3.27, .139, .376)
            b.box(trim, -1.24, 1.24, -1.36, 1.21, 1.82, 2.92, .112, .231)
            b.box(lamp, -.55, .55, -1.45, -.91, 2.17, 2.61, .058)


def build_pair(site):
    if site.house == 2:
        import reimagined_ordos_hangar as hall
    else:
        import reimagined_house_hangars as hall

    service, work = pair(site.house)
    hall.prepare(site, (service, work))
    b = site.main
    trim, light = (("copper", "ice"), ("rivet", "sodium"), ("honey", "turquoise"))[site.house]
    for bay in (service, work):
        shell(b, bay)
        hall.cladding(b, bay)
        frame(b, bay, bay.length-.31, 1.02, trim, .23)
        with b.pose(bay.at(bay.middle, 0, 0), rot=bay.yaw):
            if not bay.open_bay:
                shutter(b, bay)
        lintel(b, bay)
    if site.house == 2:
        hall.lantern(site, work)
    hall.landing(site.base, service)
    shoulders(site.base, trim)
    drain(b, service, work, trim)
    gallery(b, site.house, trim, light)
    portal(b, work, trim, light)
    if site.house == 2:
        from reimagined_light_halls import condenser_bank
        hall.pumps(b, BOTTLES)
        condenser_bank(site, paired=True)
    else:
        hall.headworks(site)
