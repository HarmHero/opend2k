"""Retractable service arms for the Reimagined repair pad.

Run with Blender as for reimagined_repair_pad_v2.py. The stationary platform
and the coloured guide lights keep their existing coordinates. The two
machines fold back onto their own rail segments in the GLB's rest pose.
"""
import math
import sys
from pathlib import Path

from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import reimagined_repair_pad_v2 as pad  # noqa: E402

BC, K, P = pad.BC, pad.K, pad.P
UP = Vector((0, 0, 1))
RADIUS = 44.8
HINGE = 8.25
BOOM = 18.3
LINK = 18.3
HEIGHT = 8.0
BASE_FINISH = BC.SURFACE_EXTRA


def mounted(parts, label, pivot, direction, pin, movable):
    """The runtime link frame has +Y along the link, +Z along the pin.
    A fixed, posed mesh also works with Building life off or an older viewer.
    """
    y = Vector(direction).normalized()
    x = y.cross(pin).normalized()
    z = x.cross(y)
    basis = Matrix((x, -z, y)).transposed().to_4x4()
    basis.translation = pivot
    for part in parts:
        part.data.transform(basis)
    movable.append((parts, label, tuple(pivot), "fixed"))


def bearing(parts, at, radius, width, colour="rail"):
    def rod(r, start, end, mat, seg=12):
        return K.tube("pin", (0, start, at), (0, end, at), r, mat, seg)
    parts.append(rod(radius, -width, width, "steel_dk", 16))
    for sign in (-1, 1):
        a = width * sign
        parts.append(rod(radius * .84, a, a + .17 * sign, colour))
        parts.append(rod(radius * .52, a + .15 * sign, a + .26 * sign, "rubber"))
        parts.append(rod(radius * .35, a + .23 * sign, a + .36 * sign, "grating", 6))


def cradle():
    parts = [K.cyl("slew", (0, 0), 2.74, -2.54, -1.96, "steel_dk", 16),
             K.cyl("shroud", (0, 0), 2.84, -2.02, -1.55, "rail", 16, 2.33)]
    for s in (-1, 1):
        a, b = sorted((s * 1.27, s * 1.95))
        parts.append(K.box("bracket", -1.48, 1.48, a, b, -1.69, .39, "crate", .11, .79))
    bearing(parts, 0, 1.38, 1.96, "hz_y")
    return parts


def link(length, second):
    # Recessed bed for the pair of return hoses. Shielding is a separate
    # shell over the structure, with a different end casting at each pin.
    w = .91 if second else 1.06
    parts = [K.box("spar", -w, w, -.75, .75, .43, length - .72, "steel_dk", .13, .82),
             K.box("sleeve", -1.05 * w, w, -.95, .95, 1.23, .62 * length, "service", .14, .87)]
    for s in (-1, 1):
        lo, hi = sorted((s * .87, s * 1.10))
        parts.append(K.box("cheek", -.81 * w, .74 * w, lo, hi, 2.11, 9.91, "crate_dk", .07))
        parts.append(K.box("inlay", -.63 * w, .38 * w, lo - .02, hi + .02, 2.96, 7.97, "h_plate"))
        for j in range(3):
            parts.append(K.box("tab", -.54, .41, lo - .05, hi + .05, 8.29 + .44*j, 8.5 + .44*j, "hz_k"))
        x = w * s
        parts.append(K.tube("ram", (x, 0, 1.67), (x, 0, 10.77), .45, "rubber", 10))
        parts.append(K.tube("ring", (x, 0, 10.3), (x, 0, 11.02), .52, "rail", 10))
        parts.append(K.tube("plunger", (x, 0, 10.85), (x * .91, 0, length - 1.19), .28, "grating", 10))
    for i in range(2):
        x = -.45 + .9*i
        points = ((x, .71, 10.2), (x, 1, 11.03), (x, .96, 14.19), (x * .94, .72, length - .86))
        for a,b in zip(points, points[1:]):
            parts.append(K.tube("hose", a, b, .16, "copper" if i else "rubber", 7))
    parts.extend([K.box("ferrule", -.91, .91, -.88, 1.16, 13.75, 14.37, "rail", .06),
                  K.box("knuckle", -1.04, 1.04, -1.04, 1.04, length - 2.5, length - .34, "service", .12),
                  K.box("patch", -.76, .76, -1.07, 1.07, length - 2.18, length - 1.69, "stencil_lt")])
    bearing(parts, length, 1.31 if second else 1.63, 1.38 if second else 1.74, "rail")
    return parts


