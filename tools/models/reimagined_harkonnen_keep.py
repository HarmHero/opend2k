"""Iron Keep, an alternative pose and hall for the Harkonnen ram.

Use the same Blender command as reimagined_harkonnen_ram.py with a dedicated
--out directory. Both life states retain the horn lights, braziers, steam,
searchlight, fan and animated cut stones.
"""

import itertools
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import barracks_detail as detail
import heavy_factory_kit as HF
import reimagined_harkonnen_ram as H

BC, K, HS = H.BC, H.K, H.HS
UP = H.UP
YAW = math.radians(32.0)
PITCH = math.radians(38.1)
ALONG = Vector((math.sin(YAW), -math.cos(YAW), 0.0))
CROSS = Vector((math.cos(YAW), math.sin(YAW), 0.0))
FORWARD = ALONG * math.cos(PITCH) - UP * math.sin(PITCH)
VERTICAL = ALONG * math.sin(PITCH) + UP * math.cos(PITCH)
CENTRE = Vector((-3.91, 15.72, 0.0))
PIVOT = CENTRE + 12.85 * ALONG + 31.52 * UP
# Keep the horn bases embedded in the inclined cranium but carry
# the great curls in a shallower plane, alongside the cheeks.
HORN_CANT = math.radians(8.35)
HORN_F = ALONG * math.cos(HORN_CANT) - UP * math.sin(HORN_CANT)
HORN_Z = ALONG * math.sin(HORN_CANT) + UP * math.cos(HORN_CANT)
ROOT = PIVOT - 11.6 * FORWARD + 14.15 * VERTICAL
ARCH = (2.52, 1.64)
HORN_STEPS = 1600
DISTANCE = {}


def position(s, f, z):
    """Tilt the mask from the neck, leaving the gorget seated on the hall."""
    still = CENTRE + CROSS * s + ALONG * f + UP * z
    tilted = PIVOT + CROSS * s + FORWARD * (f - 15.0) + VERTICAL * (z - 26.0)
    weight = H._ss(f, -18.0, -11.2)
    weight *= 1 - H._ss(z, 28.9, 22.8) * H._ss(f, 6.0, 2.0)
    return still.lerp(tilted, weight)


def path(side, t):
    """The root rises and flares before the return winds around the cheek."""
    theta = math.radians(49 + 424 * t)
    radius = 13.86 - 10.1 * t + 1.61 * math.sin(math.pi * t)
    h = radius * math.sin(theta)
    root = max(0.0, 1.0 - t / 0.19) ** 2
    arch = H._ss(t, 0.0, 0.135) * (1.0 - H._ss(t, 0.14, 0.53))
    s = 9.35 + 11.4 * (1 - (1 - t) ** 2.07) - 0.42 * h - 1.4 * root + ARCH[1] * arch
    f = -5.42 + radius * math.cos(theta) + (2.24 + 1.08 * side) * t * t
    z = 34.76 + 0.74 * h - 2.53 * root + ARCH[0] * arch + 0.21 * t
    return ROOT + s * side * CROSS + (f - 3.4) * HORN_F + (z - 40.15) * HORN_Z


def radial(t):
    angle = math.radians(49 + 424 * t)
    return HORN_F * math.cos(angle) + HORN_Z * math.sin(angle)


def horn_surface(side, t, a):
    """Displace the growth rings in phase with the keratin in the atlas.

    The outside is worn smoothest. The inner shoulder has deeper furrows.
    The same parameterisation places the live filament over the ridges.
    """
    if side not in DISTANCE:
        points = [path(side, i / HORN_STEPS) for i in range(HORN_STEPS + 1)]
        distances = [0.0]
        for p, q in itertools.pairwise(points):
            distances.append(distances[-1] + (q - p).length)
        DISTANCE[side] = distances
    d = DISTANCE[side]
    u = t * HORN_STEPS
    j = min(int(u), HORN_STEPS - 1)
    length = d[j] + (u - j) * (d[j + 1] - d[j])
    across, other = H.horn_frame(side, t)
    n = across * math.cos(a) + other * math.sin(a)
    phase = H.horn_psi(length, d[-1], side)
    groove = 0.5 + 0.5 * math.cos(math.tau * phase)
    worn = max(0.0, n.dot(radial(t)))
    relief = (0.25 - groove**2) * (1.0 - 0.28 * worn) * (1.0 - t) ** 0.38
    r = H.horn_radius(t) * (1.0 + 0.10 * math.cos(3 * a + 0.3)) + 0.522 * relief
    return path(side, t) + (0.78 * math.cos(a) * across + math.sin(a) * other) * r, n


