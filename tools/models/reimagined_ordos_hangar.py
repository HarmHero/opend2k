"""Ordos Light Factory. Rolled bronze skins and a paired exhaust on the workshop."""
from math import acos, atan2, cos, hypot, pi, sin

COURSES = 6
JOINS = tuple(k / COURSES for k in range(1, COURSES))


def stripe(v):
    """Centre of the painted sweep, in turns across the service arch."""
    return .505 - .384 * v


def course(u, v):
    """Keep the pigment boundaries on shared vertices, even in a clay preview."""
    weight = min(1., u / .25, (1. - u) / .425)
    return u + (stripe(v) - .325) * weight


def coat(bay, u, v):
    if not bay.open_bay:
        if JOINS[0] < v < JOINS[-1] and .25 < u < .4:
            return "celadon"
        return "west_skin" if u < .575 else "west_oxide"
    return "east_skin" if u < .53 else "east_oxide"


def coordinates(bay, x, y):
    """Recover roof position from the splayed plan, independent of atlas islands."""
    import numpy as np
    # In plan, p = a + s*u + t*v + r*u*v where u is a fraction of the
    # chord. Eliminate u with the 2D cross product, then undo the arch.
    def corner(i, j):
        return np.asarray(bay(i, j)[:2], dtype=np.float64)

    a = corner(0, 0)
    s, t = corner(1, 0) - a, corner(0, 1) - a
    r = corner(1, 1) - a - s - t
    px, py = x - a[0], y - a[1]
    aa = t[1]*r[0] - t[0]*r[1]
    bb = px*r[1] - py*r[0] + t[1]*s[0] - t[0]*s[1]
    cc = px*s[1] - py*s[0]
    v = -2*cc / (bb + np.sqrt(np.maximum(0., bb*bb - 4*aa*cc)))
    chord = (px - t[0]*v) / (s[0] + r[0]*v)
    return np.arccos(np.clip(1.-2.*chord, -1., 1.)) / pi, v


def fold_start(bay, v):
    if not bay.open_bay and JOINS[0] < v < JOINS[-1]:
        return course(.25, v)
    return 0.


def recess(b, bay):
    """Turn the painted eave over a shaded bank of hose reels and intake screens."""
    # The complete arch remains at the doors and at the back. The two
    # returns close the radial cuts down to the sill.
    for depth, sign in ((JOINS[0], -1), (JOINS[-1], 1)):
        def web(u):
            a, c = (bay(course(u, v), v, -.22) for v in (depth, depth + sign*.031))
            return [(*a[:2], .32), (*c[:2], .32), c, a]

        b.loft("firebox", [web(k/40.) for k in range(12)])

    def eave(v, offset=0.):
        return bay(course(.25, v), v, offset)

    def back(v):
        x, y, z = eave(v)
        return [(x+dx, y+.28*dx, h) for dx, h in (
            (.56, .28), (1.69, .28), (1.69, z+.12), (.56, z-.12),
            (-.12, z-.76), (-.12, z-2.125), (.56, z-2.26))]

    def lip(v):
        x, y, z = eave(v)
        return [(x+dx, y, z+dz) for dx, dz in (
            (-.41, -.43), (.31, -.88), (1.22, -.57), (.44, .04), (-.18, .07))]

    stations = [j/24 for j in range(4, 21)]
    b.loft("soot", [back(v) for v in stations])
    b.loft("old_brass", [lip(v) for v in stations])
    # The two pipes disappear behind the returns, under the folded lip.
    for height, mat in ((1.24, "bronze"), (1.79, "honey")):
        def tube(v):
            x, y, z = eave(v)
            return [(x-.15+.19*cos(j*pi/3), y, z-height+.19*sin(j*pi/3)) for j in range(6)]
        b.loft(mat, [tube(v) for v in stations])
    for k in range(4):
        x, y, z = eave((k+1.5)/6.)
        h = min(z-4.11, 6.46)
        with b.pose((x, y, 0), rot=.326):
            b.box("cast", -1.6, 1.48, -2.96, 2.82, .17, h+1.14, .107, .517)
            if k in (0, 3):
                b.box("citrine", -2.15, -.88, -2., 2., .64, h+.94, .153, .196)
                b.box("tobacco", -2.34, -1.91, -1.47, 1.47, 1.33, h+.19, .092)
                for i in range(4):
                    low = 1.59+i*.197*h
                    b.box("louver", -2.58, -2.24, -1.22, 1.22, low, low+.29)
            else:
                r = min(2.78, (h+.7)*.47)
                b.lathe(["cast", "brass", "bronze", "cast", "old_brass", "cast"],
                        (0., h*.59), [(-.83, .91*r), (-1.71, r), (-1.99, r), (-2.21, .87*r),
                                      (-2.89, .78*r), (-3.04, .69*r), (-2.73, .55*r)], axis="x", n=14)
                b.disc("louver", (0., h*.59), r*.32, -3.62, -2.59, axis="x", n=10, bevel=.11)
                b.disc("cast", (0., h*.59), r*.171, -3.71, -3.58, axis="x", n=6)


def fold(bay, depth):
    """A low rolled joint with the folded edge facing away from the sand."""
    start = fold_start(bay, depth)
    for k in range(21):
        u = start + (1.-start)*k/20
        yield [bay(u, depth + d / bay.length, h) for d, h in (
            (-.33, -.135), (-.294, .18), (-.16, .43), (.16, .41), (.34, -.18))]


