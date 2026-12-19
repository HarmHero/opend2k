"""Atreides porcelain and Harkonnen foundry halls on the same working floor.

The profiles are in local game units. All details on a roof are located on
the actual curved sheet, including the joints at the corners of a panel.
"""
from functools import partial
from math import cos, pi, sin, sqrt

from reimagined_twin_roofs import layout, seal


# Centre, lip height, outside radius, foot height.
INTAKES = ((-37.1, 37.19, 21.51, 4.31, 8.27), (-28.86, 33.6, 18.37, 3.54, 7.48),
           (-42.41, 23.66, 12.66, 3.55, .81))


def joints(bay):
    return (7, 16) if bay.house == 0 else (5, 10, 15, 20)


def coating(bay, u, v):
    """The preview and baked roof share one surface for bare metal and paint."""
    skin = "east" if bay.open_bay else "west"
    i, j = int(u*40), int(v*24)
    if bay.house == 0:
        t = i if bay.open_bay else 39-i
        stripe = (j in (7, 8, 16, 17) and 4 <= t < (26 if bay.open_bay else 33))
        spine = 5 <= t < 8 and 2 <= j < 20
        marked = stripe or spine
    elif bay.open_bay:
        marked = (9 <= i < 14 and 1 <= j < 6) or (6 <= i < 9 and 9 <= j < 17)
    else:
        marked = (17 <= i < 23 and j in (2, 3, 4, 10, 11, 12, 16, 17)) or (6 <= i < 10 and 1 <= j < 4)
    return skin + ("_paint" if marked else "_shell")


def texel_scale(names):
    if "ice" in names:
        return 2.64
    if names & {"east_shell", "west_shell", "east_paint", "west_paint", "airfoil"}:
        return 2.32
    if names & {"visor", "buttress", "bearing", "join", "shoulder", "iris", "shield",
                "ceramic", "coaming", "slag", "rake", "hearth", "brushed", "spout", "step"}:
        return 1.48
    return 1.


def lip_depth(bay, u):
    arch = sin(u*pi)
    if bay.house == 0:
        # A long swept eave terminates in a narrow copper edge.
        return -.55 - arch**1.5 * (3.4 if bay.open_bay else 2.82)
    # The furnace mouth steps out under the central keystone.
    return -.61 - 1.17*arch - (1.14 if bay.open_bay else .91)*min(1., arch*2.35)


def brow(bay):
    """A continuous arch with an underside, an exposed rim and a return."""
    for k in range(41):
        u = k/40
        d = lip_depth(bay, u)
        def p(y, h):
            return bay(u, y / bay.length, h)
        base = bay(u, .035, -.38)
        if bay.house == 0:
            yield [base, p(d+.1, -.42), p(d, -.26), p(d+.11, .13),
                   p(d+.36, .34), p(.51, .49), p(1.81, .21), p(1.88, -.34)]
        else:
            yield [base, p(d+.63, -.65), p(d, -.47), p(d, .41),
                   p(d+.32, .94), p(d+1.14, 1.08), p(1.17, .85),
                   p(2.2, .28), p(2.37, -.28)]


def rib(bay, j):
    """Standing roof seams. The edge of the rolled plate turns under at its foot."""
    size = ((-.29, -.14), (-.184, .24), (.05, .34), (.27, .16), (.32, -.11)) if not bay.house else (
        (-.75, -.09), (-.57, .41), (-.46, .71), (.36, .73), (.54, .58), (.76, -.11))
    for k in range(33):
        u = k/32
        def at(d, z):
            return bay(*layout(bay, u, j/24+d/bay.length), z)
        yield [at(0., -.18)] + [at(d, z) for d, z in size]


def vent_station(bay, t, s, under=False):
    """The inlet changes form across the arch. Its broad end faces the rear."""
    if bay.house == 0:
        v = .331 + .616*t
        width = .051 + .129*sin(.5*pi*t)
        u = .594 + .068*t + s*width
        rise = (1.-s*s)*(.18 + 2.91*t*t*(3.-2.*t))
    else:
        # A cast bell rises out of the inner shoulder. The fore lip has a
        # shallow V in plan, while the rear opens into the extraction duct.
        v = .354 + .592*t + .073*(1.-t)*abs(s)
        u = .317 + .104*t + s*(.095 + .063*sin(pi*.69*t))
        lift = min(1., 1.44*t)
        rise = (1.-max(0., (abs(s)-.593)/.407))*(.22 + 2.92*lift)
    x, y, z = bay(u, v)
    return x, y, z + (-.184 if under else .214 + rise)