def eyes(main, moving, side, index):
    # A convex red enamel lens without a radial cut across the face.
    f, a = H.EYE["f"], H.EYE["a"] * side
    centre = H.skin(f, a, -0.19)
    normal = (H.skin(f, a, 1) - H.skin(f, a)).normalized()
    axis = (normal + 0.36 * FORWARD + 0.16 * VERTICAL).normalized()
    u = (FORWARD - axis * FORWARD.dot(axis)).normalized()
    ru, rv = H.EYE["r"]
    bevel = [(ru, 0.0), (ru + 0.63, 0.0), (ru + 0.63, 1.08), (ru + 0.29, 1.29), (ru, 1.11)]
    main.append(HS.revolve("orbit", centre - axis, axis, bevel, "ram_shadow", 20, squash=rv / ru, hint=u))
    profile = [(0.0, -0.5), (ru, -0.18), (ru, 0.31)]
    for i in range(1, 6):
        a = i * math.pi / 10
        profile.append((ru * math.cos(a), 0.31 + (H.EYE["h"] - 0.31) * math.sin(a)))
    jewel = HS.revolve(f"eye{index}", centre, axis, profile, "hk_eye", 20, squash=rv / ru, hint=u)
    moving.append(([jewel], f"eye_{index}", tuple(centre + axis * 0.65), "fixed"))