def head():
    return [K.cyl("cuff", (0, 0), 1.28, .52, 1.97, "steel_dk", 12),
            K.cyl("insulator", (0, 0), 1.31, 1.63, 2.72, "stencil_lt", 12, 1.08),
            K.cyl("focus", (0, 0), 1.15, 2.63, 3.25, "rubber", 12, .78),
            K.cyl("nozzle", (0, 0), .71, 3.16, 4.31, "copper", 10, .45),
            K.cyl("pin", (0, 0), .32, 4.30, 5.35, "grating", 10, .18),
            K.cyl("collar", (0, 0), 1.3, 1.21, 1.57, "lamp", 12)]


def finger(sign):
    return [K.beam("heel", (sign * 1.07, 0, 1.02), (sign * 1.81, 0, 2.45), .52, .69, "service", .05),
            K.beam("finger", (sign * 1.81, 0, 2.35), (sign * .85, 0, 4.44), .41, .61, "rail", .05),
            K.tube("pad", (sign * .85, -.39, 4.34), (sign * .85, .39, 4.34), .38, "copper", 8)]


def lamp_cover(parts, pos, z, radius, north):
    """Cast bezel, meridian guards, crown and an annular lens seal."""
    r, n = radius, 24 if north else 16
    for a, b, low, high, material in (
            (.96, 1.12, -.64, -.55, "rail"), (1.12, 1.04, -.55, -.44, "steel_dk"),
            (1.04, 1.03, -.44, -.37, "copper"), (1.03, 1.04, -.37, -.32, "rubber")):
        parts.append(K.cyl("seat", pos, a*r, z+r*low, z+r*high, material, n, b*r))
    for j in range(4):
        angle = 45 + 90*j
        p = BC.polar(pos, r * 1.075, angle)
        parts.append(K.cyl("lock", p, r*.088, z-r*.6, z-r*.34, "grating", 6))
        # Two bent strips running over the glass, with an inspection cap at the crown.
        points = []
        for i in range(7):
            a = math.radians(-18 + i*16)
            q = BC.polar(pos, r*1.012*math.cos(a), angle)
            points.append((*q, z + r*1.012*math.sin(a)))
        for start, end in zip(points, points[1:]):
            parts.append(K.tube("rib", start, end, r*.041, "rail", 5))
    parts.extend((
        K.cyl("eye", pos, r*.253, z+r*.94, z+r*1.025, "steel_dk", 12, r*.22),
        K.cyl("iris", pos, r*.155, z+r*1.01, z+r*1.055, "grating", 10),
    ))
    if north:
        for i in range(8):
            a = 45*i
            parts.extend((
                K.arc("sill", pos, 7.41, 7.94, a+3, a+42, 3.32, 4.12, "rail", 5),
                K.arc("shutter", pos, 7.35, 7.85, a+6, a+39, 4.68, 8.51, "crate_dk", 4, .11),
                K.arc("slit", pos, 7.72, 7.96, a+9, a+36, 6.26, 7.77, "rubber", 4),
                K.arc("indicator", pos, 7.94, 8.02, a+11, a+34, 6.63, 7.38,
                      "glow_a" if i % 3 else "win_lit", 4)
            ))
        parts.append(K.cyl("brass", pos, 7.63, 8.94, 9.41, "copper_dk", 24))


