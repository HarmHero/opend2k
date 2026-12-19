"""Blender construction and surfacing tools for the Reimagined vehicles and factories.

Meshes are made in local design coordinates (+Y forward, Z up). Pivots remain in the
same coordinate system even when nested. Export converts to glTF axes once.
"""
import math
import sys
from contextlib import contextmanager
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import combat_tank_v2 as V2  # noqa: E402


def linear(hex_colour):
    return V2.srgb_to_linear(tuple(v / 255 for v in bytes.fromhex(hex_colour)))


def rect(x0, x1, y0, y1, corner=0):
    """Eight clipped corners in the working plane, or a plain rectangle."""
    if not corner:
        return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    a = min(corner, 0.48 * (x1 - x0), 0.48 * (y1 - y0))
    return [(x0 + a, y0), (x1 - a, y0), (x1, y0 + a), (x1, y1 - a),
            (x1 - a, y1), (x0 + a, y1), (x0, y1 - a), (x0, y0 + a)]


def bilateral(half):
    return half + [(-x, y) for x, y in reversed(half)]


def section(axis, p, depth):
    if axis == 'x':
        return (depth, *p)
    if axis == 'y':
        return (p[0], depth, p[1])
    return (*p, depth)


def plane(polygon, depth, axis='z'):
    if callable(depth):
        return [section(axis, p, depth(*p)) for p in polygon]
    return [section(axis, p, depth) for p in polygon]


def inset(poly, distance):
    """Offset a convex outline. Keep its corner count for matching two rings."""
    pts = [Vector(q) for q in poly]
    winding = sum(a.x * b.y - a.y * b.x for a, b in zip(pts, pts[1:] + pts[:1]))
    sign = 1 if winding > 0 else -1
    out = []
    for i, p in enumerate(pts):
        d = (p - pts[i - 1]).normalized()
        e = (pts[(i + 1) % len(pts)] - p).normalized()
        v = (d + e) / max(0.10, 1 + d.dot(e))
        out.append(tuple(p + sign * distance * Vector((-v.y, v.x))))
    return out