def forecourt(bay, u, v):
    # The apron can cross onto the traffic row. The piers stay behind it.
    if bay.house == 0:
        run = 13.42 - 4.12*u*u - 1.44*abs(u)**10 + .52*u
        width = .988-.075*v
    else:
        run = 7.79 - 3.95*max(0., abs(u)-.56) + .61*u
        width = .92-.142*v
    s = bay.middle + u*bay.radius*width - v*(2.18 if not bay.house else 1.09)
    return bay.at(s, 1.45-(run+1.45)*v, 1.162-.58*v)


def prepare(site, bays):
    from reimagined_hangar_finishes import finish, palette
    from reimagined_hangar_trim import trim_lod
    site.preserve_material_ids = True
    site.texel_scale = texel_scale
    site.lod_seams = {"main": {"west_shell", "west_paint", "east_shell", "east_paint"}}
    site.distant_trim = trim_lod
    site.panel_finish = partial(finish, bays)
    site.paints.update(palette(site.house))


def pin_fittings(site, pins):
    """Keep the exposed vanes, impeller and sill panels intact at distance."""
    # A thin coloured lip easily collapses into the dark sheet just below
    # it. Reserve the tops of the vents, leaving the casings free to simplify.
    main = site.objs["main"].data
    for v in main.vertices:
        x, y, z = v.co / site.scale + site.main.origin
        if site.house == 0:
            if any(z > top-1.11 and (x-cx)**2+(y-cy)**2 < (.709*r)**2
                   for cx, cy, top, r, _ in INTAKES):
                pins.add(v.index)
        elif z > 20.3 and y > 37 and abs(x) < 11:
            pins.add(v.index)
    if site.house == 1:
        ports = site.main.names.index("hearth")
        pins.update(i for f in main.polygons if f.material_index == ports for i in f.vertices)

    rotor = site.objs["fan_0"]
    rotor.vertex_groups.new(name="lod_pins").add(list(range(len(rotor.data.vertices))), 1., "REPLACE")
    base = site.objs["base"]
    # Leave only the loose scree and lower strata free to collapse. A
    # single lost corner in a flat plate reveals the floor slide beneath it.
    rock = {"basalt", "mesa", "redstone", "mica"}
    indices = {i for i, name in enumerate(site.base.names) if name not in rock}
    fixed = {v for f in base.data.polygons if f.material_index in indices for v in f.vertices}
    base.vertex_groups.new(name="lod_pins").add(sorted(fixed), 1., "REPLACE")


def sandstone():
    """Split sandstone ledges banking the outside of the Atreides workshop."""
    from random import Random
    random = Random(213)
    # x, y, radii, height. Tops slope away from the sand-laden wind.
    banks = [(33.4, 41.1, 5.94, 4.78, 4.82), (37.21, 43.26, 5.72, 3.91, 13.42),
             (39.65, 40.62, 3.9, 3.18, 9.16), (42.68, 43.12, 3.15, 3.38, 15.26),
             (36.14, 38.12, 3.81, 3.93, 6.28), (32.29, 43.34, 3.47, 2.63, 8.53),
             (42.02, 37.89, 3.91, 2.86, 5.33), (33.4, 35.68, 4.42, 3.27, 3.94),
             (39.21, 34.21, 3.41, 2.76, 2.31)]
    for i, (x, y, rx, ry, height) in enumerate(banks):
        for n in range(5):
            if n:
                # Lying slabs and blocks, mostly near the toe of the slope.
                a = x+rx*random.uniform(-1.06, 1.15)
                b = y+ry*random.uniform(-1.46, .42)
                radius = random.uniform(.17, .618)
                h = min(height*.52, rx)*radius*random.uniform(.32, 1.9)
                profile = ((0., 1.), (.34, 1.07), (.88, .81), (1., .59))
            else:
                a, b, radius, h = x, y, 1., height
                profile = ((0., .96), (.11, 1.12), (.32, 1.04), (.42, .902),
                           (.48, .997), (.708, .914), (.93, .702), (1., .576))
            sides = 6 if n else 11
            phase = random.random()
            slope = random.uniform(-.347, -.188) if i % 2 else random.uniform(.162, .282)
            edge = []
            for j in range(sides):
                angle = 2*pi*(j+phase+random.uniform(-.17, .17))/sides
                u, v = cos(angle)*random.uniform(.828, 1.156), sin(angle)*random.uniform(.816, 1.09)
                edge.append((u*rx*radius, v*ry*radius, 1.+u*slope+.116*v+random.uniform(-.059, .06)))
            yield [[(min(47.59, a+u*size-rx*radius*.257*level),
                     min(47.61, b+v*size+ry*radius*.093*level), .016+h*level*tilt)
                    for u, v, tilt in edge] for level, size in profile]


