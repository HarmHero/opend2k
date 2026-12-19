"""Ordos infantry hall with a low, side-facing serpent.

An alternate Blender entry point for reimagined_barracks_ordos_v3.py.
Generate the full pair with --out DIR and the other pair with --damaged.
The gate looks along the serpent’s gaze. The inner vault follows the walk lane.
"""

import math
import os
import sys
from functools import partial

import bmesh
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import barracks_detail as detail
import reimagined_barracks_ordos_v3 as O
import reimagined_kit as RK

BC, HS, K = O.BC, O.HS, O.K
UP = Vector((0, 0, 1))
AXIS = (-0.38, 22.76)
# The rise follows the bearing surface of the turn beneath it. The upper
# rings drift west as the neck curls forward over the eastern shoulder.
TURNS = (
    (*AXIS, 17.9, 3.5),
    (-2.1, 23.8, 17.62, 3.45),
    (-4.2, 24.81, 16.82, 3.58),
    (-7.12, 25.94, 15.7, 3.58),
    (-7.68, 26.21, 15.19, 3.49),
)
HEAD = (1.85, 15.36, 47.8)
HEADING, PITCH = -47.5, -23.6
FACE = detail.GateFace(7.0, 2.26, math.radians(90 + HEADING))
BRASS = {
    "ob_gold": (0.988, 0.74, 0.269),
    "ob_gold_pale": (1.0, 0.876, 0.511),
    "ob_gold_dk": (0.475, 0.25, 0.092),
    "ob_trim": (0.827, 0.54, 0.204),
    "ob_eye": (0.10, 0.69, 0.795),
    "ob_eye_hi": (0.52, 0.965, 0.965),
}


def configure():
    # Build the whole path in world coordinates, so the neck, collar and
    # cheek plates share a single local frame at the nape.
    O.WORN = (0.997, 0.849, 0.481)
    O.DUSTING.update(gold=(0.065, 0.36, 0.0), enamel=(0.18, 0.55, 0.82))
    O.AX = AXIS
    # The wall returns leave twelve pixels across the path. Set the inner
    # edge just inside them and keep the keystone at the same elevation.
    O.DOOR.update(y=FACE.y, depth=16.6 - FACE.y, width=11.88, spring=10.06)
    # Move fallen masonry out with both door jambs. Keep flat paving chips.
    O.RUBBLE = tuple(
        (x + math.copysign(2.4, x - FACE.x) if 0 < x < 14 and size > 0.5 else x, y, size, material)
        for x, y, size, material in O.RUBBLE
    )
    # Let the left buttress reach south-west below the offset collar.
    left = ((-19.4, 9.0), (-20.7, 4.2), (-22.0, -1.03), (-15.62, -3.72), (-9.45, -6.31))
    for p, (x, y) in zip(O.OUTLINE[-7:-2], left):
        p.update(x=x, y=y)
    O.OUTLINE[-4]["ze"] = 15.1
    # Stagger the front buttresses to meet the two ends of the lintel.
    O.OUTLINE[-1].update(y=FACE.front(0), ze=16.95)
    O.OUTLINE[-3].update(lean=0.216)
    O.OUTLINE[0].update(y=FACE.front(14), ze=16.95)
    for k, y in enumerate((-1.48, -1.48, -1.48, 0.87, 3.43), 1):
        O.OUTLINE[k].update(y=y)
    O.MOUND = O.Mound()
    O.FLAG.update(z0=21.15, h=5.1, strip=1.19, top=27.22)
    O.POLES = ((-8.1, -2.35), (22.75, 38.45))
    O.STRAPS = ((1.29, 2.67), (2.074, 2.14), (3.141, 2.04))
    O.SERPENT_YAW = 0.0
    O.PILE.update(
        turns=TURNS,
        phase=332.0,
        tail=32.0,
        lean=(3.25, 76.0),
        swell=0.042,
        ellipse=((0.015, 142.0), (0.031, 62.0), (0.049, 124.0), (0.042, 31.0), (0.035, 31.0)),
    )
    pile, _, _, _ = HS.pile_path(O.PILE, O.ROOF_Z)
    x, y, z, r = pile[-1]
    O.NECK = (
        (x + 1.12, y - 3.1, z + 1.7, r),
        (x + 0.27, y - 6.02, 46.96, 3.37),
        (1.28, 21.34, 49.21, 3.49),
        (0.62, 17.97, 48.77, 3.52),
        (*HEAD, 3.61),
    )
    O.BODY.update(
        ring=1.995,
        segs=16,
        scale=(1.63, 16.0),
        hood=((15.0, 1.0, 1.0), (11.0, 1.12, 0.97), (7.5, 1.36, 0.96), (4.5, 1.58, 0.91), (1.5, 1.49, 0.95), (0.0, 1.41, 1.0)),
    )
    O.COLLAR = (11.95, 1.81)
    O.SOOT_UP = (9.74, 9.18, 30.1)
    O.SCORCH = O.SCORCH + ((FACE.x, FACE.y, 18.37, 5.82), (9.74, 9.18, 30.1, 10.83), (-14.1, 6.72, 22.45, 10.37))
    O.HEAD.update(
        heading=HEADING,
        pitch=PITCH,
        eye=(0.59, 0.538, 1.91, 1.18),
        eye_up=-0.12,
        eye_fwd=-0.02,
        eye_sink=0.72,
        pupil=0.184,
        brow=(0.426, 0.791, 0.30, 1.13, 0.39),
    )
    # Burnished plate edges catch light along the brow and snout.
    O.HEAD["plates"] = tuple(
        (*p[:-2], "ob_gold_pale" if p[0] in ("supraocular", "rostral", "frontal") else p[-2], p[-1]) for p in O.HEAD["plates"]
    )