class Part:
    def __init__(self, kit, name, origin, parent):
        self.kit, self.name, self.origin, self.parent = kit, name, Vector(origin), parent
        self.bm = bmesh.new()
        self.transform = Matrix.Identity(4)
        self.names = []
        self.edges = {}

    @contextmanager
    def pose(self, at=(0, 0, 0), mirror=1, rot=0, axis='Z'):
        old = self.transform
        self.transform = old @ Matrix.Translation(Vector(at)) @ Matrix.Rotation(rot, 4, axis) @ Matrix.Diagonal((mirror, 1, 1, 1))
        try:
            yield self
        finally:
            self.transform = old

    def colour(self, name):
        if name not in self.names:
            assert name in self.kit.paints, name
            self.names.append(name)
        return self.names.index(name)

    def loft(self, mat, rings, bevel=0, segments=1, loop=False):
        """Closed solid or continuous ring. A list of names assigns one finish per band."""
        bm, xform = self.bm, self.transform
        width = len(rings[0])
        assert width >= 3 and all(len(r) == width for r in rings)
        names = mat if isinstance(mat, (list, tuple)) else [mat]
        rr = [[bm.verts.new(xform @ Vector(p)) for p in row] for row in rings]
        for j in range(len(rr) if loop else len(rr) - 1):
            a, b = rr[j], rr[(j + 1) % len(rr)]
            colour = self.colour(names[min(j, len(names) - 1)])
            for i in range(-1, width - 1):
                bm.faces.new([a[i], a[i + 1], b[i + 1], b[i]]).material_index = colour
        if not loop:
            bm.faces.new(rr[0][::-1]).material_index = self.colour(names[0])
            bm.faces.new(rr[-1]).material_index = self.colour(names[-1])
        if bevel:
            self.edges.setdefault((bevel, segments), []).extend(v for row in rr for v in row)

    def plate(self, mat, poly, a, b, axis='z', bevel=0, segments=1):
        self.loft(mat, [plane(poly, q, axis) for q in (a, b)], bevel, segments)

    def box(self, mat, x0, x1, y0, y1, z0, z1, bevel=0, corner=0, segments=1):
        self.plate(mat, rect(x0, x1, y0, y1, corner), z0, z1, bevel=bevel, segments=segments)

    def rim(self, mat, poly, a, b, inset_by, axis='z', bevel=0):
        inner = inset(poly, inset_by)
        self.loft(mat, [plane(p, h, axis) for p, h in ((poly, a), (poly, b), (inner, b), (inner, a))],
                  bevel=bevel, loop=True)

    def lathe(self, mat, centre, profile, axis='z', n=16, loop=False, phase=0):
        circle = [(math.cos(math.tau * i / n + phase), math.sin(math.tau * i / n + phase)) for i in range(n)]
        a, b = centre
        self.loft(mat, [[section(axis, (a + x * radius, b + y * radius), distance) for x, y in circle]
                        for distance, radius in profile], loop=loop)

    def disc(self, mat, centre, radius, a, b, axis='z', n=12, bevel=0):
        if bevel:
            d = min(abs(b - a) * .44, radius * .4, bevel)
            e = d if b > a else -d
            rows = [(a, radius - d), (a + e, radius), (b - e, radius), (b, radius - d)]
        else:
            rows = [(a, radius), (b, radius)]
        self.lathe(mat, centre, rows, axis, n)

    def rod(self, mat, start, end, r, tip=None, n=8):
        v = (Vector(end) - Vector(start)).normalized()
        u = v.orthogonal().normalized()
        w = v.cross(u)
        circle = [u * math.cos(math.tau * i / n) + w * math.sin(math.tau * i / n) for i in range(n)]
        self.loft(mat, [[Vector(p) + k * pt for pt in circle] for p, k in ((start, r), (end, tip or r))])

    def build(self):
        bm = self.bm
        bm.normal_update()
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.normal_update()
        for (amount, segments), vs in self.edges.items():
            es = [e for v in vs for e in v.link_edges
                  if e.verts[0] == v and e.is_manifold and e.calc_face_angle(0) > 0.56]
            if es:
                bmesh.ops.bevel(bm, geom=es + vs, offset=amount, segments=segments, affect='EDGES',
                                clamp_overlap=True, profile=0.5)
        bm.normal_update()
        me = bpy.data.meshes.new(self.name)
        bm.to_mesh(me)
        bm.free()
        for name in self.names:
            me.materials.append(self.kit.material(name))
        me.transform(Matrix.Scale(self.kit.scale, 4) @ Matrix.Translation(-self.origin))
        me.update()
        o = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(o)
        parent = self.kit.objs[self.parent]
        origin = self.kit.parts[self.parent].origin if self.parent else Vector((0, 0, 0))
        o.parent = parent
        o.location = (self.origin - origin) * self.kit.scale
        V2.smooth_by_angle(o, 34)
        bpy.context.view_layer.objects.active = o
        wn = o.modifiers.new("Panel normals", "WEIGHTED_NORMAL")
        wn.keep_sharp = True
        wn.weight = 60
        bpy.ops.object.modifier_apply(modifier=wn.name)
        return o