def inlet(b, bay):
    """Form two different air scoops out of the right-hand roof skin."""
    heavy = bay.house == 1

    def section(t):
        # The folded edge of the shield seats into the parent skin.
        span = [j/10 for j in range(-10, 11)]
        return ([vent_station(bay, t, s) for s in span]
                + [vent_station(bay, t, s, under=True) for s in reversed(span)])

    b.loft("airfoil", [section(i/16) for i in range(17)])

    def strip(material, start, end, lo, hi, bottom, top, count=10):
        lo, hi = sorted((lo, hi))
        def row(t):
            def at(s, dz):
                x, y, z = vent_station(bay, t, s)
                return x, y, z+dz
            return [at(lo, bottom), at(lo, top), at(hi, top), at(hi, bottom)]
        b.loft(material, [row(start+(end-start)*k/count) for k in range(count+1)])

    # Each turning vane has a folded, light-catching nose and a dark
    # underside. They are single castings across the flared throat.
    if heavy:
        for k in range(8):
            start = -.612 + k*.153
            strip("gap", .154, .916, start, start+.154, -.21, .18)
        for sign in (-1, 1):
            strip("bearing", .03, .965, sign*.49, sign*.767, -.34, .47, 14)
            strip("coaming", .075, .941, sign*.492, sign*.631, .24, .873, 12)
            strip("shoulder", .162, .824, sign*.525, sign*.573, .718, .941, 9)
            strip("maroon", .466, .92, sign*.714, sign*.818, -.217, .322, 6)
        for k in range(5):
            t = .204+.132*k
            def fin(u):
                def at(dt, dz):
                    x, y, z = vent_station(bay, t+dt-.038*(1-abs(u)), u)
                    return x, y, z+dz
                return [at(0., .088), at(.018, .418), at(.033, .728),
                        at(.044, .848), at(.058, .718), at(.057, .083)]
            b.loft("buttress", [fin(j*.065) for j in range(-8, 9)])
        # Amber heat deep inside the last port, masked by the lip above.
        for j in range(-3, 3):
            start = .16*j
            strip("hearth", .831, .875, start, start+.156, -.143, .208, 2)
            strip("coaming", .883, .98, start, start+.162, -.214, .42, 3)
        return

    for sign in (-1, 1):
        a, c = sorted((.038*sign, .768*sign))
        for i in range(5):
            x = a+(c-a)*i/5
            strip("gap", .194, .964, x, x+(c-a)*.201, -.237, .081)
        strip("ceramic", .017, .993, sign*.745, sign*.867, -.291, .264, 16)
        strip("skyblue", .341, .927, sign*.784, sign*.84, .185, .3, 10)
    strip("bearing", .138, .99, -.068, .068, -.18, .347, 14)
    strip("brushed", .121, .983, -.039, .039, .165, .39, 14)

    # Pitch the blades open toward the rear. Their feet run into the plinth.
    for i in range(9):
        t = .207 + i*.084
        for side in (-1, 1):
            def blade(s):
                def point(d, dz):
                    x, y, z = vent_station(bay, t+d, s*side)
                    return x, y, z+dz
                return [point(.0, -.09), point(.013, .248),
                        point(.026, .353), point(.045, .307), point(.03, -.081)]
            b.loft("louvre", [blade(.045+k*.72/6) for k in range(7)])


def outer_rim(b, bay):
    heavy = bay.house == 1
    b.loft("buttress" if heavy else "ceramic", list(brow(bay)))

    def arc(material, sample, first=0, end=40):
        def row(k):
            u = k/40
            return [bay(u, (lip_depth(bay, u)+d)/bay.length, z) for d, z in sample]
        b.loft(material, [row(k) for k in range(first, end+1)])

    if not heavy:
        arc("brushed", [(-.077, -.28), (-.114, .064), (.056, .12), (.226, -.176)])
        arc("deep_blue", [(.42, .144), (.42, .437), (.87, .495), (.92, .128)], 1, 39)
        for i in (2, 33):
            arc("visor", [(-.083, -.226), (-.13, .014), (.03, .057), (.012, -.17)], i, i+5)
            arc("ice", [(-.193, -.176), (-.198, .027), (-.057, .041), (-.057, -.176)], i+1, i+4)
    else:
        arc("bearing", [(-.069, -.57), (-.177, -.27), (-.168, -.123), (.042, -.093), (.32, -.43)])
        arc("join", [(.38, .68), (.39, 1.066), (.729, 1.192), (.862, .81)])
        # Armour at each spring and a keystone at the crown.
        for i, end in ((1, 5), (11, 13), (18, 22), (27, 29), (35, 39)):
            arc("shoulder", [(-.265, -.38), (-.331, .37), (.392, 1.274), (1.84, 1.32),
                             (2.24, .54), (1., -.39)], i, end)
            arc("maroon" if i == 18 else "rivet",
                [(-.374, -.142), (-.412, .164), (-.163, .49), (.012, -.167)], i, end)