def muzzle(main, anchors):
    """Sculpt two recessed, flared nostrils either side of the nasal ridge.

    Work directly on the mask's f/angle lattice. Keep the existing UVs
    and the bone sutures continuous across the rolled edge. The pits are
    cut into this surface, with a matching recess in the backing below.
    """
    centre, length = 17.03, 2.31

    def radius(f, a):
        # A long narrow upper end, opening out towards the lower cheek.
        t = (f - centre) / length
        width = max(6.0, 17.8 + 7.4 * t)
        return math.hypot(t, (abs(a) - 33.6 - 3.2 * t) / width)

    shell = next(o for o in main if o.name.startswith("ram_skull"))
    mesh = bmesh.new()
    mesh.from_mesh(shell.data)
    param = mesh.verts.layers.float_vector["skull_p"]
    shell.data.materials.append(H.V3.mat("ram_bore"))
    shell.data.materials.append(H.V3.mat("ram_shadow"))
    # Rebuild a patch on either side as nested contours. Each one
    # follows the rim of the cavity. A displaced square grid would
    # leave steps across the steep sidewall at this scale.
    own = mesh.loops.layers.float_vector["own_uv"]
    for sign in (-1, 1):
        grid = {}
        for v in mesh.verts:
            f, a, edge = v[param]
            a *= sign
            if 13.72 <= f <= 20.02 and 5.9 <= a < 55.8 and edge > 0.02:
                grid[round(f, 3), round(a, 3)] = v
        fs, aa = (sorted({key[i] for key in grid}) for i in range(2))
        keys = (
            [(f, aa[0]) for f in fs[:-1]]
            + [(fs[-1], a) for a in aa[:-1]]
            + [(f, aa[-1]) for f in fs[:0:-1]]
            + [(fs[0], a) for a in aa[:0:-1]]
        )
        ring = [grid[k] for k in keys]
        bmesh.ops.delete(mesh, geom=[v for k, v in grid.items() if k not in keys], context="VERTS")
        phi = [math.atan2((a - 33.6) / 22, (f - centre) / 3.0) for f, a in keys]

        def bridge(corners, mat, side=sign):
            face = mesh.faces.new(corners if side > 0 else corners[::-1])
            face.material_index = mat
            for loop in face.loops:
                f, a, _ = loop.vert[param]
                loop[own] = (f, a * H._ka(f), 1.0)

        for scale, rise, index in (
            (1.16, 0.08, 0),
            (1.035, 0.32, 0),
            (0.953, 0.23, 0),
            (0.906, -0.19, 0),
            (0.818, -0.85, 2),
            (0.69, -1.78, 1),
            (0.41, -2.52, 1),
        ):
            inner = []
            for t in phi:
                along = math.cos(t) * scale
                f = centre + length * along
                a = sign * (33.6 + 2.4 * along + (16.9 + 9.18 * along) * math.sin(t) * scale)
                p = mesh.verts.new(H.skin(f, a, H.mask_lift(f, a) + rise))
                p[param] = (f, a, H.edge_dist(f, a))
                inner.append(p)
            for i in range(len(ring)):
                bridge([ring[i - 1], ring[i], inner[i], inner[i - 1]], index)
            ring = inner
        base = mesh.verts.new(H.skin(centre, sign * 33.6, -2.19))
        base[param] = (centre, sign * 33.6, 2.0)
        for i in range(len(ring)):
            bridge([ring[i - 1], ring[i], base], 1)
    mesh.normal_update()
    mesh.to_mesh(shell.data)
    mesh.free()

    skull = next(x for x in main if x.name.startswith("armoured_cranium"))
    mesh = bmesh.new()
    mesh.from_mesh(skull.data)
    bmesh.ops.bisect_plane(
        mesh,
        geom=list(mesh.verts) + list(mesh.edges) + list(mesh.faces),
        plane_co=position(0, 21.41, 29),
        plane_no=FORWARD,
        clear_outer=True,
    )
    for v in mesh.verts:
        f = 15 + (v.co - PIVOT).dot(FORWARD)
        if 14.0 < f < 20.86:
            z, w, h = H.section_at(f)
            a = math.degrees(math.atan2((v.co - PIVOT).dot(CROSS) / w, ((v.co - PIVOT).dot(VERTICAL) - z + 26) / h))
            if radius(f, a) < 1.41:
                v.co = H.skin(f, a, -2.96 * H._ss(radius(f, a), 1.41, 0.91))
    mesh.normal_update()
    mesh.to_mesh(skull.data)
    mesh.free()

    # The tip turns under into a narrow, blunt end. No fittings cross
    # the pale strip of bone between the two cavities.
    rows = (
        (20.24, 29.27, 4.02, 4.61),
        (21.11, 29.12, 3.81, 4.25),
        (22.54, 29.02, 3.34, 3.40),
        (23.03, 29.06, 2.74, 2.86),
        (23.23, 29.31, 2.2, 2.18),
        (23.37, 29.43, 0.84, 0.53),
    )
    rings = []
    for f, z, w, h in rows:
        ring = []
        for j in range(28):
            a = math.tau * j / 28
            u, v = H.signed_power(math.sin(a), 0.78), H.signed_power(math.cos(a), 0.77)
            ring.append(position(w * u, f + 0.27 * v, z + h * v - max(0, v) * 0.55 * abs(u)))
        rings.append(ring)
    main.append(H.V3.loft("nasal_tip", rings, "ram_iron"))
    bridge = []
    for f, z, w, deep, theta in (
        (19.58, 34.58, 1.79, 0.8, 22),
        (20.39, 34.11, 1.89, 0.922, 37),
        (21.42, 33.25, 1.53, 0.947, 47),
        (22.58, 32.07, 1.08, 0.865, 53),
        (23.28, 30.72, 0.77, 0.619, 73),
        (23.55, 29.63, 0.39, 0.31, 82),
        (23.49, 29.04, 0.071, 0.07, 97),
    ):
        ang = math.radians(theta)
        band = []
        for j in range(16):
            a = math.tau * j / 16
            u, v = H.signed_power(math.sin(a), 0.82), H.signed_power(math.cos(a), 0.82)
            band.append(position(w * u, f + deep * v * math.sin(ang), z + deep * v * math.cos(ang)))
        bridge.append(band)
    main.append(H.V3.loft("nasal_bridge", bridge, "ram_bridge"))
    for i, side in enumerate((-1, 1)):
        direction = (side * 0.70 * CROSS + 0.95 * FORWARD + 0.47 * VERTICAL).normalized()
        p = H.skin(centre, side * 33.6, 0.73)
        key = f"fx_snort_{i}"
        anchors.append((key, tuple(p + 0.36 * direction), 1.0))
        H.HALL.AIM[key] = tuple(direction)
    # The last pair of fasteners used to sit over the nasal aperture.
    for obj in list(main):
        if not obj.name.startswith("flush_stud"):
            continue
        p = sum((v.co for v in obj.data.vertices), Vector()) / len(obj.data.vertices)
        if (p - PIVOT).dot(FORWARD) > 1.25:
            main.remove(obj)
            bpy.data.objects.remove(obj, do_unlink=True)


def horn_cuffs(main):
    """Recess the iron band between two rubbed lips on each collar."""
    for side in (-1, 1):
        rings = []
        for t, lift in ((0.109, -0.21), (0.109, 0.21), (0.114, 0.34), (0.127, 0.29), (0.141, 0.34), (0.146, 0.19), (0.146, -0.18)):
            ring = []
            for j in range(20):
                p, n = horn_surface(side, t, math.tau * j / 20)
                ring.append(p + n * lift)
            rings.append(ring)
        cuff = H.V3.loft("horn_cuff", rings, "ram_edge")
        cuff.data.materials.append(H.V3.mat("ram_alloy"))
        cuff.data.materials.append(H.V3.mat("horn_dark"))
        for face in cuff.data.polygons:
            row = min(face.vertices) // 20
            if len(face.vertices) == 4:
                face.material_index = 1 if row in (1, 4) else 2 if row in (0, 5) else 0
        main.append(cuff)