def stations(main, moving, anchors):
    # The simulation can park a vehicle on any of the eight surrounding
    # cells. Each lamp slides down inside its own collar in that case.
    def take(*names):
        parts = [o for o in main if o.name.split(".")[0] in names]
        main[:] = [o for o in main if o not in parts]
        return parts

    for j, tag in enumerate("wnes"):
        index = (0, -1, 1, 2)[j]
        if index < 0:
            pos, z, radius = P["north"], 13, 5.6
            parts = take("north_drum", "north_cap", "north_ball", "north_arm", "rd_wall", "rd_stone_dk",
                         "mast", "mast_arm", "mast_brace", "mast_whip", "beacon_s", "beacon")
        else:
            angle = P["ball_" + tag]
            pos, z, radius = BC.polar(P["c"], P["r"]+.5, angle), P["rim"]+3.2, 3.3
            parts = take("post"+str(index), "ball"+str(index))
        assert parts and any("ball" in p.name for p in parts)
        lamp_cover(parts, pos, z, radius, index < 0)
        moving.append((parts, "svc_lamp_"+tag, (*pos, z), "fixed"))
        radius = 8.32 if index < 0 else 3.92
        main.extend((
            K.cyl("bore", pos, radius, .05, 2.71, "rubber", 24),
            K.lathe_loop("ring", pos, [(radius+.48, .1), (radius+.48, 2.45), (radius+.25, 2.83),
                                       (radius, 2.83), (radius, .1)], "rail", 24),
        ))
    # A flush sill and low chequered plates across the approaches.
    for obj in main:
        high = max((v.co.z for v in obj.data.vertices), default=0)
        if high > 2.86:
            factor = 2.85 / high
            if obj.name.startswith(("rim", "hz", "rd_stone")):
                factor = 2.85 / 4.65
            obj.data.transform(Matrix.Diagonal((1, 1, factor, 1)))
    for angle in (5, 65, 108, 155, 203, 237, 273, 310):
        main.append(K.arc("cover", P["c"], 42.37, 44.31, angle-6, angle+6, 2.18, 2.88, "steel_dk", 6))
        for j in range(3):
            a = angle - 5.4 + j*3.93
            main.append(K.arc("tooth", P["c"], 42.55, 44.15, a, a+2.89, 2.85, 2.92, "hz_y", 2))


def workshop(main, moving, anchors):
    stations(main, moving, anchors)
    c = P["c"]
    for tag, angle, hand in (("l", 126, 1), ("r", 42, -1)):
        origin = BC.polar(c, RADIUS, angle)
        start = Vector((*origin, HINGE))
        rise = (HEIGHT**2 + BOOM**2 - LINK**2)/(2*HEIGHT)
        chord = math.sqrt(BOOM**2 - rise**2)
        sweep = math.degrees(2*math.asin(chord/(2*RADIUS)))
        end = angle + sweep * hand
        elbow = Vector((*BC.polar(c, RADIUS, end), HINGE + rise))
        wrist = start + UP * HEIGHT
        tangent = (elbow - start - UP * rise).normalized()
        pin = tangent.cross(UP)
        tip = -tangent * .8 - UP * .6
        a, b = sorted((angle, end))
        rail = []
        if tag == "r":
            rail = [o for o in main if o.name.startswith("kiosk")]
            main[:] = [o for o in main if o not in rail]
        main.append(K.arc("pit", c, 42.13, 47.15, a-4, b+4, .15, 2.7, "rubber", 12, .09))
        # A low cast track with a toothed outside flange. Preserve the
        # house-colour line just inside the rim and the open deck.
        rail.append(K.arc("sill", c, 42.24, 47.15, a - 3.6, b + 3.6, .32, 3.7, "foot", 9, .18))
        rail.append(K.arc("track", c, 42.76, 46.41, a - 2.73, b + 2.73, 3.55, 4.6, "steel_dk", 9, .09))
        rail.append(K.arc("guard", c, 43.36, 44.11, a, b, 4.46, 4.8, "rail", 8))
        for i in range(8):
            lo = a + 1.9 + 2.63*i
            rail.append(K.arc("mark", c, 45.38, 46.63, lo, lo + 1.57, 4.36, 4.73, "hz_y" if i%2 else "hz_k", 2))
        rail.append(K.cyl("seat", origin, 3.49, .49, 5.42, "crate_dk", 16, 3.08))
        rail.append(K.cyl("collar", origin, 3.35, 4.86, 5.72, "rail", 16))
        rail.append(K.cyl("swivel", origin, 2.61, 5.7, 5.91, "rubber", 16))
        for i in range(8):
            q = BC.polar(origin, 3.01, 45 * i)
            rail.append(K.cyl("stud", q, .22, 5.5, 5.85, "grating", 6))
        moving.append((rail, 'svc_rail_'+tag, tuple(start), 'fixed'))
        for name, pos, direction, parts in (
                ("yoke", start, UP, cradle()), ("boom", start, elbow - start, link(BOOM, False)),
                ("link", elbow, wrist - elbow, link(LINK, True)), ("probe", wrist, tip, head()),
                ("a", wrist, tip, finger(-1)), ("b", wrist, tip, finger(1))):
            mounted(parts, f"svc_{name}_{tag}", pos, direction, pin, moving)