def cladding(b, bay):
    heavy = bay.house == 1
    for j in joints(bay):
        b.loft("shoulder" if heavy else "join", list(rib(bay, j)))
        if not heavy:
            seal(b, bay, "brushed", (0, j+2), (40, j+2), .34, .17)
        else:
            seal(b, bay, "old_iron", (0, j-1), (40, j-1), .18, .093)
    if heavy:
        for i in ((6, 25, 33) if bay.open_bay else (8, 17, 23, 33)):
            seal(b, bay, "bearing", (i, 1), (i, 23), .52, .314)
            seal(b, bay, "join", (i, 1), (i, 23), .26, .411)
        if not bay.open_bay:
            # One cooling spine over the thickest part of the service arch.
            seal(b, bay, "gap", (20, 5), (20, 10), 6.35, .29)
            for i in range(6):
                d = 5.38 + i*.79
                def fin(k):
                    return [bay(*layout(bay, k/40, (d+y)/24), z)
                            for y, z in ((-.18, .08), (-.23, .79), (-.19, 1.02), (.04, .85), (.18, .08))]
                b.loft("coaming", [fin(k) for k in range(18, 23)])
    else:
        for i in (5, 15, 32):
            k = i if bay.open_bay else 40-i
            seal(b, bay, "buttress", (k, 1), (k, 23), .16, .055)
        # Narrow recessed air grilles follow the outer service wall.
        if not bay.open_bay:
            for start in (2, 10, 19):
                seal(b, bay, "gap", (7, start), (7, start+4), 4.69, .078)
                for k in (6, 7, 8):
                    seal(b, bay, "brushed", (k, start), (k, start+4), .316, .19)
    outer_rim(b, bay)
    if bay.open_bay:
        inlet(b, bay)


def service_gate(b, bay, depth, arch):
    """Closed service door under a glazed fanlight or an iron blast screen."""
    heavy = bay.house == 1
    w = bay.radius-1.6
    inner = 2.98 if heavy else 2.19
    arch("coaming" if heavy else "brushed", 1.46, inner, .633)
    arch("bearing", inner-.139, inner+.233, .436)
    rx, rz = bay.radius-inner, bay.rise-inner

    def top(x):
        return bay.spring + rz*sqrt(1.-(x/rx)**2)

    rail = 7.79 if heavy else 8.44
    half = rx*sqrt(1.-((rail-bay.spring)/rz)**2)
    # The window follows the curve of the frame. The ribs cast their own shade.
    def wedge(x):
        high = max(rail+.13, top(x))
        return [(x, depth-.248, rail-.13), (x, depth-.248, high),
                (x, depth+.15, high), (x, depth+.15, rail-.13)]
    b.loft("gap" if heavy else "visor", [wedge(half*(i/16-1)) for i in range(33)])
    if heavy:
        for i in range(3):
            z = rail+.36+i*1.13
            r = rx*sqrt(1.-((z+.55-bay.spring)/rz)**2)
            b.box("rake", -r, r, depth-.79, depth+.21, z, z+.51, .121)
            if i == 0:
                for side in (-1, 1):
                    with b.pose(mirror=side):
                        b.box("hearth", 1.1, r-1.8, depth-.455, depth-.19, z+.52, z+.81)
    else:
        for i in (-3, -2, -1, 0, 1, 2, 3):
            x = half*i/4
            b.rod("brushed", (x*.813, depth-.32, rail-.14), (x, depth-.32, top(x)+.041), .162, n=7)

    b.box("bearing", -w+.36, w-.36, depth-.38, depth+.24, .41, rail-.11, .13)
    for sign in (-1, 1):
        with b.pose(mirror=sign):
            if heavy:
                for i in range(4):
                    low = 1.08 + i*1.61
                    x = w-2.7-.81*max(0, i-2)
                    b.box("shield" if i != 2 else "maroon", .19, x, depth-.64, depth-.25,
                          low, low+1.49, .151, .35)
                b.box("buttress", .44, 1.94, depth-.98, depth-.46, .84, rail+.09, .11)
                b.box("bearing", 1.41, 5.5, depth-1.12, depth-.42, 3.22, 5.46, .14, .44)
                b.box("enamel", 1.6, 4.73, depth-1.22, depth-.93, 4.01, 4.77)
            else:
                for i in range(3):
                    x = .33+4.896*i
                    b.box("ceramic", x, x+4.78, depth-.59, depth-.21, .97, rail+.021, .133)
                b.box("skyblue", .36, 14.72, depth-.648, depth-.545, 4.79, 6.25)
                b.box("join", .45, .96, depth-.755, depth-.47, 1.06, rail, .058)
                b.box("bearing", .76, 2.41, depth-.84, depth-.41, 3.57, 4.71, .107, .24)
                b.box("ice", 1.04, 2.08, depth-.91, depth-.73, 4.052, 4.291)
            x = w-2.28
            b.box("bearing", x-1.12, x+1.59, -.43, depth+.4, .58, 6.94, .13, .334)
            b.box("shoulder" if heavy else "brushed", x-.82, x+1.26, -.693, depth+.14, 1.5, 5.51, .12)
            b.box("sodium" if heavy else "ice", x-.177, x+.34, -.772, -.548, 1.92, 4.16)
    b.box("bearing", -half-.91, half+.91, depth-.619, depth+.041, rail-.25, rail+.21, .092)
    b.box("coaming" if heavy else "brushed", -half-.51, half+.51, depth-.814, depth-.46,
          rail-.116, rail+.21, .056)