def yoke(main):
    """A red spine carried on a pair of tall cast shoulders.

    Stations rise from behind the hall, then roll over the nape. Distance
    across is a fraction of each station's width. Depth is along its
    outward normal, so the caps sit flush on the turn as well as the back.
    """
    stations = (
        (-15.8, 20.25, 5.86, 2),
        (-17.9, 29.0, 7.30, 0),
        (-17.2, 39.4, 7.84, 10),
        (-14.4, 49.8, 8.29, 22),
        (-10.22, 57.83, 7.59, 46),
        (-5.3, 62.68, 7.45, 68),
        (-1.11, 64.11, 7.16, 86),
        (3.31, 63.74, 6.72, 101),
        (5.55, 62.78, 6.15, 124),
        (7.34, 60.23, 5.27, 147),
    )
    last = len(stations) - 1

    def point(t, across, relief):
        i = min(int(t), last - 1)
        f, z, w, a = (x + (t - i) * (y - x) for x, y in zip(stations[i], stations[i + 1]))
        normal = math.sin(math.radians(a)) * UP - math.cos(math.radians(a)) * ALONG
        return CENTRE + f * ALONG + z * UP + (w * across) * CROSS + relief * normal

    def cast(label, steps, profile, material):
        rings = [[point(t, u, depth) for u, depth in profile] for t in steps]
        return H.HALL.loft(label, rings, material)

    shoe = ((-0.8, -8.13), (-1, -6.31), (-1, -1.60), (-0.84, -0.07), (-0.56, 0.06),
            (0.56, 0.06), (0.84, -0.07), (1, -1.60), (1, -6.31), (0.8, -8.13))
    main.append(cast("spine", range(last + 1), shoe, "ram_shadow"))
    for j in range(last):
        width = 0.51 if j == 0 else 0.636
        panel = ((-width, -0.27), (-width, 0.18), (-width + 0.067, 0.43),
                 (width - 0.067, 0.43), (width, 0.18), (width, -0.27))
        if H.DAMAGED and j == 5:
            continue
        colour = cast("back_plate", (j + 0.017, j + 0.97), panel, "ram_iron")
        main.append(K.house(colour, 0.94 if j > 3 else 0.73))
    for sign in (-1, 1):
        collar = ((0.71, -0.58), (0.72, 0.58), (0.78, 0.94), (0.94, 0.94),
                  (1.087, -0.37), (1.087, -2.54), (0.89, -2.94))
        rim = [(s * sign, z) for s, z in collar]
        for j, k in ((0, 2), (2, 4), (4, 6), (6, 8), (8, 9)):
            main.append(cast("yoke", [j + 0.038, *range(j + 1, k), k - 0.043], rim, "ram_edge"))
            a = math.radians(stations[j + 1][3])
            normal = math.sin(a) * UP - math.cos(a) * ALONG
            main.append(BC.bolt("yoke_pin", point(j + 0.84, 0.86 * sign, 0.905), normal, 0.48, 0.23, "ram_alloy"))
        lip = ((1.0, -4.5), (1.07, -4.24), (1.07, -3.72), (0.92, -3.54), (0.92, -4.59))
        main.append(cast("yoke_bead", range(1, last), [(s * sign, v) for s, v in lip], "ram_iron"))
    # Flush on the upright rear panel, in the shadow of the red ridge.
    for j in range(5):
        t = 1.28 + j * 0.179
        fin = ((-0.4, 0.40), (-0.39, 0.76), (0.39, 0.76), (0.4, 0.4))
        main.append(cast("spine_louvre", (t, t + 0.065), fin, "ram_iron"))