def bulkhead(bay):
    """Follow the roof down the outer wall, stepping up over the travelling rack."""
    for k in range(41):
        a, b = [bay(k/40, v, -.118) for v in (.962, .994)]
        # The vehicle travels diagonally across the building's footprint.
        # Reserve a little extra on the outside of its swept envelope.
        def foot(p):
            x, y, z = p
            margin = abs(x + y - 32.)
            height = 14.19 if margin < 19.5 else (9.24 if margin < 23. else .27)
            return x, y, min(z-.61, height)
        yield [foot(a), foot(b), b, a]


def cladding(b, bay):
    from reimagined_twin_roofs import frame, seal

    for v in JOINS:
        b.loft("rolled", list(fold(bay, v)))
    for i in ((6, 25, 34) if bay.open_bay else (25, 34)):
        seal(b, bay, "tobacco", (i, 1), (i, 23), .22, .087)
    frame(b, bay, .37, 1.86, "honey", .32)
    frame(b, bay, -.45, .464, "brass", .159, -1.43)
    frame(b, bay, .97, .43, "gold", .47, .061)
    b.loft("firebox", list(bulkhead(bay)))
    if not bay.open_bay:
        recess(b, bay)


def texel_scale(names):
    """Prioritise the broad bronze sheets, then the service and exhaust fittings."""
    if names & {"west_skin", "west_oxide", "celadon", "east_skin", "east_oxide", "hood"}:
        return 2.35
    if names & {"rolled", "slipway", "firebox", "jacket", "suspension", "cast", "terracotta",
                "bleached", "thimble", "burnished", "cut_steel", "fireplate", "honey", "brass",
                "skylight_slot"}:
        return 1.36
    return 1.


def prepare(site, bays):
    from functools import partial
    from reimagined_hangar_trim import trim_lod
    site.preserve_material_ids = True
    site.texel_scale = texel_scale
    site.distant_trim = trim_lod
    site.panel_finish = partial(finish, bays)
    site.paints.update(west_skin=("ab7039", .8, .26, "steel"),
                       west_oxide=("6f4426", .8, .21, "steel"),
                       east_skin=("8d562c", .77, .23, "steel"),
                       east_oxide=("6d4025", .79, .2, "steel"),
                       rolled=("d7a464", .64, .29, "steel"),
                       slipway=("dfa551", .76, .23, "steel"),
                       firebox=("473225", .81, .26, "steel"),
                       jacket=("8d683d", .79, .37, "steel"),
                       suspension=("514233", .72, .29, "steel"),
                       cast=("352a25", .82, .41, "steel"),
                       terracotta=("af5135", .79, .19, "paint"),
                       bleached=("edcc98", .71, .31, "steel"),
                       thimble=("4d4840", .59, .58, "steel"),
                       cut_steel=("aea28a", .52, .68, "steel"),
                       burnished=("ad8047", .63, .51, "steel"),
                       hood=("8d562c", .77, .23, "steel"),
                       fireplate=("73553c", .73, .36, "steel"),
                       skylight_slot=("17332f", .66, .22, "glass", .072, "35645f"),
                       louver=("82624a", .72, .36, "steel"),
                       scoured=("ecc585", .68, .31, "steel"),
                       bottle_glass=("104039", .42, .31, "glass", .028, "408680"),
                       sidelight=("57aa9d", .41, .18, "glass", .377))


# The first three spans of the vault carry no machinery.
SCOOP_START = JOINS[2]


def cowl(bay, s, v, lift=0., bed=False):
    """The back of the third join curls into a broad ventilating ridge."""
    t = max(0., min((v-SCOOP_START)/(1.-SCOOP_START), 1.))
    flare = t*t*(3.-2.*t)
    u = .283 + s * (.109 + .129*flare)
    x, y, z = bay(u, v)
    if bed:
        return x, y, z-.237
    # The crown rises in the middle. Both edges roll back into the arch
    # instead of ending in a pair of tall flat cheeks.
    h = .217 + (1.-s*s)*(.281 + flare*(4.68-1.08*s))
    return x, y, z+h+lift


def outlets(bay):
    """Stagger the draught stack and the low bleeder along the rear wall."""
    def take(u, height, radius):
        x, y, _ = bay(u, 1.)
        return (x, y+1.84, height), radius
    return (take(.291, 28.91, 2.201), take(.492, 24.36, 1.772))


def collector(bay):
    """Common exhaust casing. Join the two unequal bosses along their tangents."""
    ((x, y, _), r), ((u, v, _), s) = outlets(bay)
    span = hypot(u-x, v-y)
    yaw = atan2(v-y, u-x)

    def ring(z, width):
        half = acos((r-s)*width/span)
        arc = [(x, y, r, half, 2*pi-half), (u, v, s, -half, half)]
        row = []
        for a, b, radius, left, right in arc:
            for i in range(11):
                angle = yaw + left + (right-left)*i/10
                row.append((a+radius*width*cos(angle), b+radius*width*sin(angle), z))
        return row

    profile = ((18.47, 1.57), (19.87, 1.57), (20.36, 1.45), (20.47, 1.45),
               (20.53, 1.54), (20.78, 1.54), (20.98, 1.37))
    return ["boot", "jacket", "soot", "burnished", "rolled", "jacket"], [ring(*p) for p in profile]


def returns(bay):
    """Elbows between the flue collars and the spine of the collector."""
    for k, ((x, y, _), r) in enumerate(outlets(bay)):
        sign = -1. if k else 1.
        x += sign*.62*r
        h = 21.53
        rear = 42.64+1.24*k
        path = [(x, y, h)]
        for i in range(5):
            t = i*pi/8.
            path.append((x, rear-1.24*(1.-sin(t)), h-1.24*(1.-cos(t))))
        yield path