class Kit:
    def __init__(self, key, paints, tint, scale=1 / 32):
        self.paints, self.tint, self.scale, self.key = paints, tint, scale, key
        self.parts, self.materials = {}, {}
        self.root = bpy.data.objects.new(key, None)
        bpy.context.scene.collection.objects.link(self.root)
        self.objs = {None: self.root}

    def part(self, name, origin=(0, 0, 0), parent=None):
        assert name not in self.parts
        self.parts[name] = Part(self, name, origin, parent)
        return self.parts[name]

    def marker(self, name, origin, parent=None):
        """Attach an existing named effect socket to a built node in design coordinates."""
        obj = bpy.data.objects.new(name, None)
        bpy.context.scene.collection.objects.link(obj)
        obj.parent = self.objs[parent]
        base = self.parts[parent].origin if parent else Vector((0, 0, 0))
        obj.location = (Vector(origin) - base) * self.scale
        bpy.context.view_layer.update()
        return obj

    def material(self, name):
        if name in self.materials:
            return self.materials[name]
        # (paint colour, roughness, metallic, family, optional glow and sky-facing tint)
        base, rough, metal, family, *glow = self.paints[name]
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        shader = mat.node_tree.nodes['Principled BSDF']
        rgb = linear(base)
        if family == "team":
            rgb = [c * 1.58 * t for c, t in zip(rgb, self.tint)]
        mat.diffuse_color = (*rgb, 1)
        shader.inputs['Base Color'].default_value = (*rgb, 1)
        shader.inputs['Roughness'].default_value = rough
        shader.inputs['Metallic'].default_value = metal
        if glow:
            shader.inputs['Emission Color'].default_value = (*rgb, 1)
            shader.inputs['Emission Strength'].default_value = glow[0] * 1.45
        self.materials[name] = mat
        return mat

    def build(self):
        for name, part in self.parts.items():
            self.objs[name] = part.build()
        bpy.context.view_layer.update()
        tris = 0
        for o in self.meshes:
            o.data.calc_loop_triangles()
            tris += len(o.data.loop_triangles)
        print(f"Built {self.key}: {len(self.meshes)} mesh nodes, {tris:,} triangles", flush=True)
        return self.root

    @property
    def meshes(self):
        return [o for name, o in self.objs.items() if name is not None]