def mask(main, moving, anchors):
    parts = []
    H.ram_face(parts, moving, anchors)
    horn_cuffs(main)
    for part in parts:
        if part.name.startswith("nasal_grille"):
            bpy.data.objects.remove(part, do_unlink=True)
            continue
        main.append(part)
    for side in (-1, 1):
        # The dark eyebrow frames the upward plan view of the socket.
        def strip(name, row, mat, lift, side=side):
            main.append(H.panel(name, [(f, side * a, side * b) for f, a, b in row], mat, lift, True))

        strip("brow_cap", [(3.0, 40, 43), (4.8, 40, 50), (7.4, 46, 61), (9.63, 54, 67), (10.4, 62, 65)], "ram_edge", 0.48)
        strip("brow_rim", [(3.1, 45, 46), (5.0, 49, 53), (7.4, 57, 61), (9.7, 64, 69)], "ram_shadow", 0.56)
        strip("cheek_blade", [(11.1, 85, 89), (12.7, 69, 87), (16.4, 56, 76), (19.9, 49, 55)], "ram_alloy", 0.39)
        strip("cheek_spline", [(11.6, 86, 89), (14.5, 65, 72), (19.3, 53, 56)], "ram_edge", 0.52)


def shutter(main, glow, anchors, i, hub, azimuth, reach, width, height):
    """Smaller blast-door returns on the two lateral halls."""
    heading = math.radians(azimuth)
    n = Vector((math.cos(heading), math.sin(heading), 0.0))
    u = UP.cross(n)
    origin = Vector((*hub, 0.0)) + reach * n

    def p(x, y, z):
        return origin + u * x + n * y + UP * z

    def cast(label, polygon, y0, y1, mat):
        return H.HALL.loft(label, [[p(x, y, z) for x, z in polygon] for y in (y0, y1)], mat)

    def bar(label, x0, x1, y0, y1, z0, z1, mat):
        return cast(label, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], y0, y1, mat)

    def opening(t):
        w, h = width + t, height + t
        k = 1.63 + 0.5 * t
        return [(-w, 0.0), (-w, h - k), (-w + k, h), (w - k, h), (w, h - k), (w, 0.0)]

    outer = opening(1.37)
    main.append(cast("shutter_return", outer + opening(0)[::-1], -6.73, 0.0, "hk_shell"))
    main.append(cast("bay_face", opening(1.36) + opening(0.82)[::-1], -0.07, 0.21, "ram_edge"))
    main.append(cast("shutter_sill", opening(0.14) + opening(-0.15)[::-1], -0.74, 0.09, "horn_dark"))
    main.append(cast("shutter_recess", opening(0.02), -1.08, -0.85, "ram_shadow"))
    for j in range(7):
        z = height - 1.93 - j * 1.03
        if H.DAMAGED and i == 0 and j in (3, 5):
            continue
        main.append(bar("slat", -width + 0.07, width - 0.07, -0.87, -0.54, z - 0.91, z, "hk_plate"))
        if j in (3, 4):
            stripe = bar("chevron", -width + 0.14, width - 0.14, -0.56, -0.48, z - 0.91, z, "HOUSE")
            main.append(K.house(stripe, 0.91))
    main.append(bar("header", -width + 0.21, width - 0.21, -0.85, -0.42, height - 2.27, height - 1.42, "ram_iron"))
    main.append(bar("step", -width + 0.1, width - 0.1, -0.7, 0.37, 0.0, 0.36, "ram_edge"))
    # Reinforced end caps, hinge ribs and a louvred service return.
    for sign in (-1, 1):
        x = sign * (width + 1.35)
        main.append(bar("jamb_foot", x - 0.35, x + 0.35, -3.2, 0.21, 0.19, 1.94, "ram_iron"))
        for j in range(2):
            v = -0.75 - j * 3.2
            main.append(bar("ratchet", x - 0.16, x + 0.16, v - 0.22, v + 0.22, 1.67, height - 1.11, "ram_edge"))
        main.append(bar("shutter_filter", x - 0.13, x + 0.13, -3.79, -0.96, 3.38, height - 2.53, "ram_shadow"))
        for j in range(5):
            z = 3.94 + j * 1.04
            main.append(bar("shutter_vane", x - 0.24, x + 0.24, -3.63, -1.11, z, z + 0.37, "ram_iron"))
    # Recessed red enamel under the threshold and behind the grab rails.
    main.append(K.house(bar("apron", -width + 0.07, width - 0.07, -0.879, -0.544, 1.10, 1.96, "HOUSE"), 0.46))
    for j in range(4):
        t = -2.02 - 1.09 * j
        main.append(bar("hatch_seam", -width + 1.13, width - 1.13, t, t + 0.24, height + 1.21, height + 1.66, "ram_edge"))
    for side in (-1, 1):
        for z in (1.11, 0.59 * height, height - 1.35):
            main.append(BC.bolt("bay_bolt", p(side * (width + 0.57), 0, z), n, 0.28, 0.18, "ram_edge"))
        lamp = bar(
            "bay_light", min(0.21 * side, 1.86 * side), max(0.21 * side, 1.86 * side), -0.86, -0.49, height - 1.27, height - 0.76, "lamp"
        )
        if H.DAMAGED and i == 0:
            lamp.data.materials[0] = H.V3.mat("hk_broken")
            main.append(lamp)
        else:
            glow.append(H.glow_part(lamp, HF.glow_material("GLOW_side", (1.0, 0.65, 0.32), 1.2)))
    anchors.append((f"fx_light_{i + 2}", tuple(p(0, 0.52, height - 0.86)), 0.07 if H.DAMAGED and i == 0 else 0.67))
    return tuple(p(0, -0.82, height + 1.47))