def gilding(T, name, kind, ctx, cur, rough, metal, W):
    """High points are polished, the undersides of the coils hold patina."""
    if name == detail.PAVING:
        return detail.in_shadow(T, ctx, cur, FACE.front(0), FACE.slope), rough, metal
    cur, rough, metal = O.surface_extra(T, name, kind, ctx, cur, rough, metal, W)
    if name in ("ob_gold", "ob_gold_pale"):
        z, nz = ctx["pos"].outputs["Z"], ctx["nrm"].outputs["Z"]
        underside = T.remap(nz, 0.39, -0.51, 0.0, 0.72)
        recess = T.mul(underside, T.remap(z, 26 * O.PX, 46 * O.PX, 1.0, 0.80))
        cur = T.mix(recess, cur, T.rgb((0.32, 0.16, 0.09)), "MULTIPLY")
        crown = T.remap(z, 23 * O.PX, 43 * O.PX, 0.08, 1.0)
        exposed = T.mul(crown, T.remap(nz, -0.13, 0.93, 0.0, 0.11 if O.DAMAGED else 0.49))
        # Screen alone can wash out the dark diamond grooves under the sun.
        cur = T.mix(exposed, cur, T.rgb((0.978, 0.808, 0.627)), "OVERLAY")
        cur = T.mix(T.mul(exposed, 0.41), cur, T.rgb((1.0, 0.826, 0.392)), "SCREEN")
        # A narrow, more polished band along the exposed edges reads as
        # burnished metal even under the warmer ground light in play.
        catch = T.mul(crown, T.mul(T.remap(nz, 0.62, 0.93, 0.0, 0.50), T.remap(nz, 1.0, 0.9, 0.2, 1.0)))
        cur = T.mix(T.mul(catch, 0.55 if O.DAMAGED else 1.0), cur, T.rgb((1.0, 0.845, 0.535)), "SCREEN")
        rough = T.mixf(exposed, rough, 0.305)
        rough = T.mixf(catch, rough, 0.244)
    return cur, rough, metal


def mound(main, moving, anchors):
    O.mound(main, moving, anchors)
    # The collar is eccentric to the gate. Trim the ends of its buried
    # drum flush to the two straight jambs throughout the tunnel.
    center, hw = O.DOOR["x"], O.DOOR["width"] / 2 + 0.21
    for part in main:
        if part.name not in ("drum", "drum_band"):
            continue
        for vertex in part.data.vertices:
            p = vertex.co
            if p.y < O.DOOR["y"] + O.DOOR["depth"] and abs(p.x - center) < hw:
                p.x = center + math.copysign(hw, p.x - center)
        part.data.update()