def cut_height(index, dy, top):
    return top if index else top+.396*dy


def flue(index, centre, radius):
    """Press a sloping wind shield on the chimney and a flat screen on the relief valve."""
    x, y, top = centre
    r = radius
    skirt = [('firebox', 20.74, 1.25, 0), ('rolled', 21.78, 1.29, 0),
             ('jacket', 21.93, 1.16, 0)]
    if not index:
        skirt += [('burnished', 24.91, .926, 0), ('rolled', 25.03, .931, 0),
                  ('burnished', 25.19, 1.02, 0), ('thimble', 25.61, 1.02, 0)]
    skirt += [('thimble', top-1.18*r, .927 if not index else 1.09, 0),
              ('burnished', top-.485*r, .902 if not index else .99, 1),
              ('thimble', top-.412*r, .934, 1),
              ('burnished', top-.154*r, .926, 1),
              ('cut_steel', top, .961, 1),
              ('soot', top, .818, 1),
              ('soot', top-.502*r, .782, 1),
              ('soot', top-1.246*r, .689, 0)]
    circle = [(sin(pi*j/10), cos(pi*j/10)) for j in range(20)]
    rows = []
    for _, height, width, bias in skirt:
        rows.append([(x+a*r*width, y+b*r*width, cut_height(index, bias*b*r*width, height))
                     for a, b in circle])
    return [mat for mat, *_ in skirt[:-1]], rows


def exhaust(site, bay):
    b = site.main
    bands, rows = collector(bay)
    b.loft(bands, rows)
    site.cowl_pins.extend(rows[-1][::2])
    # A ribbed inspection cover fits between the two necks. The drain
    # elbows return on the far side, leaving its fasteners accessible.
    ((x, y, _), _), ((u, v, _), _) = outlets(bay)
    with b.pose((x+.538*(u-x), y+.538*(v-y), 0), rot=atan2(v-y, u-x)):
        b.box("firebox", -2.02, 2.02, -1.88, 1.88, 20.86, 21.17, corner=.414)
        for i in range(-2, 3):
            t = i*.712
            b.box("burnished", t-.135, t+.135, -1.784, 1.784, 21.09, 21.396, corner=.124)
    for index, ((x, y, top), r) in enumerate(outlets(bay)):
        bands, rows = flue(index, (x, y, top), r)
        b.loft(bands, rows)
        for k in (2, -4, -3, -1):
            site.cowl_pins.extend(rows[k][::2])
        if not index:
            # The jacket carries the taller stack. The ribs finish under
            # its clamp so the bare upper sleeve can expand when hot.
            for j in range(8):
                with b.pose((x, y, 0), rot=pi*j/4):
                    b.rod("bronze", (r*1.17, 0, 21.84), (r*.948, 0, 25.27), .164, n=5)
        for j in range(-2, 3):
            dy = j*r*.296
            z = cut_height(index, dy, top) - r*(.177 if index else .393)
            half = r*(.852**2-(dy/r)**2)**.5
            b.rod("burnished" if index else "louver", (x-half, y+dy, z), (x+half, y+dy, z),
                  r*(.071 if index else .044), n=5)
        # A narrow soot line separates the sockets from the cast lid.
        b.lathe(["soot", "fireplate", "burnished", "burnished", "jacket"], (x, y),
                [(20.86, r*1.39), (21.17, r*1.39), (21.28, r*1.29),
                 (21.36, r*1.46), (21.61, r*1.46), (21.72, r*1.313)], n=20)
        # Stagger the bolt holes between the chimney's ribs.
        for j in range(8):
            t = (j+.5)*pi/4
            b.disc("thimble", (x+r*1.348*cos(t), y+r*1.348*sin(t)), r*.098, 21.49, 21.878, n=6)
        site.anchor("vent", (x, y, top+.08), .38*r)

    for path in returns(bay):
        x, y, z = path[-1]
        b.disc("brass", (x, y), .86, 20.23, 20.75, n=10, bevel=.121)
        for a, end in zip(path, path[1:]):
            b.rod("louver", a, end, .455)
        b.rod("brass", (x, y-1.93, 21.53), (x, y-1.47, 21.53), .563)