def landing(part, bay):
    from reimagined_light_halls import sweep
    tile = partial(forecourt, bay)
    heavy = bay.house == 1
    segments = 12 if heavy else 21
    sweep(part, tile, "sill", -1, 1, 0, 1., -.42, -.092, segments)
    # Broad swept limestone flags versus a short armoured threshold.
    count = 6 if heavy else 7
    for i in range(count):
        u, v = 2*i/count-1, 2*(i+1)/count-1
        lower = i in (0, count-1)
        tone = ("shoulder" if heavy else "brushed") if lower else "step"
        sweep(part, tile, tone, u+.006, v-.006, .01, .997, -.181, .05, 2 if heavy else 3, 1, .034)
        if lower:
            trim = "maroon" if heavy else "skyblue"
            sweep(part, tile, trim, u+.053, v-.053, .28, .815, -.089, .092, 2)
        if heavy or i in (1, 5):
            for d in (.55, .7, .85):
                sweep(part, tile, "bearing", u+.052, v-.052, d-.02, d+.025, -.054, .081, 1)
    sweep(part, tile, "join", -.983, .983, .925, .988, -.065, .087, segments)


def separator(b, x, y, h, r):
    """Dust separator. The stationary vanes draw down into a narrow throat."""
    b.disc("gap", (x, y), .73*r, h-1.93, h-1.34, n=18)
    b.lathe(["bearing", "join", "louvre", "gap"], (x, y),
            [(h-.99, r*.78), (h-.48, r*.752), (h-.41, r*.684),
             (h-.73, r*.647), (h-1.76, r*.589)], n=20, loop=True)
    for k in range(9):
        a = 2*pi*k/9.
        with b.pose((x, y, h), rot=a):
            low = [(.128*r, -.051*r, -.791), (.61*r, -.268*r, -.966),
                   (.687*r, -.061*r, -.864), (.233*r, .082*r, -.76)]
            high = [(x0, y0, z+.249+.195*y0) for x0, y0, z in low]
            b.loft("buttress" if k != 4 else "brushed", [low, high])
    b.disc("bearing", (x, y), r*.237, h-1.47, h-.51, n=12)
    b.disc("join", (x, y), r*.169, h-.66, h-.354, n=10)