def well(main, centre, h):
    """Sunken louvres and a burnished ventilator in the recess between turns."""
    main.append(K.cyl("well", centre, 8.3, h - 2.2, h - 0.64, "ob_well", 18))
    wall = [(7.72, h - 1.23), (9.86, h - 1.23), (9.98, h + 3.14), (9.36, h + 3.14), (7.72, h - 0.71)]
    main.append(K.lathe_loop("inlet", centre, wall, "ob_gold_dk", 20))
    main.append(K.cyl("throat", centre, 4.9, h - 0.68, h + 0.31, "ob_gold_dk", 18, 4.46))
    for j in range(10):
        a = j * 36 + 7
        main.append(BC.obox("louvre", BC.polar(centre, 6.32, a), a, 1.8, 0.17, h - 0.63, h - 0.15, "ob_trim"))
    profile = [(4.26 * math.cos(j * math.pi / 10), 0.2 + 6.87 * math.sin(j * math.pi / 10)) for j in range(6)]
    main.append(HS.revolve("crown", (*centre, h), UP, profile + [(0, 0.2)], "ob_gold_pale", 16))
    main.append(K.lathe_loop("rim", centre, [(3.91, h + 0.25), (4.51, h + 0.25), (4.51, h + 0.61), (3.91, h + 0.62)], "ob_trim", 18))


def face(main, moving):
    """Fit the cut stones and settings to the slope of each cheek."""
    yaw, pitch = math.radians(HEADING), math.radians(PITCH)
    d = Vector((math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch)))
    side = d.cross(UP).normalized()
    up = side.cross(d)

    sk = HS.Skull(HEAD, d, side, up, O.HEAD)
    f, q, _, _ = O.HEAD["eye"]
    eyes = {name: (parts, Vector(p)) for parts, name, p, *_ in moving if name.startswith("eye_")}
    for i, sign in enumerate((-1, 1)):
        ax = (sk.N(f, q * sign) + d * O.HEAD["eye_fwd"] + up * O.HEAD["eye_up"]).normalized()
        _, high, along = HS.frame(ax, up)
        gems, pivot = eyes[f"eye_{i}"]
        tilt = Matrix.Rotation(math.pi / 2, 4, ax)
        oval = Matrix.Scale(1.216, 4, along) @ Matrix.Scale(0.843, 4, high)
        for obj in gems:
            # The slit runs along the head. All parts of the stone are
            # local to the same glint pivot.
            obj.data.transform(oval @ tilt if "_pupil" in obj.name else oval)
        centre = pivot - 0.1 * ax
        seat = Matrix.Translation(centre) @ oval @ Matrix.Translation(-centre)
        for obj in main:
            if obj.name in (f"serpent_socket{i}", f"serpent_lid{i}", f"serpent_lid_low{i}"):
                obj.data.transform(seat)

    # A tapered fork with a slow bend below the mouth. Each ring
    # follows the local tangent so the outer curve is continuous.
    tip = Vector(HEAD) + d * O.HEAD["length"] - up * 1.48

    def tine(label, coords):
        points = [tip + d * a + side * b + up * c for a, b, c, r in coords]
        mesh = bmesh.new()
        rings = []
        for j, pt in enumerate(points):
            t = points[min(len(points) - 1, j + 1)] - points[max(0, j - 1)]
            _, u, v = HS.frame(t, side)
            r = coords[j][3]
            rings.append([pt + r * (u * math.cos(k * math.pi / 4) + v * math.sin(k * math.pi / 4)) for k in range(8)])
        HS.rings_solid(mesh, rings)
        main.append(HS.new_obj(label, mesh, "oxblood"))

    tine(
        "tongue",
        [
            (-1.5, 0, 0, 0.26),
            (0, 0, 0, 0.325),
            (0.98, 0.05, -0.13, 0.34),
            (1.92, 0.17, -0.55, 0.36),
            (2.65, 0.3, -1.47, 0.34),
            (2.99, 0.39, -2.61, 0.305),
            (3.15, 0.42, -3.84, 0.295),
            (3.43, 0.31, -4.87, 0.267),
            (3.99, 0.18, -5.77, 0.25),
        ],
    )
    for s in (-1, 1):
        tine(
            "fork",
            [
                (3.76, 0.18, -5.50, 0.183),
                (4.36, 0.2 + 0.39 * s, -6.29, 0.159),
                (5.06, 0.22 + 0.79 * s, -6.91, 0.132),
                (5.85, 0.1 + 1.07 * s, -7.26, 0.084),
                (6.59, 0.05 + 1.29 * s, -7.31, 0.026),
            ],
        )