def _bake(kit, size, samples, reach, bevel):
    """Geometry-space inputs, all maps on one UV set. Keep a single material at runtime."""
    import numpy as np
    import reimagined_kit as rk
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.render.bake.margin_type = 'EXTEND'
    procs = {}
    for i, mat in enumerate(kit.materials.values(), start=1):
        p = dict(mat=mat, emit=mat.node_tree.nodes.new('ShaderNodeEmission'))
        rk.aux_sockets(p, i, bevel)
        procs[mat.name] = p
    objs = kit.meshes
    print(f"Unwrapping {kit.key} for a {size}px atlas", flush=True)
    V2.uv_unwrap(objs, margin=.0018)
    if getattr(kit, "texel_scale", None):
        from reimagined_atlas import repack_surfaces
        repack_surfaces(kit, size)
    maps = {}
    for key in ("pos", "nrm", "tan", "bev", "id"):
        discrete = key == "id" and getattr(kit, "preserve_material_ids", False)
        data = rk.bake_pass(objs, procs, lambda p: p["aux"][key], "shop_" + key, size,
                            samples=max(4, samples // 3) if key == "bev" else 1,
                            margin=0 if discrete else 8)
        if key == "id":
            maps[key] = np.rint(data[..., 0] * 255).astype(np.uint8)
            if discrete:
                from reimagined_atlas import island_padding, pad_material_ids
                margin = island_padding(size) if getattr(kit, "texel_scale", None) else 8
                maps[key] = pad_material_ids(maps[key], margin)
        else:
            maps[key] = (data[..., :3] - .5) / (.125 if key == "pos" else .5)
        del data
    # A moving part parked inside a wall needs its own occlusion. Separate
    # these objects for AO only. Keep the rest coordinates for the other maps.
    free = [(o, o.location.copy()) for o in getattr(kit, "isolated_ao", ())]
    try:
        for i, (obj, _) in enumerate(free):
            obj.location.x += 6 * (i + 1)
        if free:
            bpy.context.view_layer.update()
        maps["ao"] = rk.bake_ao(objs, procs, size, distance=reach, samples=samples)
    finally:
        for obj, original in free:
            obj.location = original
        if free:
            bpy.context.view_layer.update()
    return maps


def _field(lattice, pos, width, offset):
    """Trilinear value noise in model space. Large masses, fine grain and vertical streaks."""
    import numpy as np
    p = pos / np.asarray(width, np.float32) + offset
    base = np.floor(p)
    t = p - base
    u, v, w = (t * t * (3 - 2 * t)).transpose(2, 0, 1)
    i, j, k = (base.astype(np.int32) & 63).transpose(2, 0, 1)

    def xy(z):
        a = lattice[i, j, z] * (1 - u) + lattice[i + 1, j, z] * u
        b = lattice[i, j + 1, z] * (1 - u) + lattice[i + 1, j + 1, z] * u
        return a * (1 - v) + b * v

    return xy(k) * (1 - w) + xy(k + 1) * w


def _surface(maps, paints, lattice, scale, dust, exposure=None, panel_finish=None):
    """Weather by exposure and position. Output tangent normals in the glTF +Y convention."""
    import numpy as np
    from reimagined_kit import _norm as unit

    def clamp(v):
        return np.clip(v, 0, 1)

    def dot(a, b):
        return np.einsum('ijk,ijk->ij', a, b)

    def ramp(v, low, high):
        x = clamp((v - low) / (high - low))
        return x * x * (3 - 2 * x)

    def rgb(values):
        return np.asarray(values, np.float32)

    ids = maps["id"]
    pos = maps["pos"] / scale
    n = unit(maps["nrm"])
    t = unit(maps["tan"] - n * dot(n, maps["tan"])[..., None])
    b = np.cross(n, t)
    # Mirrored faces need the sign of the v gradient, too.
    dv = np.gradient(pos, axis=0)
    b *= np.where(dot(b, dv) < 0, -1, 1)[..., None]
    bev = unit(maps["bev"])
    occ = clamp(maps["ao"])
    up = clamp(.15 + n[..., 2] * 1.05)
    low = 1 - ramp(pos[..., 2], .0, .34)
    edge = clamp((1 - dot(n, bev)) * 14)
    # Pick up the corners already rounded in geometry, where the shader bevel is small.
    for axis in (0, 1):
        dp, dn = np.gradient(pos, axis=axis), np.gradient(n, axis=axis)
        delta = np.sqrt(dot(dp, dp))
        curvature = dot(dn, dp) / (delta + .00001)
        ok = (delta < .026) & (np.roll(ids, 1, axis) == np.roll(ids, -1, axis))
        edge = np.maximum(edge, .79 * ok * ramp(curvature, .05, .6))

    cols = rgb([[c / 255 for c in bytes.fromhex(row[0])] for row in paints])[ids]
    # Lacquer or coated glass may shift colour towards its crown. Use the actual smooth
    # surface angle so colour stays continuous across the UV seams.
    for i, row in enumerate(paints):
        if len(row) > 5:
            w = (ids == i) * ramp(n[..., 2], .08, .99) ** 2
            cols += (rgb(list(bytes.fromhex(row[5]))) / 255 - cols) * w[..., None]
    rough, metallic = rgb([row[1:3] for row in paints])[ids].transpose(2, 0, 1)
    glow = rgb([row[4] if len(row) >= 5 else 0 for row in paints])[ids]
    def family(*names):
        return rgb([row[3] in names for row in paints])[ids]
    painted = family("paint", "team")
    steel = family("steel")
    track = family("track")
    team = family("team")
    glass = family("glass")
    solid = painted + steel + track
    exposed = clamp(.24 + .47 * up + .45 * low + .32 * track) * (.36 + .64 * occ)
    # Infrequent broken flecks around edges, longer drags and rain shadows on the flanks.
    mass = _field(lattice, pos, .143, 4)
    patch = _field(lattice, pos, .042, 9)
    grit = _field(lattice, pos, .011, 17)
    speck = _field(lattice, pos, .0043, 21)
    runs = _field(lattice, pos, (.012, .012, .123), 26)
    dragged = _field(lattice, pos, (.0041, .104, .0041), 32)
    breakup = patch * .44 + grit * .61 + speck * .59
    scuff = ramp(dragged + .3 * speck, .64, .89) * (.21 + .79 * exposed)
    fleck = ramp(breakup + edge * .72 + low * .17 + scuff * .44, .71, 1.11) * painted
    wear = clamp(edge * (.43 + .51 * exposed + .44 * breakup) + scuff * .42) * solid
    grime = clamp((1 - occ) * (.67 + .31 * patch) + ramp(runs + patch * .38, .32, .91) * (1 - up) * .44)
    # Fine mineral dust pools in pockets. Rubbed edges remain brighter and more polished.
    sand = clamp((.03 + .088 * up + .27 * low + .177 * track + .1 * (1 - occ))
                 * (.83 + .38 * mass + .52 * patch + .42 * grit) - .16 * wear) * dust
    sand *= (1 - .88 * glass) * (1 - .63 * team) * (.33 + .67 * occ)
    grain = mass * .082 + patch * .079 + grit * .071 + speck * .077 + runs * .043 * (1 - up)
    shade = (1 + grain * (.39 + .61 * solid) - .28 * grime - .13 * low * painted) * (.86 + .14 * occ)
    cols *= shade[..., None]
    # The primer and chipped spots follow the underlying edge, down to individual grains.
    primed = ramp(fleck, .035, .4)
    exposed_metal = ramp(fleck, .37, .88)
    cols += ((rgb([.68, .64, .55]) - cols) * primed[..., None]) * .72
    cols += ((rgb([.27, .255, .237]) + (.16 * grit)[..., None] - cols) * exposed_metal[..., None]) * .93
    cols += (wear * (.065 + .115 * (steel + track)))[..., None]
    cols += (rgb([.68, .52, .372]) - cols) * sand[..., None]
    metallic += exposed_metal * (.61 - metallic)
    metallic *= 1 - .77 * sand
    rough += (.13 * speck + .12 * patch + .08 * grit + .044 * mass - .28 * wear) * solid
    rough += .13 * grime + (.88 - rough) * sand
    # Keep baked weather optional. Smaller vehicles use the unmodified finish.
    relief = 0
    if exposure is not None:
        relief = exposure(maps["pos"], n, occ, edge, solid, team, lattice, cols, rough, metallic)
    if panel_finish is not None:
        relief = relief + panel_finish(ids, maps["pos"], occ, lattice, _field, cols, team, rough, metallic)
    rough = np.clip(rough, .115, .97)
    mask = team * clamp(1 - .83 * exposed_metal - .095 * wear - .21 * sand)
    orm = np.stack((.09 + .91 * occ, rough, metallic, mask), axis=-1)

    # Modest relief at chips and scratches. Never treat a UV island boundary as a groove.
    height = (speck * .051 + grit * .038 + patch * .09 + mass * .19 - .075 * scuff - .147 * exposed_metal) * solid + relief
    blended = unit(n * .24 + bev * .76)
    tn = np.stack((dot(blended, t), dot(blended, b), np.maximum(.44, dot(blended, n))), axis=-1)
    for axis in (0, 1):
        dp = np.gradient(pos, axis=axis)
        dist = np.sqrt(dot(dp, dp))
        ok = (dist < .012) & (dist > .000075) & (np.roll(ids, -1, axis) == np.roll(ids, 1, axis))
        tn[..., 1 - axis] -= np.gradient(height, axis=axis) * ok
    tn = unit(tn)
    tn[ids == 0] = (0, 0, 1)
    return dict(color=clamp(cols), orm=clamp(orm), normal=tn * .5 + .5, emit=np.repeat(glow[..., None], 3, axis=-1))


def weather(kit, maps, scale=1, dust=1):
    """Work in strips, with neighbours for the finite differences, even for large factory atlases."""
    import numpy as np
    seed = np.random.default_rng(20261216)
    field = seed.random((64, 64, 64), dtype=np.float32) * 2 - 1
    lattice = np.pad(field, ((0, 1),) * 3, mode='wrap')
    paints = [("373431", .65, .07, "void")] + [kit.paints[name] for name in kit.materials]
    panel_finish = getattr(kit, 'panel_finish', None)
    if panel_finish is not None:
        from functools import partial
        panel_finish = partial(panel_finish, {name: i for i, name in enumerate(kit.materials, 1)})
    h, w = maps['id'].shape
    planes = {k: np.empty((h, w, c), np.uint8) for k, c in (('color', 3), ('orm', 4), ('normal', 3), ('emit', 3))}
    for a in range(0, h, 96):
        b = min(a + 96, h)
        i, j = max(a - 2, 0), min(h, b + 2)
        block = _surface({k: v[i:j] for k, v in maps.items()}, paints, lattice, scale, dust,
                         getattr(kit, 'exposure', None), panel_finish)
        for k, layer in block.items():
            planes[k][a:b] = np.rint(255 * layer[a - i:b - i])
    return planes


def shade_atlas(path, trim=None):
    """Keep normal shading AND the sparse light mask on this single-material atlas.

    The legacy importer recognises pre-lit meshes by emissiveFactor > .05 irrespective
    of texture coverage. For those meshes a name containing LIGHT also means the
    entire surface is a lamp. Keep the factor small and use glTF's emissive strength
    to preserve exactly one unit of emission where the map is white. Do this for
    both meshes since the distant geometry carries its own material parameters.
    """
    import reimagined_kit as rk
    doc, data = rk.read_glb(path)
    ext = "KHR_materials_emissive_strength"
    mat = doc["materials"][0]
    if "emissiveTexture" not in mat:
        return
    strength = mat.get("extensions", {}).get(ext, {}).get("emissiveStrength", 1)
    rgb = [v * strength for v in mat["emissiveFactor"]]
    if max(rgb) > 1:
        raise ValueError("This shader expects a normalised emissive atlas")
    mat["emissiveFactor"] = [v / 32 for v in rgb]
    mat.setdefault("extensions", {})[ext] = {"emissiveStrength": 32}
    if ext not in doc.setdefault("extensionsUsed", []):
        doc["extensionsUsed"].append(ext)
    views = [data[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]] for v in doc["bufferViews"]]
    if trim is not None:
        trim(doc, views)
    rk.write_glb(path, doc, views)