# The two projecting wings flank an armoured tunnel. The outer door
# follows the ram, the inner opening stays square to the walk lane.
FACE = detail.GateFace(7.0, -2.63, YAW)
PORTAL = H.HALL.portal
ORIGINAL_FRONT = H.HALL.GATE["front"]


def splay(part):
    # The rear hinges and shutters do not move. Shorten the east return
    # and flare each course of the floor to meet the landing.
    for v in part.data.vertices:
        x, y, _ = v.co
        blend = max(0.0, (16.8 - y) / (16.8 - ORIGINAL_FRONT))
        v.co.y += blend * (FACE.front(x) - ORIGINAL_FRONT)
    part.data.update()


def gate(out, glow, anchors):
    body, glass, fittings = [], [], []
    PORTAL(body, glass, fittings)
    for part in body + glass:
        name = part.name
        if name.startswith(("gate_casting", "gate_rib", "guide_")):
            splay(part)
        elif name.startswith(("gate_face", "gate_boot", "gate_lip")):
            for v in part.data.vertices:
                x, y, _ = v.co
                v.co.y = FACE.front(x) + (y - ORIGINAL_FRONT) / FACE.across.x
            part.data.update()
        elif name.startswith(("actuator_", "signal_")):
            sign = -1 if name.endswith("_0") else 1
            x = FACE.x + sign * (9.07 if name.startswith("actuator_") else 7.72)
            FACE.mount(part, x, ORIGINAL_FRONT)
        elif name.startswith(("gate_lamp", "glow_gate_lamp")):
            FACE.mount(part, FACE.x, ORIGINAL_FRONT)
    out.extend(body)
    glow.extend(glass)
    for label, (x, y, z), size in fittings:
        anchors.append((label, tuple(FACE.point(x, ORIGINAL_FRONT - y, z)), size))
    anchors.append(("fx_lintel_0", (FACE.x, FACE.front(2.42) - 0.62, 22.65), 6.35))


def tread(name, x0, x1, y0, y1, z0, z1, material, bevel):
    """Fold only the exposed edge. The underside sits inside the deck."""
    rings = []
    for z, b in ((z0, 0), (z1 - bevel, 0), (z1, bevel)):
        rings.append([(x0 + b, y0 + b, z), (x1 - b, y0 + b, z), (x1 - b, y1 - b, z), (x0 + b, y1 - b, z)])
    return H.HALL.loft(name, rings, material)


def jamb(name, x0, x1, y0, y1, z0, z1, material, bevel):
    """An octagonal housing with two square-cut ends."""
    b = bevel
    section = [(x0 + b, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - b),
               (x1 - b, y1), (x0 + b, y1), (x0, y1 - b), (x0, y0 + b)]
    return K.prism(name, section, z0, z1, material)


def passage(main, glow):
    """Raised tread plates, low guide lights and a working light behind the shutters."""
    main.append(K.box("deck", 0.34, 13.66, -7.37, 16.25, 0.01, 0.15, "ram_shadow"))
    for j in range(8):
        y = -7.24 + j * 2.88
        main.append(tread("deck_plate", 1.96, 12.04, y, y + 2.67, 0.11, 0.26, "ram_iron", 0.05))

    amber = HF.glow_material("GLOW_guide", (1.0, 0.37, 0.10), 0.82)
    for side in (-1, 1):
        x = 7.0 + 5.79 * side
        main.append(tread("deck_rail", x - 0.58, x + 0.58, -7.28, 16.36, 0.08, 0.27, "ram_edge", 0.06))
        for j in range(5):
            if H.DAMAGED and (j + side) % 3:
                continue
            y = -6.31 + j * 4.78
            light = K.box("waylight", x - 0.19, x + 0.19, y, y + 1.94, 0.26, 0.29, "lamp")
            glow.append(H.glow_part(light, amber))

        x = 7.0 + 6.42 * side
        for y in (0.25, 8.38):
            main.append(jamb("wall_lamp", x - 0.36, x + 0.36, y - 0.74, y + 0.74, 6.3, 10.9, "ram_iron", 0.12))
            if H.DAMAGED and side > 0:
                continue
            slit = K.box("wall_light", x - 0.42, x + 0.42, y - 0.33, y + 0.33, 6.94, 10.26, "lamp")
            glow.append(H.glow_part(slit, amber))

    main.append(jamb("vent_frame", 3.92, 10.08, 16.0, 16.88, 4.1, 8.61, "ram_iron", 0.13))
    for j in range(4):
        z = 4.76 + 0.91 * j
        if H.DAMAGED and j != 2:
            continue
        grille = K.box("vent", 4.42, 9.58, 15.92, 16.11, z, z + 0.41, "lamp")
        glow.append(H.glow_part(grille, amber))