def entrance(main, moving, anchors):
    """Continue the straight inner vault to an elliptical arch on the bias."""
    parts, fixtures = [], []
    O.portal(parts, moving, fixtures)
    old = O.DOOR["y"]
    back = old + O.DOOR["depth"]

    def edge(x, y, z):
        x = FACE.x + 1.055 * (x - FACE.x)
        return FACE.point(x, old - y, z)

    for part in parts:
        name = part.name
        if name.startswith(("portal_front", "hall_vault", "hall_hoop")):
            # At the back of the tunnel the arch is square to the lane.
            # Shorten each return independently to meet the new façade.
            for v in part.data.vertices:
                x, y, z = v.co
                t = (back - y) / (back - old)
                v.co.y += t * (FACE.front(x) - old)
            part.data.update()
        elif name.startswith(("portal_arch", "portal_base")):
            for v in part.data.vertices:
                v.co = edge(*v.co)
            part.data.update()
        elif name.startswith("portal_cornice"):
            for v in part.data.vertices:
                x, y, z = v.co
                v.co = FACE.point(x, old - y, z)
            part.data.update()
        elif name.startswith(("portal_stud", "portal_jb", "work")):
            x = sum(v.co.x for v in part.data.vertices) / len(part.data.vertices)
            FACE.mount(part, x, old)
            if not name.startswith("work"):
                offset = (0.055 * (x - FACE.x) / FACE.across.x) * FACE.across
                for v in part.data.vertices:
                    v.co += offset
                part.data.update()
        elif name.startswith(("portal_key", "portal_lamp")):
            FACE.mount(part, FACE.x, old)
        main.append(part)
    for name, (x, y, z), size in fixtures:
        anchors.append((name, tuple(FACE.point(x, old - y, z)), size))

    # Keep shoulders down until they have cleared the projecting
    # western half of the lintel.
    anchors.append(("fx_lintel_0", (FACE.x, FACE.front(FACE.x - 4.1), 15.71), 5.72))

    # Face the west return in gold, with dark steps behind the jamb.
    # This return is exposed when looking down the diagonal approach.
    west = FACE.x - O.DOOR["width"] / 2
    spring = O.DOOR["spring"]
    for y in (-0.45, 3.54, 7.79):
        main.append(K.box("reveal", west - 0.09, west + 0.19, y, y + 0.29, 0.51, spring - 0.17, "ob_gold_dk"))
        main.append(K.box("reveal_rib", west + 0.11, west + 0.22, y + 0.074, y + 0.226, 1.16, spring - 0.62, "ob_trim"))

    # Bronze channels between the angled lintel and the round, higher
    # bearing ring. The western half of the lintel projects much further.
    for j in range(9):
        x = FACE.x + (j - 4) * 1.53
        y = FACE.front(x)
        tip = max(y + 1.77, O.AX[1] - math.sqrt(18.14**2 - (x - O.AX[0])**2))
        bm = bmesh.new()
        ends = []
        for u in (x - 0.756, x + 0.756):
            a = FACE.front(u) + 0.22
            ends.append([(u, a, 16.91), (u, a, 17.58), (u, tip, 18.19), (u, tip, 16.92)])
        O.rings_solid(bm, ends)
        main.append(O.new_obj("lintel", bm, "ob_teal_a" if j % 2 else "ob_teal_c"))
        main.append(BC.tube("lintel_reed", (x, y + 0.31, 17.6), (x, tip, 18.19), 0.132, "ob_trim", 5))