def compressor(b):
    """A low access casing on two blue cradles. The forward face is an intake."""
    x, z = -41.57, 3.78
    c = (x, z)
    b.box("boot", -45.49, -35.96, 7.83, 21.11, .13, 1.46, .22, 1.04)
    for y in (10.91, 17.45):
        b.box("bearing", -44.67, -38.42, y-.71, y+.71, 1.28, 2.71, .154, .36)
    b.lathe(["bearing", "join", "ceramic", "skyblue", "ceramic", "brushed",
             "deep_blue", "ceramic", "bearing", "join"],
            c, [(8.54, 2.19), (8.93, 2.71), (9.24, 2.821), (10.61, 2.68),
                (11.71, 2.68), (15.67, 2.54), (15.96, 2.68), (17.07, 2.68),
                (18.7, 2.31), (19.15, 1.83), (21.11, 1.37)], axis="y", n=16)
    b.disc("gap", c, 2.19, 8.31, 8.73, axis="y", n=16)
    b.lathe("brushed", c, [(8.12, 1.89), (8.21, 2.136), (8.69, 2.38), (8.67, 1.82)],
            axis="y", n=16, loop=True)
    for k in range(-2, 3):
        h = k*.684
        w = sqrt(3.76-h*h)
        b.plate("louvre", [(7.89, z+h+.162), (8.362, z+h-.163),
                           (8.452, z+h+.084), (7.94, z+h+.271)], x-w, x+w, axis="x")
    for a in (.96, 2.18):
        b.rod("join", (x+2.55*cos(a), 10.36, z+2.55*sin(a)),
              (x+2.55*cos(a), 16.91, z+2.55*sin(a)), .148, n=6)


def vessels(site):
    """Sun-facing service yard. A pair of filters or a steel pressure plant."""
    b, heavy = site.main, site.house == 1
    skin, rim = ("slag", "shoulder") if heavy else ("ceramic", "brushed")
    b.plate("boot", [(-46.4, 17.4), (-36., 17.4), (-27.4, 28.7), (-21.6, 32.7),
                     (-21.6, 41.), (-39.5, 43.3), (-45.46, 41.4)], .13, 1.24, bevel=.17)
    b.box("bearing", -40.86, -26.04, 25.7, 42.07, .88, 8.29, .21, 2.4)
    b.box(rim, -40.94, -25.72, 26.1, 42.39, 7.64, 8.61, .141, 2.03)
    b.box("gap", -38.61, -28.42, 41.88, 42.61, 2.1, 7.74, .153)
    for k in range(5):
        h = 2.47 + k
        b.box("join", -38.29, -28.69, 42.31, 42.93, h, h+.37, .061)
    # Braced cover and a narrow walk over the header. The pressure plant
    # lands on the ground, the filters bolt into the raised plinth.
    b.box("buttress", -42.54, -24.19, 30.72, 39.51, 6.37, 8.31, .219, 1.72)
    b.box("bearing", -41.15, -40.71, 28.27, 38.71, 1.04, 7.57, .138, .18)
    for i in range(4):
        y = 28.42+i*2.99
        b.box(rim, -41.31, -40.61, y, y+.39, 1.39, 7.89, .106)
    for i in range(2):
        x = -32.43+i*1.41
        site.tube("brass" if heavy else "brushed", [(x, 34.73, 8.22), (x, 34.73, 9.18),
                  (x, 33.71, 10.25), (x, 24.79, 10.25)], .409, joints="bearing", n=7)

    if heavy:
        # Ribbed ends are integral to each forged vessel. Pairs of straps
        # and a drain connect them to a common header in the floor.
        for x, y, h, r in ((-36.34, 36.49, 16.68, 5.), (-26.44, 35.11, 12.19, 3.99),
                           (-42.09, 24.41, 10.7, 4.13)):
            b.lathe(["bearing", "slag", "shoulder", "slag", "bearing", "shield", "slag", "coaming"],
                    (x, y), [(.69, .94*r), (2., .99*r), (h-3.1, .95*r), (h-2.6, r),
                             (h, r), (h+1.91, .923*r), (h+3.09, .69*r), (h+3.7, .33*r),
                             (h+3.79, .29*r)], n=22)
            b.disc("maroon", (x, y), r*1.03, h-2.81, h-1.81, n=22, bevel=.114)
            b.disc("bearing", (x, y), r*.28, h+3.48, h+4.09, n=10)
            b.disc("rivet", (x, y), .61, h+3.98, h+4.31, n=6)
            b.lathe(["bearing", "shoulder", "coaming"], (x, y),
                    [(h+.09, r*.98), (h+.11, r*1.051), (h+.66, r*1.032),
                     (h+.82, r*.923)], n=20, loop=True)
            for k in range(6):
                t = 2*pi*k/6
                with b.pose((x, y, h), rot=t):
                    b.plate("bearing", [(.662*r, 2.92), (.74*r, 3.04), (1.072*r, .694),
                                        (1.057*r, -2.91), (.911*r, -3.2), (.916*r, .871)],
                            -.326, .326, axis="y")
                    b.box("rake", 1.01*r, 1.127*r, -.381, .381, -.36, .34)
            b.disc("bearing", (x, y), .57*r, h+3.11, h+3.47, n=16)
            b.disc("shoulder", (x, y), .476*r, h+3.417, h+3.732, n=14)
        for i in range(2):
            x = -43.68+i*2.11
            site.tube("coaming", [(x, 24.36, 8.81), (x, 29.86, 8.81), (x+2.17, 32.24, 9.92),
                                   (-36.4, 33.96, 9.92)], .531, joints="bearing")
        for x in (-44.42, -41.46):
            site.tube("brass", [(x, 20.74, 7.21), (x, 16.69, 7.21),
                                (x, 15.58, 5.91), (x, 15.58, 1.52)], .58, joints="coaming")
        b.box("boot", -46.93, -36.74, 6.12, 19.62, .08, 2.63, .21, 1.8)
        b.lathe(["bearing", "coaming", "slag", "bearing"], (-43.11, 10.76),
                [(1.48, 3.68), (4.11, 3.68), (5.46, 3.31), (6.28, 3.22), (6.41, 2.89)], n=16)
        for j in range(5):
            y = 10.76+(j-2)*.951
            w = sqrt(8.17-(y-10.76)**2)
            b.box("shoulder", -43.11-w, -43.11+w, y-.22, y+.22, 6.12, 6.74, .126)
    else:
        # Fluted wind scoops, one taller. The annular intake opens in the
        # shade of the flared lip, with visible vanes below the crown.
        for x, y, ht, r, foot in INTAKES:
            b.lathe(["bearing", "join", skin, "skyblue", rim, "join", skin, rim, "bearing", "gap"], (x, y),
                    [(foot, r), (foot+.712, r), (foot+1.13, .82*r), (ht-5.73, .718*r),
                     (ht-4.39, .741*r), (ht-3.86, .817*r), (ht-3.6, .782*r),
                     (ht-.49, 1.047*r), (ht, .98*r), (ht, .79*r), (ht-1.76, .64*r)], n=20)
            b.disc("bearing", (x, y), 1.07*r, foot-.22, foot+.32, n=18)
            b.disc("join", (x, y), .9*r, foot+.52, foot+.85, n=18)
            for i in range(6):
                with b.pose((x, y, 0), rot=i*pi/3):
                    b.plate("brushed", [(.812*r, foot+.664), (.953*r, foot+.34),
                                        (.784*r, ht-5.73), (.71*r, ht-5.58)],
                            -.117, .117, axis="y")
            separator(b, x, y, ht, r)
        for x in (-43.84, -41.03):
            site.tube(rim, [(x, 23.5, 4.01), (x, 30.23, 4.01),
                            (x+1.26, 31.52, 4.8), (-39.91, 31.52, 5.14)], .419, joints="bearing")
        compressor(b)