def lantern(site, bay):
    """Put the exhaust on the rear wall. Flash its inlet into the curve of the roof."""
    b = site.main
    site.cowl_pins = []
    deck = [(-7.38, 32.39), (1.14, 31.32), (14.21, 36.44), (16.71, 40.55),
            (15.1, 43.61), (10.91, 45.45), (-5.85, 45.45), (-7.38, 43.67)]
    b.plate("boot", deck, 14.76, 19.13, bevel=.254)
    b.plate("brass", deck, 18.59, 19.47, bevel=.16)
    b.plate("fireplate", deck, 19.37, 19.81, bevel=.137)
    b.box("fireplate", -6.21, 10.83, 37.71, 44.88, 19.67, 20.43, .22, .549)
    for x in (-5.85, .141, 6.15):
        b.box("louver", x, x+5.73, 44.704, 45.86, 15.23, 18.61, .115, .29)
        b.box("soot", x+.43, x+5.27, 45.38, 45.94, 15.81, 18.11)
        for z in (16.21, 16.91, 17.61):
            b.box("bronze", x+.368, x+5.35, 45.43, 46.23, z, z+.19)

    def cover(mat, left, right, start, end, lower, upper, along=1, across=6):
        rows = []
        span = [left+(right-left)*i/across for i in range(across+1)]
        for j in range(along+1):
            v = start + (end-start)*j/along
            bed = [cowl(bay, s, v, lower or 0., bed=lower is None) for s in span]
            cap = [cowl(bay, s, v, upper) for s in reversed(span)]
            site.cowl_pins.extend(cap)
            rows.append(bed+cap)
        b.loft(mat, rows)

    # Each course meets the raised crown at a folded seam. The air slots
    # lie in a dark rebate between the returned edges of the sheet.
    cover("firebox", -1., 1., SCOOP_START, .997, None, .0, 12, 8)
    cover("hood", -.98, .98, SCOOP_START, .607, -.118, .177, 3, 10)
    cover("skylight_slot", -.911, .911, .606, .679, -.143, .079, 3, 10)
    for i in range(-3, 4):
        x = i*.234
        cover("firebox", x-.019, x+.019, .603, .665, -.084, .216, 2, 1)
    cover("louver", -.873, .873, .627, .638, .037, .329, 1, 10)
    cover("hood", -.971, .971, .661, .996, -.155, .311, 9, 10)
    # The upper run sits on the same pair of seams as the outer vault.
    # A returned leading lip shades the intake, with a second skin below.
    for v in JOINS[-2:]:
        cover("burnished", -1., 1., v-.009, v+.013, .071, .672, 1, 10)
    for sign in (-1., 1.):
        a, b1 = sorted((.863*sign, sign))
        cover("burnished", a, b1, SCOOP_START, .986, -.253, .337, 13, 3)

    def back_wall(s):
        x, y, z = cowl(bay, s, .988)
        return [(x, y-.71, 15.26), (x, y+.392, 15.26), (x, y+.392, z+.067), (x, y-.71, z)]
    b.loft("old_brass", [back_wall(i/10) for i in range(-10, 11)])
    # Inspection hatch on the cold side of the stack, high enough to
    # keep the sand out of the latches.
    b.box("bronze", -5.77, -.77, 38.05, 42.76, 20.21, 20.63, .105, .537)
    b.box("soot", -5.53, -.98, 38.35, 42.43, 20.54, 20.76, .07, .346)
    for i in range(6):
        y = 38.68 + i*.616
        b.box("louver", -5.22, -1.25, y, y+.331, 20.61, 20.91, .095)
    exhaust(site, bay)


def pumps(b, bottles):
    """Two low pressure vessels leave the open section of the arch accessible."""
    b.plate("boot", [(-46.4, 15.91), (-43.63, 12.5), (-37.32, 12.5), (-35.33, 30.67),
                     (-42.29, 30.67), (-46.4, 23.41)], .078, .971, bevel=.152)
    b.box("boot", -39.06, -31.82, 25.92, 33.77, .08, .68)
    for i, (x, y, r, h) in enumerate(bottles):
        b.disc("bronze", (x, y), r, .57, 1.42, n=14, bevel=.106)
        b.lathe(["tobacco", "brass", "old_brass", "juniper", "bronze", "honey", "rolled",
                 "citrine", "gold", "firebox"], (x, y),
                [(1.37, .88*r), (2., .91*r), (2.31, .88*r), (h-1.6, .927*r),
                 (h-1., .955*r), (h-.28, r), (h, .967*r), (h+.36*r, .936*r),
                 (h+.694*r, .738*r), (h+.858*r, .436*r), (h+.872*r, .29*r)], n=16)
        b.disc("tobacco", (x, y), .332*r, h+.86*r, h+.963*r, n=12, bevel=.084)
        b.disc("louver", (x, y), .236*r, h+.937*r, h+1.051*r, n=6)
        b.disc("cast", (x, y), .949*r, 2.56, 2.91, n=14)
        b.rod("old_brass", (x, y, 4.43), (-32., y, 4.43), .72, n=10)
        if i:
            px, py = bottles[i-1][:2]
            for dx in (-.8, .8):
                b.rod("honey", (px+dx, py, 5.88), (x+dx, y, 5.88), .338)
    # A sand baffle folds out of the side wall just ahead of the reels.
    b.plate("boot", [(-38.75, -3.27), (-34.45, -5.23), (-27.58, -4.6),
                     (-31.44, 13.1), (-38.74, 13.1)], .162, 1.06, bevel=.128)
    for x in (-35.12, -32.93):
        b.rod("brass", (x, -2.94, 1.26), (x-.956, 5.19, 1.26), .24)
    # A return manifold links the vessels to the low side of the condenser.
    # Keep it on the existing shelf and leave the spinning impeller clear.
    for z, x in ((5.13, -38.55), (3.91, -36.97)):
        b.rod("cast", (x, 25.57, z), (x, 36., z), .517)
        for y in (28.61, 32.87):
            b.rod("brass", (x, y, z), (x, y+.52, z), .697)
    with b.pose((-27.13, 33.112, 0), rot=.362):
        b.box("cast", -3.99, 4.08, -2.93, 2.68, 7.64, 10.77, .23, .62)
        b.box("bronze", -4.11, 4.19, -2.96, 2.86, 10.11, 10.77, .117, .67)
        b.box("cast", -3.71, 3.79, -2.42, 2.42, 10.61, 10.81, .063, .35)
        for i in range(7):
            x = -3.33+i*1.029
            b.box("louver", x, x+.58, -2.24, 2.21, 10.77, 11.32, .114)
        for v in (-1.84, 1.89):
            b.rod("brass", (-3.82, v, 11.31), (3.87, v, 11.31), .154, n=6)