def threshold(main):
    """Short metal landing between the flanking bowls."""
    def insert(label, x0, x1, v0, v1, z, mat):
        rings = [
            [(x, FACE.front(x) - v, height) for x, v in ((x0, v0), (x0, v1), (x1, v1), (x1, v0))]
            for height in (0.03, z)
        ]
        return H.HALL.loft(label, rings, mat)

    main.append(insert("sill", 0.8, 13.2, 0.50, 5.2, 0.143, "ram_shadow"))
    for j in range(3):
        v = j * 1.37 + 1.03
        main.append(insert("tread", 1.77, 12.23, v, v + 1.16, 0.216, "ram_iron"))
    for sign in (-1, 1):
        x = FACE.x + 5.66 * sign
        main.append(insert("landing_edge", x - 0.39, x + 0.39, 0.5, 5.11, 0.244, "ram_edge"))
        for j in range(3):
            u = FACE.x + sign * (4.11 - j * 0.51)
            main.append(insert("slot", u - 0.118, u + 0.118, 3.86, 4.86, 0.239, "ram_shadow"))
        stripe = insert("edge_mark", x - 0.2, x + 0.2, 2.64, 4.94, 0.286, "HOUSE")
        main.append(K.house(stripe, 0.82))


def keep(main, moving, anchors):
    # The new shutter occupies the service intake's old hood. The filter
    # moves to its side return, clear of the doorway and the rotor above.
    shell = []
    H.HALL.hall(shell, moving, anchors)
    for part in shell:
        if part.name.startswith("service_hall"):
            # Pull the service bay clear of the right-hand jamb.
            for v in part.data.vertices:
                x, y, _ = v.co
                v.co.x += max(0, 20.25 - x) * 0.52 * H._ss(y, 19.0, 2.0)
            part.data.update()
        if part.name.startswith("filter_"):
            bpy.data.objects.remove(part, do_unlink=True)
        else:
            main.append(part)
    glow = next(parts for parts, node, *_ in moving if node == "glow")
    n, m = len(main), len(glow)
    passage(main, glow)
    for part in main[n:] + glow[m:]:
        if part.name.startswith(("deck", "waylight", "wall_l")):
            splay(part)
    threshold(main)
    left = shutter(main, glow, anchors, 0, (-14.6, 3.0), -112, 17.39, 4.12, 12.62)
    right = shutter(main, glow, anchors, 1, (20.5, 5.2), -67, 14.46, 3.71, 11.46)
    burners = (left, (7.4, FACE.y + 0.25, 24.9), right, (-13.4, 27.1, 21.7))
    detail.lamp_radii(anchors, 0.72, 0.82)
    detail.fire_points(main, moving, anchors, burners, H.DAMAGED, "hk_coal", "ram_shadow")