def approach(main, moving, anchors):
    """A fan of pavement connects the diagonal sill to the walkable apron."""
    import bpy

    # Retain the kit's sand deposits around the outer walls. They use
    # the new outline, as do the exposed ends of the foundation below.
    parts = []
    O.plinth(parts, moving, anchors)
    for part in parts:
        if part.name.startswith(("drift", "sand_bank")):
            main.append(part)
        else:
            bpy.data.objects.remove(part, do_unlink=True)
    mound = O.MOUND
    rim = O.offset_poly(mound.foot, O.MARGIN)
    west = mound.foot[-2][1] - O.MARGIN
    east = mound.foot[1][1] - O.MARGIN
    border = [(13, east)] + rim[3:-2] + [(1, west), (1, 17.2), (13, 17.2)]
    main.append(O.slab("plinth", border, 0, O.PLINTH, "ob_stone", 0.39))
    # Successive west/east endpoints. At the landing, a second change
    # of bearing gives a soldier room to cross along the centre line.
    courses = (
        ((1, 17.2), (13, 17.2)),
        ((1, 5.94), (13, 11.67)),
        ((1, FACE.front(1)), (13, FACE.front(13))),
        ((1, west), (13, east)),
        ((1.62, -10.84), (14.17, -5.40)),
        ((2.40, -14.04), (15.66, -8.73)),
        ((3.24, -17.24), (16.91, -12.06)),
        ((4.13, -20.44), (18.01, -15.39)),
    )

    def panel(label, points, u0, u1, v0, v1, z0, z1, material):
        a, b, d, c = map(Vector, points)

        def at(u, v):
            return tuple(a.lerp(b, u).lerp(c.lerp(d, u), v))

        poly = [at(u0, v1), at(u1, v1), at(u1, v0), at(u0, v0)]
        main.append(O.slab(label, poly, z0, z1, material))

    for i, (start, end) in enumerate(zip(courses, courses[1:])):
        p = start + end[::-1]
        floor = detail.PAVING if i < 2 else ("ob_stone_dk" if i == 2 else "ob_path")
        panel("path", p, 0, 1, 0, 1, 0.0, 0.25, floor)
        panel("joint", p, 0.05, 0.95, 0.966, 1, 0.19, 0.29, "ob_stone_dk")
        if i < 2:
            for u in (0.18, 0.82):
                panel("guide", p, u - 0.011, u + 0.011, 0, 1, 0.21, 0.34, "ob_gold_dk")
                for t in (0.23, 0.63):
                    panel("step_mark", p, u - 0.017, u + 0.017, t, t + 0.14, 0.31, 0.38, "ob_trim")
            continue
        if i == 2:
            panel("sill", p, 0.08, 0.92, 0.0, 0.12, 0.21, 0.34, "ob_gold_dk")
            for j in range(8):
                panel("sill_mark", p, 0.10 + 0.1 * j, 0.20 + 0.1 * j, 0.12, 0.155, 0.22, 0.38, "hz_y" if j % 2 else "hz_k")
        for u in (0.046, 0.954):
            panel("kerb", p, u - 0.044, u + 0.044, 0, 1, 0.05, 0.313, "ob_stone_dk")
            panel("lip", p, u - 0.021, u + 0.021, 0, 1, 0.30, 0.362, "ob_gold_dk")
            mat = "ob_trim" if i % 2 else "lamp"
            panel("paver", p, u - 0.011, u + 0.011, 0.27, 0.80, 0.35, 0.402, mat)


def finishing(main, moving, anchors):
    # The small keystone is tilted up so the setting can be seen over the
    # portal. It is separate from the lamp below it.
    jewel = FACE.point(FACE.x, 0.38, 18.41)
    normal = (0.81 * FACE.normal + 0.58 * UP).normalized()
    main.append(
        HS.revolve(
            "pediment", jewel, normal, [(0, -2.31), (2.84, -2.16), (2.73, 0.07), (0, 0.04)], "ob_gold_dk", 12, squash=0.81, hint=FACE.across
        )
    )
    O.set_gem(main, "pediment_stone", jewel, normal, FACE.across, 2.09, 1.62, 1.06, broken=O.DAMAGED)
    # Pairs of gold flutes on the sloping western wall.
    for s in (37.21, 37.31, 37.68, 37.78):
        a = O.MOUND.wall(s, 0.09)
        b = O.MOUND.wall(s, 0.87)
        n = O.MOUND.wall_n(s)
        main.append(BC.tube("wall_flute", a + 0.28 * n, b + 0.28 * n, 0.153, "ob_trim", 6))
    x = O.DOOR["x"]
    # A thin pair of guide lights remains visible below the keystone.
    for s in (-1, 1):
        seat = x + s * 3.78
        bracket = K.box("bracket", seat - 0.69, seat + 0.69, -0.73, 0.08, 14.93, 15.63, "ob_gold_dk")
        lamp = K.box("side_lamp", seat - 0.49, seat + 0.49, -0.80, -0.63, 15.09, 15.46, "lamp")
        for part in (bracket, lamp):
            FACE.mount(part, seat, 0)
            main.append(part)
    # The rear window is recessed behind the landing.
    for i in range(-2, 3):
        q = x + i * 1.52
        main.append(K.box("mullion", q - 0.13, q + 0.13, 16.23, 16.49, 1.21, 5.85, "ob_trim"))
    for z in (1.4, 2.09, 4.2, 5.29):
        main.append(K.box("transom", x - 3.44, x + 3.44, 16.24, 16.46, z - 0.14, z + 0.16, "ob_gold_dk"))
    detail.lighting(main, moving, {"lamp": ("GLOW_citrine", (1.0, 0.74, 0.36), 0.94), "win_lit": ("GLOW_amber", (0.96, 0.7, 0.39), 0.84)})
    shoulders = [O.MOUND.roof(s, t) for s, t in ((2, 0.69), (35.8, 0.38), (28, 0.59))]
    points = [tuple(p + 0.47 * UP) for p in shoulders] + [tuple(FACE.point(FACE.x, 0.67, 19.33))]
    detail.lamp_radii(anchors, 0.63, 0.72)
    detail.fire_points(main, moving, anchors, points, O.DAMAGED, "ob_core", "ob_mouth")
    # Keep the gold crown clear of the skull and the roof panels
    # either side of the arch clear of the dark load-bearing shell.
    crown = ("rostral", "internasal", "prefrontal", "frontal", "supraocular", "parietal", "temporal", "loreal", "nasal", "skull", "nostril")
    detail.retain(
        main,
        ("tongue", "fork", "mullion", "transom", "wall_flute", "ladder_sa", "ladder_sb", "joint", "paver", "lip", "path", "kerb", "sill", "portal_arch")
        + tuple("serpent_" + name for name in crown)
        + tuple(f"roof{i}_" for i in (1, 2, 3, 35, 36, 37)),
        names=("strap0", "strap1", "strap2"),
    )