def shutter(b, bay, depth, arch):
    """Inset fanlight over two sealed sliding leaves. The right interlock covers the guide."""
    arch("brass", 1.47, 2.4, .44)
    arch("scoured", 1.94, 2.24, .498)
    arch("firebox", 2.46, 2.88, .22)
    arch("bronze", 3.02, 3.33, .18)
    # Radial glazing has a different rhythm from the vertical closure.
    for i in range(7):
        a = .218 + i*.0812
        def spoke(t):
            def at(r, d):
                return ((bay.radius-r)*cos(pi*t), depth+d, bay.spring+(bay.rise-r)*sin(pi*t))
            return (at(3.35, .038), at(3.35, -.121), at(5.41, -.121), at(5.41, .038))
        b.loft("bottle_glass", [spoke(a+j*.0179) for j in range(5)])
    b.box("tobacco", -15.96, 15.96, depth-.37, depth+.26, 6.87, 7.96, .119)
    b.box("brass", -15.62, 15.62, depth-.422, depth-.32, 7.61, 7.94)
    b.box("soot", -.249, .249, depth-.53, depth+.19, .41, 9.91)
    for sign in (-1, 1):
        with b.pose(mirror=sign):
            for i, width in enumerate((16.82, 16.09, 14.37)):
                z = 1.41 + 1.84*i
                b.box("firebox", .186, width, depth-.329, depth+.12, z, z+1.79, .068)
                b.box("honey", .27, width-.276, depth-.448, depth-.218, z+.086, z+1.655, .052)
            b.box("gold", .301, 1.119, depth-.534, depth+.02, 1.23, 8.53, .096, .138)
            b.box("bronze", 8.83, 9.46, depth-.574, depth+.07, .963, 7.17, .086)
            b.box("keel", 1.97, 8.19, depth-.591, depth+.08, 6.73, 7.53, .086)
            b.box("sidelight", 2.4, 7.73, depth-.64, depth-.46, 6.947, 7.33)
            b.box("boot", .16, 16.8, depth-.609, depth+.19, .419, 1.48)
            b.box("rolled", .289, 16.37, depth-.72, depth-.43, 1.22, 1.637, .068)


def ramp(bay, u, v):
    reach = 12.46 + .74*u - 5.65*max(0., (abs(u)-.49)/.51)
    s = bay.middle + u * (18.94-1.88*v) - 1.16*v
    return bay.at(s, 1.05 - v*(1.05+reach), 1.252-.695*v)


def landing(part, bay):
    """A worn roller sill and sloping loading ramp for the closed door."""
    from reimagined_light_halls import sweep

    def slab(u, v):
        return ramp(bay, u, v)

    sweep(part, slab, "boot", -1, 1, 0, 1.03, -.35, -.129, 24)
    for sign in (-1., 1.):
        def edge(mat, a, b, near, far, top, steps=3):
            u, w = sorted((sign*a, sign*b))
            sweep(part, slab, mat, u, w, near, far, -.16, top, steps, 2, .038)

        edge("tobacco", .002, .468, .011, .994, .021)
        for j in range(3):
            edge("slipway", .006, .432, .028+j*.309, .328+j*.309, .078)
        edge("old_brass", .436, .557, .023, .989, .095)
        edge("rolled", .441, .471, .024, .975, .142, 1)
        edge("firebox", .481, .512, .146, .822, .122, 1)
        edge("brass", .535, .761, .027, .979, .054)
        edge("tobacco", .758, .996, .027, .977, .047)
        edge("gold", .859, .905, .034, .934, .108)
        for i in range(5):
            f = .13 + i*.16
            edge("boot", .574, .718, f, f+.051, .098, 1)
    sweep(part, slab, "brass", -.992, .992, .935, .992, -.17, .124, 24)
    # A cast, tapered interlock covers the rack at the end of the guide.
    # A shadow under the canopy protects the small approach lamp.
    with part.pose(bay.at(bay.middle+12.36, -3.09, 0.), rot=bay.yaw):
        part.box("tobacco", -3.42, 3.38, -6.31, 2.82, .11, 1.21, .135, .816)
        part.box("terracotta", -3.21, 3.18, -6.61, 2.79, .88, 1.34, .103, .616)
        part.box("cast", -2.377, 2.624, -4.92, 3.28, 1.11, 5.41, .164, .499)
        part.box("bronze", -2.34, 2.19, -.57, 3.45, 4.33, 7.85, .179, .245)
        for k in range(3):
            part.box("old_brass", -1.68, 1.27, -5.43, -4.66, 1.92+.661*k, 2.25+.661*k, .054)
        part.box("cast", -2.26, 2.71, -5.66, -.46, 4.26, 5.72, .138, .36)
        part.box("turquoise", -.41, 2.64, -5.91, -5.23, 4.54, 5.28, .118)
        # Sloped bogie hood with a rubbed steel edge over the guide.
        def rib(y, h, r):
            return [(s*r, y, h+z) for s, z in (
                (-1., -1.29), (-1., -.716), (-.81, -.12), (-.5, .08),
                (.31, .12), (.754, -.09), (.994, -.613), (.994, -1.29))]
        part.loft(["bleached", "brass", "bleached", "cast", "jacket"],
                  [rib(*station) for station in (
                      (-6.14, 6.51, 2.39), (-5.53, 6.79, 2.72), (-4.65, 7.24, 2.98),
                      (-1.54, 8.47, 3.08), (-.8, 8.59, 2.86), (2.78, 8.59, 2.88))])
        for x in (-2.67, 2.69):
            part.box("old_brass", x-.24, x+.24, -4.28, 1.64, 1.46, 5.88, .16)
            part.disc("terracotta", (x, -3.91), .71, 1.23, 1.78, n=10, bevel=.128)
            part.rod("cast", (x, -.72, 6.94), (x, -4.67, 4.73), .46, n=10)
            part.rod("louver", (x, -4.33, 4.93), (x, -5.66, 2.03), .29, n=8)
            part.rod("bronze", (x*.898, -1.21, 8.29), (x*.831, -5.23, 6.65), .183)
        part.box("cast", -1.86, 1.93, .12, 2.32, 8.29, 8.74, .087, .365)
        for j in range(3):
            y = .37+j*.57
            part.box("louver", -1.48, 1.56, y, y+.317, 8.66, 8.93, .054)