def temper(T, name, kind, ctx, cur, rough, metal, W):
    """Let the bleached crown grade into a smoke-darkened nose."""
    cur, rough, metal = H.surface_extra(T, name, kind, ctx, cur, rough, metal, W)
    if name == "ram_bone":
        _, f, _, _ = H._attr(T, "skull_p")
        shade = T.remap(f, 10.0, 21.0, 0.0, 0.50)
        cur = T.mix(shade, cur, T.rgb((0.31, 0.27, 0.24)), "MULTIPLY")
        if not H.DAMAGED:
            crown = T.mul(T.remap(f, 3.0, 14.0, 0.41, 0.0), T.remap(ctx["nrm"].outputs["Z"], -0.2, 0.6, 0.0, 1.0))
            cur = T.mix(crown, cur, T.rgb((0.94, 0.911, 0.82)), "SCREEN")
    elif name == "ram_horn":
        _, t, psi, facing = H._attr(T, "horn_k")
        # A porous core on the inside of the curl, rubbed ridges outside.
        band = T.opf("PINGPONG", psi, 0.5)
        grooves = T.remap(band, 0.174, 0.014, 0.0, 0.438)
        flank = T.remap(facing, 0.64, -0.8, 0.0, 0.31)
        root = T.remap(t, 0.26, 0.0, 0.0, 0.36)
        aged = T.opf("ADD", grooves, T.opf("MAXIMUM", flank, root))
        cur = T.mix(aged, cur, T.rgb((0.524, 0.341, 0.187)), "MULTIPLY")
        crest = T.mul(T.remap(band, 0.21, 0.45, 0.0, 0.22), T.remap(facing, -0.17, 0.76, 0.0, 1.0))
        cur = T.mix(crest, cur, T.rgb((0.925, 0.718, 0.476)), "SCREEN")
        rough = T.mixf(crest, rough, 0.47)
    elif name in ("ram_iron", "ram_shadow", "hk_shell", "hk_black"):
        # Keep the large castings legible through the warm dust layer.
        cur = T.mix(0.35, cur, T.rgb((0.49, 0.61, 0.84)), "MULTIPLY")
    return cur, rough, metal


def configure():
    # Keep the existing mask, horn UVs and moving nodes. Author the axial
    # profiles and heading here before the shared generator builds them.
    H.HALL.portal = gate
    H.HALL.GATE["front"] = FACE.front(0.2) - 1.0
    H.HALL.BRAZIERS = ((-3.40, -12.15), (16.90, -9.49))
    H.CENTRE, H.FORWARD, H.LATERAL, H.YAW = CENTRE, ALONG, CROSS, YAW
    H.dorsal_crest = yoke
    H.head_point, H.eyes, H.muzzle = position, eyes, muzzle
    H.horn_path, H.horn_radial, H.horn_surface = path, radial, horn_surface
    H._F1 = HS.curve([(0.0, 20.9), (15.0, 20.6), (27.0, 20.35), (45.0, 20.52), (60.0, 20.3), (110.0, 20.3)])
    H.EYE.update(r=(2.16, 1.66), h=1.49)
    H.HORN.update(step=(0.98, 0.51), vein=(0.54, 0.91))
    H.SCORCH = tuple((x, y, z, r * 1.26) for x, y, z, r in H.SCORCH) + ((-20.28, -11.9, 13.31, 7.6), (25.01, -7.43, 11.8, 6.2))
    H.H_DARK = (0.194, 0.118, 0.066)
    H.B_VEIL = (0.756, 0.685, 0.577)
    H.B_SUTURE = (0.469, 0.401, 0.296)
    H.H_WORN = (0.857, 0.729, 0.502)
    H.H_PALE = (0.854, 0.71, 0.491)
    parts = [("troop hall", keep), ("gorget and horns", H.mantle), ("ram mask", mask), ("checks", H.check_plan)]
    red = {
        "hk_eye": (0.71, 0.032, 0.003),
        "hk_eye_md": (0.29, 0.009, 0.002),
        "hk_eye_dk": (0.14, 0.004, 0.001),
        "hk_eye_hi": (0.98, 0.163, 0.034),
    }
    if H.DAMAGED:
        red = {k: tuple(v * 0.69 for v in rgb) for k, rgb in red.items()}
    BC.setup(
        H.KEY,
        parts,
        col={
            "ram_iron": (0.211, 0.232, 0.262),
            "ram_bone": (0.915, 0.862, 0.742),
            "ram_bridge": (0.707, 0.633, 0.501),
            "hk_shell": (0.309, 0.31, 0.316),
            "ram_ivory": (0.954, 0.899, 0.754),
            "ram_alloy": (0.58, 0.566, 0.515),
            "hk_eye": (0.90, 0.045, 0.012),
        },
        spec={"ram_bridge": (0.1, 0.52, "paint")},
        emit=red,
        SURFACE_EXTRA=temper,
        NODES=dict(H.NODES, eye_0="convex red inlay on the ram’s left", eye_1="convex red inlay on the ram’s right"),
        ANCHOR_DOC=dict(
            H.ANCHOR_DOC,
            fx_lintel_0="half width and last covered step of the portal",
            fx_light_2="..3: bay lamps",
            fx_fire_0="..3: burning casings",
        ),
    )


if __name__ == "__main__":
    configure()
    H.RK.strip_images = detail.compact_lod
    if H.DAMAGED:
        H.run_damaged()
    else:
        BC.main()
