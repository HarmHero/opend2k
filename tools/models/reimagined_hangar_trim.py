"""Omit disconnected remnants of the distant Ordos workshop’s thin trim."""


def detached(faces, contacts, feet, weld=()):
    """Group faces by shared vertices, UV splits and shell intersections."""
    parent = {}

    def root(i):
        parent.setdefault(i, i)
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    def link(i, j):
        parent[root(i)] = root(j)

    for i, j, k in faces:
        link(i, j)
        link(i, k)
    for i, j in weld:
        link(i, j)
    for i, j in contacts:
        link(faces[i][0], faces[j][0])
    fixed = {root(i) for i in feet}
    loose = {}
    for face in faces:
        r = root(face[0])
        if r not in fixed:
            loose.setdefault(r, set()).update(face)
    return list(loose.values())


def trim_lod(doc, views):
    """Drop isolated scraps left by the collapse of thin wall and hood details.

    Only the stationary shell and base share the floor and its local frame.
    Leave moving pieces, the workshop rig, UVs and vertex buffers intact.
    """
    import numpy as np
    from mathutils.bvhtree import BVHTree

    def array(a, columns):
        b = a["bufferView"]
        dtype = np.dtype({5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]])
        stride = doc["bufferViews"][b].get("byteStride", columns*dtype.itemsize)
        return np.ndarray((a["count"], columns), dtype, views[b], a.get("byteOffset", 0),
                          strides=(stride, dtype.itemsize))

    meshes = []
    faces = []
    offset = 0
    for node in doc["nodes"]:
        if node.get("name") not in ("base", "main"):
            continue
        if any(prop in node for prop in ("translation", "rotation", "scale", "matrix")):
            raise ValueError("The fixed hangar meshes must share a local frame")
        primitive, = doc["meshes"][node["mesh"]]["primitives"]
        vertices = array(doc["accessors"][primitive["attributes"]["POSITION"]], 3)
        a = doc["accessors"][primitive["indices"]]
        tri = array(a, 1).reshape(-1, 3)
        if a.get("byteOffset", 0) or tri.nbytes != len(views[a["bufferView"]]):
            raise ValueError("Expected a dedicated triangle index buffer")
        meshes.append((vertices, a, tri, offset))
        faces.extend((tri.astype(int)+offset).tolist())
        offset += len(vertices)

    # Work in model units with glTF Y up. Seed at the base and the arch feet.
    points = 32.*np.concatenate([vertices for vertices, *_ in meshes])
    feet = np.flatnonzero(points[:, 1] <= .24)
    coords = points.tolist()
    tree = BVHTree.FromPolygons(coords, faces, all_triangles=True, epsilon=.001)
    unique = {}
    weld = [(i, unique.setdefault(tuple(pos), i)) for i, pos in enumerate(coords)]
    islands = detached(faces, tree.overlap(tree), feet, weld)
    unused = np.zeros(len(points), bool)
    for island in islands:
        # A substantial unsupported part needs a geometry fix. Never let
        # the trim pass silently remove an architectural element.
        if len(island) > 48:
            raise ValueError(f"Check detached hangar geometry at {coords[min(island)]}")
        unused[list(island)] = True
    for _, accessor, tri, start in meshes:
        keep = ~unused[start+tri[:, 0].astype(int)]
        if np.count_nonzero(~keep) > .05*len(tri):
            raise ValueError("A large part of the distant hangar has lost support")
        # Blender packs the triangle indices in their own view. The normal
        # glTF writer aligns and repositions all following views.
        index = accessor["bufferView"]
        data = tri[keep]
        accessor["count"] = data.size
        views[index] = data.tobytes()