def beacon(house):
    return ((3.91, 43.34, 20.64), (-1.71, 44.65, 20.82))[house]


def extractor(house):
    """Keep the running impeller clear of the swept rear edge and the hot duct."""
    return ((-9.16, 39.05, 18.6, 4.68), (-10.37, 39.42, 18.75, 5.19))[house]


def plant_room(site):
    """A ribbed cooling hood venting out over the back of the loading hall."""
    b = site.main
    sill = [(-3.92, 38.1), (6.64, 37.37), (9.24, 40.09), (9.24, 43.2),
            (7.4, 45.62), (-2.77, 45.62), (-3.92, 44.27)]
    b.plate("bearing", sill, 17.68, 20.23, bevel=.283)
    b.plate("slag", sill, 19.98, 20.68, bevel=.12)
    # The upper run leans into the haunch of the hood. A continuous casing
    # covers both pipes, leaving the hot faces of the vanes exposed.
    b.box("gap", -3.2, 7.96, 38.44, 43.64, 20.21, 20.771, .137, .66)
    for k in range(7):
        x = -2.54+k*1.52
        y = 38.64+.092*abs(k-3)
        b.plate("rake", [(x-.52, 20.46), (x+.41, 20.51), (x+.39, 20.88),
                         (x+.27, 21.066), (x-.67, 21.42), (x-.76, 21.32)],
                y, 43.17, axis="y")
    b.box("coaming", -3.48, 7.87, 43.04, 44.73, 20.13, 21.17, .17, .37)
    b.box("maroon", -.2, 7.13, 43.37, 44.38, 21.04, 21.23, .046)
    for x in (-1.51, 3.19):
        b.box("gap", x, x+3.99, 45.17, 45.86, 18.69, 20.02, .112, .31)
        b.box("hearth", x+.237, x+3.78, 45.76, 45.97, 19.08, 19.512)
        b.box("shoulder", x-.16, x+4.18, 45.22, 46.32, 19.726, 20.071, .093)
        site.anchor("flue", (x+2.01, 45.98, 19.4), .58)


