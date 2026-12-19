"""Map operations used when baking the Reimagined material atlas."""
from math import ceil, floor


ISLAND_MARGIN = 3/2048


def island_padding(size):
    """Keep extrapolated labels within the island's own half of the gap."""
    return ceil(ISLAND_MARGIN * size)


def texel_offset(triangle, size):
    """Translate a UV triangle's centroid to the nearest pixel centre."""
    def offset(u):
        return (floor(u*size)+.5)/size - u
    return tuple(offset((a+b+c)/3.) for a, b, c in zip(*triangle))


def align_islands(mesh, size):
    """Give even the smallest caps their own sample before extending the paint."""
    from bpy_extras.mesh_utils import mesh_linked_uv_islands
    from mathutils import Vector

    mesh.calc_loop_triangles()
    uv = mesh.uv_layers.active.data
    largest = {}
    for tri in mesh.loop_triangles:
        area = tri.area
        if tri.polygon_index not in largest or largest[tri.polygon_index][0] < area:
            largest[tri.polygon_index] = area, tuple(tri.loops)
    for island in mesh_linked_uv_islands(mesh):
        _, corners = max(largest[i] for i in island)
        delta = Vector(texel_offset([uv[j].uv for j in corners], size))
        for i in island:
            for j in mesh.polygons[i].loop_indices:
                uv[j].uv += delta


def seam_vertices(mesh, slots):
    """Find splits on the specified surface, ignoring its lining and returns."""
    uv = mesh.uv_layers.active.data
    first = {}
    seams = set()
    for face in mesh.polygons:
        if face.material_index in slots:
            for i in face.loop_indices:
                v = mesh.loops[i].vertex_index
                point = tuple(uv[i].uv)
                if first.setdefault(v, point) != point:
                    seams.add(v)
    return seams


def repack_surfaces(kit, size):
    """Spend more of the existing atlas on the parts seen from above.

    The smart projection leaves all objects selected. Preserve the continuous
    paint across the roof but isolate the light lenses from their metal rims.
    """
    import bpy
    from bpy_extras.mesh_utils import mesh_linked_uv_islands

    lights = {kit.materials[name] for name, row in kit.paints.items()
              if name in kit.materials and len(row) > 4 and row[4] > 0}
    for obj in kit.meshes:
        mesh = obj.data
        uv = mesh.uv_layers.active.data
        # Smart Project can group both sides of a lamp seam together. Give
        # the small lenses a separate scale before collecting the islands.
        slots = {i for i, mat in enumerate(mesh.materials) if mat in lights}
        if slots:
            for face in mesh.polygons:
                if face.material_index in slots:
                    for i in face.loop_indices:
                        uv[i].uv *= 1.75
        for island in mesh_linked_uv_islands(mesh):
            faces = [mesh.polygons[i] for i in island]
            scale = kit.texel_scale({mesh.materials[f.material_index].name for f in faces})
            if scale == 1.:
                continue
            start = uv[faces[0].loop_start].uv.copy()
            for face in faces:
                for i in face.loop_indices:
                    uv[i].uv = start + (uv[i].uv - start) * scale

    bpy.ops.object.mode_set(mode='EDIT')
    try:
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.select_all(action='SELECT')
        # Leave three pixels of padding on each side at the 2048 bake size.
        bpy.ops.uv.pack_islands(margin_method='FRACTION', margin=ISLAND_MARGIN, rotate=True, scale=True)
    finally:
        bpy.ops.object.mode_set(mode='OBJECT')
    # Each island translates by at most half a pixel along each axis.
    if ISLAND_MARGIN*size > .5**.5:
        for obj in kit.meshes:
            align_islands(obj.data, size)
    # A long collapsed triangle across an atlas split can put the baked
    # shadow of a rib halfway across a roof panel. Pin just the split
    # vertices on surfaces that request it, once the unwrap is final.
    for name, finishes in getattr(kit, "lod_seams", {}).items():
        obj = kit.objs[name]
        slots = {i for i, mat in enumerate(obj.data.materials) if mat.name in finishes}
        pins = seam_vertices(obj.data, slots)
        if pins:
            obj.vertex_groups["lod_pins"].add(sorted(pins), 1., "REPLACE")


def pad_material_ids(labels, margin):
    """Extend painted texels into a blank border without blending material IDs.

    Zero denotes empty space. A weighted colour extension can create unrelated
    paint IDs between two faces, including glass, lights and house colours.
    Find the nearest painted texel along each row, then minimise squared
    distance down the columns. Both passes read a snapshot so the padding
    stops at the requested radius and never wraps across an atlas edge.
    """
    import numpy as np

    result = labels.copy()
    cost = np.where(labels != 0, 0, margin*margin+1).astype(np.int32)
    for axis in (1, 0):
        best, out = cost.swapaxes(0, axis), result.swapaxes(0, axis)
        distance, source = best.copy(), out.copy()
        for step in range(1, margin+1):
            low, high = slice(None, -step), slice(step, None)
            for dest, src in ((high, low), (low, high)):
                candidate = distance[src] + step*step
                closer = candidate < best[dest]
                np.copyto(best[dest], candidate, where=closer)
                np.copyto(out[dest], source[src], where=closer)
    return result