def guide_distance(bay, x, y):
    s = (x-bay.start[0])*cos(bay.yaw) + (y-bay.start[1])*sin(bay.yaw)
    return abs(abs(s)-4.86)


def outcrop(rows, x, y, radius, height):
    """Undercut the soft beds, leaving sloping caps on the two eastern spurs."""
    worn = [rows[0]]
    for row in rows[1:]:
        level = []
        for (u, v, z), (px, py, _) in zip(row, rows[0]):
            t = min(1., z/height)
            a, b = (px-x)/radius, (py-y)/radius
            ridge = sin(1.11*px-.73*py)
            tilt = .132*a - .114*b + .066*ridge
            # The two faces of a split ledge wear at different rates.
            shelf = .124*sin(z*1.03+.63*ridge)*t*(1.-t)
            width = 1.-(.384+.061*ridge)*t*t + shelf
            level.append((x+(u-x)*width-.128*radius*t, y+(v-y)*width-.074*radius*t,
                          z*(.87+.068*sin(x*.79)+tilt)))
        worn.append(level)
    return worn


def finish(bays, lookup, ids, pos, ao, lattice, field, colour, tint, rough, metal):
    """Sun-bleached alloy streaked across the grain by sand and down the arch by oxide.

    All fields run in physical space. Reuse the same grain, seam shadows and
    embossing under the paint, including where a folded joint crosses it.
    """
    import numpy as np

    def ease(t, a, b):
        s = np.clip((t-a)/(b-a), 0., 1.)
        return s*s*(3.-2.*s)

    def mix(a, b, weight):
        return a + (b-a) * weight[:, None]

    def rgb(*c):
        return np.asarray(c, np.float32)

    relief = np.zeros_like(ao)
    if "sunstone" in lookup:
        # A single outcrop cut by two fractures. Tilted bedding continues
        # across the pieces, with oxide collecting in the softer seams.
        stone = np.isin(ids, [lookup[n] for n in ("sunstone", "mesa", "redstone") if n in lookup])
        p = pos[stone]*32.
        if p.size:
            x, y, z = p.T
            fleck = field(lattice, p[None, ...], (.217, .196, .137), 35)[0]
            strata = field(lattice, p[None, ...], (2.31, 2.67, .82), 39)[0]
            wash = field(lattice, p[None, ...], (.609, .69, 3.74), 31)[0]
            h = z-.223*x+.137*y+.41*strata+.136*fleck+.226*wash
            wave = np.sin(h*1.37+1.11*np.sin(h*.61))
            fine = np.sin(h*8.15+.53*wave)
            seam = (1.-ease(wave+.31*fine, -1.137, -.84))*ease(.52*wash+.44*strata, -.48, .26)
            exposed = np.clip(.46+.113*wave+.068*fine+.262*strata+.218*wash+.146*fleck
                              -.112*seam+.195*ease(z, 7., 15.), 0., 1.)
            pigment = mix(rgb(.39, .202, .123), rgb(.959, .679, .406), exposed)
            sand = 1.-ease(z+strata+fleck*.31, .75, 4.)
            pigment = mix(pigment, rgb(.852, .613, .358), sand*.447)
            colour[stone] = pigment*(.63+.37*ao[stone, None])
            metal[stone] = .014
            rough[stone] = np.clip(.911+.047*fleck+.033*seam, .84, .97)
            relief[stone] = .11*wave-.159*seam+.071*fine+.16*fleck+.119*strata
    if "cast" in lookup:
        # Recessed components keep their dark oxide wherever the larger
        # sand wash would otherwise make the whole door the same colour.
        for name, dry, wet, metallic in (
                ("cast", (.118, .097, .082), (.372, .261, .176), .33),
                ("bleached", (.681, .435, .198), (.999, .934, .738), .24),
                ("terracotta", (.387, .151, .076), (.775, .348, .138), .16)):
            keep = ids == lookup[name]
            pts = pos[keep][None, ...] * 32.
            if not pts.size:
                continue
            tarnish = field(lattice, pts, (1.44, 1.94, 1.16), 27)[0]
            scratches = field(lattice, pts, (.19, 1.006, .31), 19)[0]
            blend = np.clip(.584+.373*tarnish+.263*scratches, 0., 1.)
            pigment = mix(rgb(*dry), rgb(*wet), blend)
            colour[keep] = pigment*(.727+.273*ao[keep, None])
            metal[keep] = metallic+.084*scratches
            rough[keep] = .762+.073*tarnish-.085*scratches
            relief[keep] = .16*scratches+.12*tarnish
    # Wind-polished folds catch a fine continuous line. Reducing the
    # scale of the grit on these strips keeps the edge legible at distance.
    if "rolled" in lookup:
        folded = ids == lookup["rolled"]
        p = pos[folded][None, ...]*32.
        if p.size:
            ridge = field(lattice, p, (2.47, 2.92, .532), 37)[0]
            grain = field(lattice, p, (.201, .283, .165), 14)[0]
            shine = np.clip(.717+.123*ridge+.104*grain, .19, .996)
            gold = mix(rgb(.344, .196, .116), rgb(.996, .792, .485), shine)
            colour[folded] = .41*colour[folded]+.59*gold*(.564+.436*ao[folded, None])
            metal[folded] = .309+.071*grain
            rough[folded] = .697-.085*ridge+.079*grain
    if "thimble" in lookup:
        # Distinguish the heat-tempered sleeve, its retaining bands and the
        # cold rolled edge. Deposits follow the angled cut around the stack.
        parts = ("thimble", "burnished", "cut_steel", "jacket", "fireplate")
        select = np.isin(ids, [lookup[n] for n in parts if n in lookup])
        p = pos[select]*32.
        if p.size:
            x, y, z = p.T
            mat = ids[select]
            temper = field(lattice, p[None, ...], (2.18, 3.04, 1.16), 29)[0]
            grain = field(lattice, p[None, ...], (.174, .522, .297), 17)[0]
            drag = field(lattice, p[None, ...], (.324, .286, 2.48), 19)[0]
            hot, drift = np.zeros_like(z), np.zeros_like(z)
            for i, ((sx, sy, height), radius) in enumerate(outlets(bays[1])):
                t = np.hypot((x-sx)*1.17, y-sy)
                above = (z-cut_height(i, y-sy, height))/radius
                edge = above+.112*grain+.082*drag
                hot += (1.-ease(t, 1.31*radius, 1.79*radius))*ease(edge, -1.32, -.183)
                drift += (1.-ease(t+.63*temper+.417*grain, radius, 4.12*radius))*ease(y, 22., sy)
            soot = np.clip(.47*drift+.098*temper+.076*drag+.091*grain, 0., .77)
            body = mix(rgb(.416, .245, .133), rgb(.879, .577, .266),
                       np.clip(.515+.24*temper+.139*drag+.151*grain, 0., 1.))
            body = mix(body, rgb(.167, .149, .139), soot)
            # The face of the inspection ledge is pressed black iron.
            if "fireplate" in lookup:
                body = mix(body, rgb(.211, .174, .149), .56*(mat == lookup["fireplate"]))
            plated = (mat == lookup["burnished"]) | (mat == lookup["cut_steel"])
            steel = mat == lookup["thimble"]
            body = mix(body, rgb(.882, .619, .344), plated*(.621+.16*grain))
            # The blue-grey heat bloom runs between the clean band and the
            # carbonised edge. Keep only a thin flash of metal on the lip.
            sleeve = mix(rgb(.464, .294, .183), rgb(.237, .246, .263), ease(hot, .07, .71))
            sleeve = mix(sleeve, rgb(.131, .116, .117), ease(hot, .66, 1.))
            body = mix(body, sleeve, steel.astype(np.float32))
            body = mix(body, rgb(.507, .393, .271), hot*.62*plated)
            bare = mat == lookup["cut_steel"]
            body = mix(body, rgb(.639, .589, .516), bare.astype(np.float32))
            body *= (1.+.139*grain+.11*drag+.055*temper)[:, None]
            colour[select] = body*(.628+.372*ao[select, None])
            metal[select] = .307+.113*plated+.246*bare+.104*steel-.129*soot-.141*hot*steel
            rough[select] = .731-.116*plated-.084*bare+.086*soot+.117*grain
            relief[select] = .097*grain+.074*drag+.051*soot
    if "slipway" in lookup:
        strip = ids == lookup["slipway"]
        xyz = pos[strip] * 32.
        if xyz.size:
            p = xyz[None, ...]
            rust = field(lattice, p, (2.43, 3.84, 1.), 33)[0]
            grit = field(lattice, p, (.219, .216, .38), 15)[0]
            d = guide_distance(bays[0], xyz[:, 0], xyz[:, 1])
            polished = 1.-ease(d+.26*grit, .42, 1.54)
            wear = .19*rust + .091*grit - .159*polished
            warm = np.clip(.827 + wear, 0., 1.)
            pigment = mix(rgb(.484, .252, .092), rgb(1., .87, .445), warm)
            colour[strip] = pigment * (.76+.24*ao[strip, None])
            rough[strip] = .83 - .16*polished + .059*grit
            metal[strip] = .18 + .19*polished
            relief[strip] = .114*grit-.28*polished
    for bay in bays:
        names = ("east_skin", "east_oxide", "hood") if bay.open_bay else ("west_skin", "celadon", "west_oxide")
        take = np.isin(ids, [lookup[n] for n in names if n in lookup])
        if not np.any(take):
            continue
        p = pos[take] * 32.
        u, v = coordinates(bay, p[:, 0], p[:, 1])
        u, v = u.astype(np.float32), v.astype(np.float32)
        scale = .5*pi*(bay.radius + bay.rise)
        x = u*scale
        y = v*bay.length

        # A continuous sheet from eave to eave. Offsets decorrelate the
        # spattered bloom, the leached patches and narrow wind tracks.
        sheet = np.stack((x, y+.038*x, p[:, 2]), axis=-1)[None, ...]
        def noise(a, b, seed):
            return field(lattice, sheet, (a, b, 13.), seed + 17*int(bay.open_bay))[0]

        cloud = noise(6.7, 7.1, 5)
        patch = noise(2.4, 3.48, 7)
        flake = noise(.63, .69, 13)
        grit = noise(.185, .202, 11)
        runs = noise(5.6, .39, 19)
        scratches = noise(2.3, .128, 27)
        scab = .39*patch + .29*cloud + .34*flake + .24*grit + .17*runs
        patina = ease(scab, .08, .68)
        ferric = ease(.69*scab + .34*runs + .1*scratches, .22, .61)
        pits = ease(.52*grit + .37*flake + .39*scab, .38, .79)
        wash = ease(.45*runs - .39*patch + .38*scratches - .24*scab, .24, .71)
        lap = (v*COURSES) % 1.
        distance = np.minimum(lap, 1.-lap) * bay.length / COURSES
        root = 1.-ease(distance, .28, .79 + .18*patch)
        drift = (1.-ease(lap, .06, .37)) * ease(.34*cloud + .56*patch + .34*runs, -.46, .71)
        # Exposed, sand-polished brass runs down one shoulder. The wind
        # sees a different length of metal on either side of the valley.
        crest = (.615-.21*v if bay.open_bay else stripe(v)+.125) + .043*cloud + .014*runs
        sheen = np.exp(-((u-crest)/(.194 if bay.open_bay else .166))**2)
        haze = np.clip(.11 + .16*cloud + .115*patch + .084*runs + .049*flake
                       + .045*grit + .087*(lap-.5) + .12*wash + .038*scratches, -.31, .49)
        brass = np.clip(.117 + .172*np.sin(u*pi) + (.553 if bay.open_bay else .685)*sheen
                        + 1.12*haze - .257*patina, 0., 1.)
        # Sand scours the outer shoulder pale. The inside of the gutter
        # collects a cooler, almost black oxide between the two arches.
        inner = u if bay.open_bay else 1.-u
        runoff = (1.-ease(inner+.018*patch+.023*runs, .04, .282)) * (.89+.11*flake)
        base = mix(rgb(.203, .107, .061), rgb(.977, .734, .377), brass)
        base = mix(base, rgb(.533, .231, .093), ferric*.598)
        base = mix(base, rgb(.246, .199, .162), patina*.41)
        base = mix(base, rgb(.98, .804, .531), wash*.426)
        base = mix(base, rgb(.276, .118, .068), pits*.634)
        base = mix(base, rgb(.179, .143, .119), .416*runoff)
        # Form the hood from the same metal as the vault. Smoke darkens
        # only the high end of the last span, leaving the seam continuous.
        if bay.open_bay and "hood" in lookup:
            soot = ease(v+.025*runs+.011*grit, .785, 1.)*(ids[take] == lookup["hood"])
            base = mix(base, rgb(.211, .153, .108), .55*soot)
        # Abrasion scours one edge of the joint. Carry the soft highlight
        # across the bronze and through the painted ends without a decal.
        sun = ease(lap, .27, .824)*(1.-ease(lap, .856, 1.))
        sun *= np.clip(.58 + .317*cloud + .11*grit + .28*sheen - .31*patina, 0., 1.)
        base = mix(base, rgb(1., .867, .576), sun*(.192+.373*sheen))

        # One wide swathe of pigment over the middle four courses. Its
        # side erodes unevenly, wearing down to bronze and then oxide.
        amount = np.zeros_like(u)
        if not bay.open_bay:
            inside = np.minimum((.075 - abs(u-stripe(v)))*scale,
                                np.minimum(v-JOINS[0], JOINS[-1]-v)*bay.length)
            edge = inside + .26*flake + .163*patch + .111*grit
            eroded = np.maximum(.7*pits, ease(.53*scab+.26*grit+.32*runs, .26, .64))
            amount = ease(edge, -.19, .23) * (1.-.84*eroded)
            primer = mix(rgb(.249, .33, .319), rgb(.889, .934, .842),
                         np.clip(.231 + haze + .551*sun + .175*sheen - .31*ferric, 0., 1.))
            base = mix(base, primer, amount)

        # Dust piles against the lap on its lee side. The narrow shadow
        # at the foot of the standing rib survives into the distant mesh.
        base = mix(base, rgb(.762, .558, .319), drift*.37)
        # A line of countersunk fasteners follows the high side of each
        # standing seam. Thin trails of oxide wash down from the heads.
        station = (x+.17*(v*COURSES).astype(int)) % 3.71
        run = (lap-.189) * bay.length / COURSES
        r = np.hypot(station-1.855, run)
        screw = 1.-ease(r, .097, .21)
        drain = np.where(u < .5, station, 3.71-station)
        stain = (1.-ease(abs(run+.071*flake), .01, .293)) * ease(drain, .08, 1.86)
        stain *= (drain < 1.855)*np.clip(.67+.48*patch+.34*scratches, 0., 1.)
        bevel = ease(r, .106, .19)*(1.-ease(r, .206, .32))
        base = mix(base, rgb(.361, .145, .053), .62*stain)
        base = mix(base, rgb(.194, .115, .063), .776*screw)
        base = mix(base, rgb(.956, .794, .537), .416*bevel)
        base *= (1. + .064*grit + .063*scratches - .37*root - .081*patina)[:, None]
        base *= (.79 + .21*ao[take, None])
        colour[take] = base
        tint[take] = amount * (.952-.225*drift-.174*root-.108*patina-.126*sun)
        rough[take] = np.clip(.77+.086*flake+.113*patina-.086*sheen+.09*drift+.067*grit, .566, .954)
        metal[take] = (.124 + .171*brass) * (1.-.61*amount) * (1.-.69*patina)
        relief[take] = .121*scratches + .126*flake - .272*pits + .12*drift - .25*root - .283*screw + .121*bevel
    return relief