def lookout(b):
    """A dark crescent of glass beneath a shade projecting from the rear wall."""
    def glass(t):
        x = 4.09+7.13*cos(t)
        y = 37.46+7.39*sin(t)
        return [(x+dx*cos(t), y+dx*sin(t), z) for dx, z in
                ((-.35, 18.01), (.0, 18.03), (.0, 20.29), (-.35, 20.29))]
    b.loft("visor", [glass(k*pi/22) for k in range(23)])
    for k in range(7):
        t = k*pi/6
        with b.pose((4.09, 37.46, 0), rot=t):
            b.box("brushed", 6.64, 7.82, -.19, .19, 18., 20.36, .088)
    shape = [(4.1 + 6.68*cos(i*pi/20), 37.41 + 6.89*sin(i*pi/20)) for i in range(21)]
    b.plate("bearing", shape, 18.03, 19.91)
    shade = [(4.09+7.82*cos(i*pi/22), 37.44+8.07*sin(i*pi/22)) for i in range(23)]
    b.plate("brushed", shade, 19.67, 20.06, bevel=.142)
    b.plate("ceramic", shade, 19.96, 20.69, bevel=.193)
    # Shaded skylights follow the crescent. Near the stern, the centre
    # stays clear for the warning lamp and its inspection cover.
    for i in range(5):
        x = -.48+i*2.08
        y = 41.92-.312*abs(i-2)**2
        b.box("bearing", x, x+1.01, 37.96, y, 20.49, 20.74, .062, .29)
        b.box("louvre", x+.13, x+.88, 38.24, y-.21, 20.71, 20.819)
    b.disc("brushed", (3.91, 43.34), 1.48, 20.45, 20.77, n=16, bevel=.1)


def headworks(site):
    """Service plant over the rear truck access. Keep the centre of the fan clear."""
    b = site.main
    heavy = site.house == 1
    trim, face = ("coaming", "slag") if heavy else ("brushed", "ceramic")
    lamp = "sodium" if heavy else "ice"
    # The platform returns along the diagonal back wall. Its recessed face
    # sits just inside the eave rather than cutting a flat ledge into the roof.
    if heavy:
        plan = [(-17.94, 36.14), (-14.83, 32.39), (-5.08, 32.39), (-1.81, 35.25),
                (6.78, 36.28), (10.91, 40.17), (10.91, 43.7),
                (7.51, 46.66), (-14.86, 46.66), (-17.94, 43.18)]
    else:
        plan = [(-15.93, 39.49), (-15.59, 36.48), (-14., 34.21), (-11.91, 33.08),
                (-8.13, 32.76), (6.8, 36.31), (11.98, 37.8), (11.52, 42.6),
                (8.53, 45.24), (5.16, 46.64), (-10.81, 46.64), (-14.31, 44.36)]
    b.plate("bearing", plan, 14.76, 17.43, bevel=.22)
    b.plate(trim, plan, 17.16, 17.86, bevel=.133)
    b.plate("buttress" if heavy else "shield", plan, 17.61, 18.27, bevel=.174)
    b.box("bearing", -10.26, 5.32, 46.11, 46.81, 15.23, 17.24, .12)
    for i in range(3):
        x = i*5.13-10.14
        b.box(lamp, x, x+4.18, 46.74, 46.96, 15.96, 16.27)
    x, y, z, r = extractor(site.house)
    b.lathe(["bearing", trim, "bearing", face, "bearing"], (x, y),
            [(17.92, r+.97), (18.35, r+1.08), (z+.23, r+.73),
             (z+.331, r+.43), (z+.3, r-.075), (17.91, r-.075)], n=32, loop=True)
    site.fan(x, y, z, r, "bearing", "join" if heavy else "brushed", 8 if heavy else 9)
    for k in range(10):
        a = k*pi/5.
        b.disc("rivet", (x+(r+.681)*cos(a), y+(r+.681)*sin(a)), .174, z+.123, z+.318, n=6)
    if heavy:
        plant_room(site)
    else:
        lookout(b)
    x, y, z = beacon(site.house)
    b.disc("bearing", (x, y), .918, z-.806, z-.148, n=12)
    vessels(site)