def finish(kit, maps, out, work, lod=.37, scale=1, dust=1, whole=0):
    """Export the atlas, the full glTF and the shared-texture simplified mesh."""
    import reimagined_kit as rk
    import combat_tank_v3 as v3

    work = Path(work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    full = Path(out).resolve() / (kit.key + ".glb")
    simplified = full.with_name(full.stem + "_lod1.glb")
    print("Surfacing", kit.key, flush=True)
    images = weather(kit, maps, scale=scale, dust=dust)
    dense = bool(getattr(kit, "texel_scale", None))
    pngs = {k: rk.write_png(str(work / ("rm_" + k + ".png")), pixels[::-1], filter_up=dense)
            for k, pixels in images.items()}
    material = bpy.data.materials.new(kit.key + "_finish")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    shader = nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value = (1, 1, 1, 1)
    for k, socket in (("color", "Base Color"), ("emit", "Emission Color")):
        if k == 'emit':
            if not images[k].any():
                continue
            shader.inputs["Emission Strength"].default_value = 1
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(str(work / ("rm_" + k + ".png")), check_existing=False)
        material.node_tree.links.new(tex.outputs['Color'], shader.inputs[socket])
    for obj in kit.meshes:
        mesh = obj.data
        mesh.materials.clear()
        mesh.materials.append(material)
        for f in mesh.polygons:
            f.material_index = 0

    v3.export_glb(kit.root, str(full))
    rk.glb_patch(str(full), pngs["color"], pngs["orm"], pngs["normal"])
    shade_atlas(full)
    print(f"Exported {full.name} ({full.stat().st_size // 1024} KiB)", flush=True)
    if lod:
        rk.export_lod(kit.root, str(simplified), lod, whole=whole)
        rk.strip_images(str(simplified))
        shade_atlas(simplified, getattr(kit, "distant_trim", None))
    return full


def export(kit, out, work, size=2048, samples=48, lod=.37, scale=1, dust=1, whole=0):
    maps = _bake(kit, size, samples, .092 * scale, .0038 * scale)
    return finish(kit, maps, out, work, lod, scale, dust, whole=whole)