def deck_wear(t, name, kind, ctx, colour, rough, metallic, amount):
    """Disturbed sand, dark tyre paths and a burnished turning circle."""
    colour, rough, metallic = BASE_FINISH(t, name, kind, ctx, colour, rough, metallic, amount)
    if name not in ("slab", "slab_dk"):
        return colour, rough, metallic

    math_node, mask, mul = t.opf, t.remap, t.mul
    x, y = [math_node("SUBTRACT", math_node("DIVIDE", ctx["pos"].outputs[axis], BC.PX), origin)
            for axis, origin in zip("XY", P["c"])]
    radius = math_node("SQRT", math_node("ADD", math_node("MULTIPLY", x, x), math_node("MULTIPLY", y, y)))
    # The nearer approach fans out as the vehicles leave. No identical
    # repeated prints and no fixed direction implied for the next arrival.
    drift = math_node("MULTIPLY", 3.2, math_node("SINE", math_node("MULTIPLY", y, .064)))
    lane = math_node("ABSOLUTE", math_node("ADD", x, drift))
    wheel = mask(math_node("ABSOLUTE", math_node("SUBTRACT", lane, 9.4)), 5.7, 1.1, 0., 1.)
    turn = mask(math_node("ABSOLUTE", math_node("SUBTRACT", radius, 14.5)), 6.8, 1.1, 0., 1.)
    texture = mask(t.noise(6.7, 5., offset=87.), .35, .63, .22, 1.)
    grit = mask(t.noise(34., 3., offset=90.), .29, .71, .43, 1.)
    marks = t.op("MAXIMUM", mul(wheel, mask(y, 26., -3., .15, 1.)), mul(turn, .73))
    weight = mul(ctx["top"], min(1., amount * .72))
    dark = mul(mul(marks, weight), mul(grit, texture))
    colour = t.mix(dark, colour, t.rgb((.024, .022, .021)))
    rough = t.mixf(dark, rough, .52)
    grains = mul(mask(t.noise(12., 3., offset=101.), .41, .67, 0., .43), grit)
    sand = mul(weight, mul(grains, mask(radius, 26., 39., .03, 1.)))
    return t.mix(sand, colour, t.rgb(BC.SAND)), t.mixf(sand, rough, .92), metallic


def configure():
    BC.SURFACE_EXTRA = deck_wear
    BC.V3.COL["service"] = (.88, .53, .16)
    BC.V3.SPEC["service"] = (0, .56, "paint")
    BC.PARTS.append(("retractable service machines", workshop))
    BC.NODES.update({"svc_lamp_"+tag: "retracting lamp "+tag for tag in "wnes"})
    BC.NODES.update({"svc_rail_"+tag: "arm pit "+tag for tag in "lr"})
    BC.NODES.update({f"svc_{name}_{tag}": f"repair arm {tag}, {name}" for name in
                     ("yoke", "boom", "link", "probe", "a", "b") for tag in "lr"})


def finish(out):
    """Apply the shared factory shading convention to both detail levels."""
    from reimagined_industrial import shade_atlas
    for suffix in (".glb", "_lod1.glb"):
        shade_atlas(str(Path(out) / "models" / "building" / ("REPAIR_PAD" + suffix)))


if __name__ == "__main__":
    configure()
    BC.main()
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--out" in argv and "--no-bake" not in argv:
        finish(argv[argv.index("--out") + 1])