def orient_scales(part):
    """Keep the normals continuous where successive turns touch.

    The closest point on the spine can belong to the neighbouring turn.
    Use the surface coordinates instead. U follows this turn's tangent,
    V goes round its section and U cross V points out of the tube.
    """
    mesh = bmesh.new()
    mesh.from_mesh(part.data)
    uv = mesh.loops.layers.float_vector["scale_uv"]
    for face in mesh.faces:
        a, b, c = (face.loops[i][uv] for i in (0, 1, -1))
        if (b - a).cross(c - a).z < 0:
            face.normal_flip()
    if any(edge.is_manifold and not edge.is_contiguous for edge in mesh.edges):
        raise ValueError(f"Inconsistent winding in {part.name}")
    mesh.to_mesh(part.data)
    mesh.free()
    part.data.update()


def coil(main, moving, anchors):
    batch = []
    O.serpent(batch, moving, anchors)
    # Replace the sand infill with a recessed metal cap, retaining the core
    # that carries the load through the hollow of the turns.
    import bpy

    cap = None
    for part in batch:
        if part.name.startswith("serpent_sand"):
            bpy.data.objects.remove(part, do_unlink=True)
            continue
        main.append(part)
        if part.name.startswith("serpent_body"):
            orient_scales(part)
        if part.name.startswith("serpent_core"):
            cap = max(vertex.co.z for vertex in part.data.vertices)
    if cap is None:
        raise ValueError("Missing internal support for the central intake")
    well(main, TURNS[3][:2], cap + 1.53)
    face(main, moving)


if __name__ == "__main__":
    configure()
    modules = {O.mound: mound, O.serpent: coil, O.plinth: approach, O.portal: entrance}
    parts = [(label, modules.get(part, part)) for label, part in BC.PARTS]
    parts.insert(-1, ("fittings and lights", finishing))
    RK.strip_images = detail.compact_lod
    RK.export_lod = partial(detail.export_lod, RK.export_lod)
    # Preserve the flags, cut gems and lights at gameplay scale. Simplify
    # the continuous shell more to compensate for the retained fittings.
    if "--" in sys.argv and "--lod" not in sys.argv:
        sys.argv.extend(("--lod", "0.292"))
    detail.covered_paving()
    BC.setup(
        O.KEY,
        parts,
        col=dict(BRASS, oxblood=(0.28, 0.064, 0.033)),
        spec={"oxblood": (0.22, 0.63, "steel")},
        kind={"oxblood": "trim"},
        SURFACE_EXTRA=gilding,
        ANCHOR_DOC=dict(
            O.ANCHOR_DOC,
            fx_lintel_0="half width and last covered step of the arch",
            fx_fire_0="..3: burning ribs and gate",
        ),
    )
    BC.WEATHERING, BC.MOTTLE = 1.92, 1.82
    if O.DAMAGED:
        O.run_damaged()
    else:
        BC.main()
