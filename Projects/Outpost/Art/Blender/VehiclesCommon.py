"""Shared tools of the Vehicles team: modeling helpers, a stencil font, decals, the
texture bake, the glTF export and the preview check.

Every asset script imports this file, builds its parts with the helpers, gives each
part a material kind and calls `finish_asset`. All textures are made here from noise,
geometry and our own stencil font; nothing is loaded from outside.
"""

import math
import os
import tempfile

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

import ExportCommon

HERE = os.path.dirname(os.path.abspath(__file__))
OUTPOST = os.path.dirname(os.path.dirname(HERE))
MESHES = os.path.join(OUTPOST, "Content", "Meshes")
PREVIEWS = os.path.join(OUTPOST, "Art", "Previews")
# Where the images made along the way are written before they are packed into the .glb
SCRATCH = os.environ.get("VEHICLES_SCRATCH", os.path.join(tempfile.gettempdir(), "outpost_vehicles"))


# ---------------------------------------------------------------------------
# Scene
# ---------------------------------------------------------------------------

def reset_scene():
    """An empty scene in meters."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0
    os.makedirs(SCRATCH, exist_ok=True)
    return scene


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def srgb_to_linear(c):
    c = np.asarray(c, dtype=np.float64)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def lin(rgb):
    """sRGB triple to the linear RGBA that color sockets take."""
    l = srgb_to_linear(rgb[:3])
    return (float(l[0]), float(l[1]), float(l[2]), 1.0)


# ---------------------------------------------------------------------------
# Mesh building
# ---------------------------------------------------------------------------

def object_from_bmesh(name, bm, kind):
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj["kind"] = kind
    return link(obj)


def _place(bm, loc=(0, 0, 0), rot=(0, 0, 0), scale=None):
    from mathutils import Euler
    m = Matrix.Translation(Vector(loc)) @ Euler(rot, "XYZ").to_matrix().to_4x4()
    if scale is not None:
        m = m @ Matrix.Diagonal((*scale, 1.0))
    bmesh.ops.transform(bm, matrix=m, verts=bm.verts)


def collision_box(name, size, loc=(0, 0, 0)):
    """A box the game collides with, named COL_Box_<name>: exported with the asset, never drawn."""
    hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
    verts = [(loc[0] + sx * hx, loc[1] + sy * hy, loc[2] + sz * hz) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    mesh = bpy.data.meshes.new("COL_Box_" + name)
    mesh.from_pydata(verts, [], faces)
    obj = bpy.data.objects.new(mesh.name, mesh)
    # out of the render, so the baked shading never sees it
    obj.hide_render = True
    bpy.context.collection.objects.link(obj)
    return obj


def collision_hull(name, points):
    """The convex hull of points (meters) as a shape the game collides with, named COL_Hull_<name>: exported with
    the asset, never drawn."""
    bm = ExportCommon.HullBm(points)
    mesh = bpy.data.meshes.new("COL_Hull_" + name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(mesh.name, mesh)
    obj.hide_render = True
    bpy.context.collection.objects.link(obj)
    return obj


def box(name, size, loc=(0, 0, 0), rot=(0, 0, 0), kind="paint", bevel=0.0, segments=2, taper=None, open_faces=()):
    """A box of `size` centered at `loc`; `taper` (sx, sy) narrows the top face.
    `open_faces` drops hidden sides, named like "+Z", so they take no texture space."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for f in list(bm.faces):
        n = f.normal
        for side in open_faces:
            axis = "XYZ".index(side[1])
            if n[axis] * (1 if side[0] == "+" else -1) > 0.9:
                bm.faces.remove(f)
                break
    if taper is not None:
        for v in bm.verts:
            if v.co.z > 0:
                v.co.x *= taper[0]
                v.co.y *= taper[1]
    for v in bm.verts:
        v.co.x *= size[0]
        v.co.y *= size[1]
        v.co.z *= size[2]
    _place(bm, loc, rot)
    obj = object_from_bmesh(name, bm, kind)
    if bevel > 0:
        add_bevel(obj, bevel, segments)
    return obj


def lathe(name, profile, segments=24, loc=(0, 0, 0), rot=(0, 0, 0), kind="paint", cap_start=False, cap_end=False, phase=0.0, smooth=True):
    """Spins a profile of (radius, height) points around Z. A radius of 0 closes to a point.
    It comes unwrapped: around the axis by the widest ring, along it by the profile's length."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        if r <= 1e-6:
            rings.append([bm.verts.new((0, 0, z))])
            continue
        ring = []
        for i in range(segments):
            a = 2 * math.pi * i / segments + phase
            ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z)))
        rings.append(ring)
    rmax = max(max(r for r, _ in profile), 1e-3)
    circ = 2 * math.pi * rmax
    vs = [0.0]
    for (r0, z0), (r1, z1) in zip(profile[:-1], profile[1:]):
        vs.append(vs[-1] + math.hypot(r1 - r0, z1 - z0))

    def U(seg):
        return seg / segments * circ

    faces = []
    for k, (a, b) in enumerate(zip(rings[:-1], rings[1:])):
        va, vb = vs[k], vs[k + 1]
        if len(a) == 1 and len(b) == 1:
            continue
        for i in range(segments):
            j = i + 1
            if len(a) == 1:
                f = bm.faces.new((a[0], b[i], b[j % segments]))
                faces.append((f, [(U(i + 0.5), va), (U(i), vb), (U(j), vb)]))
            elif len(b) == 1:
                f = bm.faces.new((a[i], b[0], a[j % segments]))
                faces.append((f, [(U(i), va), (U(i + 0.5), vb), (U(j), va)]))
            else:
                f = bm.faces.new((a[i], b[i], b[j % segments], a[j % segments]))
                faces.append((f, [(U(i), va), (U(i), vb), (U(j), vb), (U(j), va)]))
    for cap, ring in ((cap_start, rings[0]), (cap_end, rings[-1])):
        if cap and len(ring) > 2:
            verts = list(reversed(ring)) if ring is rings[0] else ring
            f = bm.faces.new(verts)
            faces.append((f, [(v.co.x, v.co.y) for v in verts]))
    _set_uvs(bm, faces)
    # profiles that close on themselves meet without a seam
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    _place(bm, loc, rot)
    obj = object_from_bmesh(name, bm, kind)
    obj["smooth"] = smooth
    obj["uv_done"] = True
    return obj


def _set_uvs(bm, faces):
    """Gives each face's corners their UVs, in the order the face was made."""
    layer = bm.loops.layers.uv.get("UVMap") or bm.loops.layers.uv.new("UVMap")
    for f, uvs in faces:
        for loop, uv in zip(f.loops, uvs):
            loop[layer].uv = uv


def cylinder(name, radius, depth, loc=(0, 0, 0), rot=(0, 0, 0), kind="paint", segments=16, bevel=0.0, radius_top=None):
    """A capped cylinder along its local Z, centered at `loc`."""
    rt = radius if radius_top is None else radius_top
    obj = lathe(name, [(radius, -depth / 2), (rt, depth / 2)], segments, loc, rot, kind, cap_start=True, cap_end=True)
    if bevel > 0:
        add_bevel(obj, bevel, 2, angle=50)
    return obj


def sphere(name, radius, loc=(0, 0, 0), kind="paint", segments=16, rings=8, scale=(1, 1, 1), rot=(0, 0, 0)):
    prof = []
    for i in range(rings + 1):
        t = math.pi * i / rings
        prof.append((radius * math.sin(t), -radius * math.cos(t)))
    obj = lathe(name, prof, segments, (0, 0, 0), (0, 0, 0), kind)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    _place(bm, loc, rot, scale)
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def prism(name, outline, depth, loc=(0, 0, 0), rot=(0, 0, 0), kind="paint", bevel=0.0, segments=2):
    """Extrudes a 2D outline (x, y points, counter-clockwise) along Z by `depth`, centered."""
    bm = bmesh.new()
    bottom = [bm.verts.new((x, y, -depth / 2)) for x, y in outline]
    top = [bm.verts.new((x, y, depth / 2)) for x, y in outline]
    n = len(outline)
    bm.faces.new(list(reversed(bottom)))
    bm.faces.new(top)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bottom[i], bottom[j], top[j], top[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    _place(bm, loc, rot)
    obj = object_from_bmesh(name, bm, kind)
    if bevel > 0:
        add_bevel(obj, bevel, segments)
    return obj


def fillet_path(points, radius, steps=4):
    """Rounds the corners of a polyline with arcs of `radius`."""
    pts = [Vector(p) for p in points]
    if len(pts) < 3 or radius <= 0:
        return pts
    out = [pts[0]]
    for i in range(1, len(pts) - 1):
        a, b, c = pts[i - 1], pts[i], pts[i + 1]
        d1 = (a - b).normalized()
        d2 = (c - b).normalized()
        ang = d1.angle(d2)
        if ang > math.pi - 1e-3:
            out.append(b)
            continue
        t = min(radius / math.tan(ang / 2), (a - b).length * 0.49, (c - b).length * 0.49)
        p1 = b + d1 * t
        p2 = b + d2 * t
        for s in range(steps + 1):
            u = s / steps
            q = (1 - u) ** 2 * p1 + 2 * (1 - u) * u * b + u ** 2 * p2
            out.append(q)
    out.append(pts[-1])
    return out


def sweep(name, points, radius, sides=8, kind="metal", caps=True, closed=False, fillet=0.0, fillet_steps=4):
    """A tube of `radius` along a path, with frames carried along so it does not twist."""
    pts = fillet_path(points, fillet, fillet_steps) if fillet > 0 else [Vector(p) for p in points]
    n = len(pts)
    tangents = []
    for i in range(n):
        if closed:
            t = (pts[(i + 1) % n] - pts[i - 1]).normalized()
        elif i == 0:
            t = (pts[1] - pts[0]).normalized()
        elif i == n - 1:
            t = (pts[-1] - pts[-2]).normalized()
        else:
            t = ((pts[i] - pts[i - 1]).normalized() + (pts[i + 1] - pts[i]).normalized()).normalized()
        tangents.append(t)
    ref = Vector((0, 0, 1)) if abs(tangents[0].z) < 0.9 else Vector((1, 0, 0))
    normal = tangents[0].cross(ref).normalized()
    bm = bmesh.new()
    rings = []
    for i in range(n):
        t = tangents[i]
        normal = (normal - t * normal.dot(t)).normalized()
        binormal = t.cross(normal)
        ring = []
        for s in range(sides):
            a = 2 * math.pi * s / sides
            off = normal * math.cos(a) * radius + binormal * math.sin(a) * radius
            ring.append(bm.verts.new(pts[i] + off))
        rings.append(ring)
    vs = [0.0]
    for i in range(1, n):
        vs.append(vs[-1] + (pts[i] - pts[i - 1]).length)
    if closed:
        vs.append(vs[-1] + (pts[0] - pts[-1]).length)
    circ = 2 * math.pi * radius
    pairs = [(rings[i], rings[i + 1], vs[i], vs[i + 1]) for i in range(n - 1)]
    if closed:
        pairs.append((rings[-1], rings[0], vs[n - 1], vs[n]))
    faces = []
    for a, b, va, vb in pairs:
        for s in range(sides):
            u0, u1 = s / sides * circ, (s + 1) / sides * circ
            f = bm.faces.new((a[s], a[(s + 1) % sides], b[(s + 1) % sides], b[s]))
            faces.append((f, [(u0, va), (u1, va), (u1, vb), (u0, vb)]))
    if caps and not closed:
        cap_uv = [(math.cos(2 * math.pi * s / sides) * radius, math.sin(2 * math.pi * s / sides) * radius) for s in range(sides)]
        f = bm.faces.new(list(reversed(rings[0])))
        faces.append((f, list(reversed(cap_uv))))
        f = bm.faces.new(rings[-1])
        faces.append((f, cap_uv))
    _set_uvs(bm, faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = object_from_bmesh(name, bm, kind)
    obj["smooth"] = True
    obj["uv_done"] = True
    return obj


def frame_between(a, b, up=(0, 0, 1)):
    """A matrix whose Z runs from a toward b, with Y as close to `up` as it can be, and the length."""
    a, b = Vector(a), Vector(b)
    z = (b - a).normalized()
    x = Vector(up).cross(z)
    if x.length < 1e-6:
        x = Vector((1, 0, 0)).cross(z)
        if x.length < 1e-6:
            x = Vector((0, 1, 0)).cross(z)
    x.normalize()
    y = z.cross(x)
    m = Matrix.Identity(4)
    m.col[0] = (*x, 0)
    m.col[1] = (*y, 0)
    m.col[2] = (*z, 0)
    m.col[3] = (*a, 1)
    return m, (b - a).length


def beam(name, a, b, w, h, kind="paint", bevel=0.0, segments=1, up=(0, 0, 1), taper=None):
    """A box from a to b, `w` wide and `h` high across it."""
    m, L = frame_between(a, b, up)
    obj = box(name, (w, h, L), (0, 0, L / 2), kind=kind, taper=taper)
    obj.data.transform(m)
    if bevel > 0:
        add_bevel(obj, bevel, segments)
    return obj


def lathe_between(name, profile, a, b, segments=12, kind="metal", up=(0, 0, 1), **kw):
    """A lathe whose profile heights are fractions (0..1) of the way from a to b."""
    m, L = frame_between(a, b, up)
    obj = lathe(name, [(r, t * L) for r, t in profile], segments, kind=kind, **kw)
    obj.data.transform(m)
    return obj


def dish(name, center, axis, radius, depth, segments=24, kind="paint", thickness=0.02):
    """A parabolic dish with a rim, its hollow facing along `axis`."""
    prof = []
    n = 5
    for i in range(n + 1):
        r = radius * i / n
        prof.append((r, depth * (r / radius) ** 2))
    prof.append((radius * 1.03, depth + thickness * 0.6))
    for i in range(n, -1, -1):
        r = radius * i / n * 0.96
        prof.append((r, depth * (r / radius) ** 2 * 0.9 - thickness))
    obj = lathe(name, prof, segments, kind=kind)
    m, _ = frame_between(center, Vector(center) + Vector(axis))
    obj.data.transform(m)
    return obj


def crinkle_panel(name, corners, nu, nv, amplitude, kind="foil", seed=0, offset=0.0):
    """A grid over a flat quad (four corners, counter-clockwise seen from outside) whose
    inner points are pushed in and out at random, shaded flat so foil catches the light in facets."""
    rng = np.random.default_rng(seed)
    a, b, c, d = [Vector(x) for x in corners]
    normal = (b - a).cross(d - a).normalized()
    bm = bmesh.new()
    grid = []
    for j in range(nv + 1):
        row = []
        for i in range(nu + 1):
            u, v = i / nu, j / nv
            p = a.lerp(b, u).lerp(d.lerp(c, u), v)
            inner = 0 < i < nu and 0 < j < nv
            amp = amplitude if inner else amplitude * 0.25
            jitter = (rng.random() * 0.8 + 0.2) * amp
            p = p + normal * (offset + jitter)
            if inner:
                du = (b - a) / nu * (rng.random() - 0.5) * 0.35
                dv = (d - a) / nv * (rng.random() - 0.5) * 0.35
                p = p + du + dv
            row.append(bm.verts.new(p))
        grid.append(row)
    wu, wv = (b - a).length, (d - a).length
    faces = []
    for j in range(nv):
        for i in range(nu):
            q = (grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i])
            uv = [(i * wu / nu, j * wv / nv), ((i + 1) * wu / nu, j * wv / nv), ((i + 1) * wu / nu, (j + 1) * wv / nv), (i * wu / nu, (j + 1) * wv / nv)]
            # split each cell along a random diagonal for more facets
            if rng.random() > 0.5:
                faces.append((bm.faces.new((q[0], q[1], q[2])), [uv[0], uv[1], uv[2]]))
                faces.append((bm.faces.new((q[0], q[2], q[3])), [uv[0], uv[2], uv[3]]))
            else:
                faces.append((bm.faces.new((q[0], q[1], q[3])), [uv[0], uv[1], uv[3]]))
                faces.append((bm.faces.new((q[1], q[2], q[3])), [uv[1], uv[2], uv[3]]))
    _set_uvs(bm, faces)
    obj = object_from_bmesh(name, bm, kind)
    obj["flat"] = True
    obj["uv_done"] = True
    return obj


def add_bevel(obj, width, segments=2, angle=35, harden=True, profile=0.5):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(angle)
    mod.harden_normals = harden
    mod.profile = profile
    mod.use_clamp_overlap = True
    mod.miter_outer = "MITER_ARC"
    return mod


def mirror_copy(obj, axis=0, name=None):
    """A mirrored copy across the plane through the origin, as its own object."""
    new = obj.copy()
    new.data = obj.data.copy()
    new.name = name or (obj.name + "_M")
    link(new)
    apply_all(new)
    s = [1, 1, 1]
    s[axis] = -1
    bm = bmesh.new()
    bm.from_mesh(new.data)
    bmesh.ops.scale(bm, vec=s, verts=bm.verts)
    bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.to_mesh(new.data)
    bm.free()
    for k in obj.keys():
        new[k] = obj[k]
    return new


def duplicate(obj, name, loc=None, rot=None, scale=None):
    """A copy with its own mesh, moved in world space."""
    new = obj.copy()
    new.data = obj.data.copy()
    new.name = name
    link(new)
    apply_all(new)
    from mathutils import Euler
    m = Matrix.Identity(4)
    if scale is not None:
        m = Matrix.Diagonal((*scale, 1.0))
    if rot is not None:
        m = Euler(rot, "XYZ").to_matrix().to_4x4() @ m
    if loc is not None:
        m = Matrix.Translation(Vector(loc)) @ m
    new.data.transform(m)
    if scale is not None and (scale[0] * scale[1] * scale[2]) < 0:
        bm = bmesh.new()
        bm.from_mesh(new.data)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(new.data)
        bm.free()
    for k in obj.keys():
        new[k] = obj[k]
    return new


def transform(obj, loc=(0, 0, 0), rot=(0, 0, 0), scale=None):
    """Moves the mesh itself (the object stays at the origin)."""
    from mathutils import Euler
    m = Matrix.Identity(4)
    if scale is not None:
        m = Matrix.Diagonal((*scale, 1.0))
    m = Matrix.Translation(Vector(loc)) @ Euler(rot, "XYZ").to_matrix().to_4x4() @ m
    apply_all(obj)
    obj.data.transform(m)
    return obj


def apply_all(obj):
    """Applies modifiers and the object transform into the mesh."""
    bpy.context.view_layer.objects.active = obj
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    for mod in list(obj.modifiers):
        try:
            bpy.ops.object.modifier_apply(modifier=mod.name)
        except RuntimeError:
            obj.modifiers.remove(mod)
    if obj.matrix_world != Matrix.Identity(4):
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.select_set(False)
    return obj


def join(objs, name):
    """Joins parts of the same kind into one object."""
    for o in objs:
        apply_all(o)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    obj.data.name = name
    obj.select_set(False)
    return obj


def shade(obj, angle=32):
    """Smooth shading split at sharp angles, with normals weighted by face area so flat faces stay flat."""
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    if obj.get("flat", False):
        bpy.ops.object.shade_flat()
        obj.select_set(False)
        return
    if obj.get("smooth", False):
        bpy.ops.object.shade_smooth()
        angle = max(angle, 60)
    angle = obj.get("shade_angle", angle)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle), keep_sharp_edges=True)
    has_custom = obj.data.has_custom_normals
    if not has_custom:
        mod = obj.modifiers.new("Weighted", "WEIGHTED_NORMAL")
        mod.keep_sharp = True
        mod.weight = 50
        bpy.ops.object.modifier_apply(modifier=mod.name)
    obj.select_set(False)


# ---------------------------------------------------------------------------
# Images: a stencil font of our own, decal images, saving
# ---------------------------------------------------------------------------

# Our stencil font: each glyph is a set of strokes on a 4 by 6 grid
_O = [(1, 0), (0, 1), (0, 5), (1, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1, 0)]
_P = [(0, 0), (0, 6), (3, 6), (4, 5), (4, 3.8), (3, 2.8), (0, 2.8)]
STROKES = {
    "A": [[(0, 0), (0, 4), (1.2, 6), (2.8, 6), (4, 4), (4, 0)], [(0, 2.6), (4, 2.6)]],
    "B": [[(0, 0), (0, 6), (3, 6), (4, 5), (4, 4.1), (3, 3.2), (0, 3.2)], [(3, 3.2), (4, 2.3), (4, 1), (3, 0), (0, 0)]],
    "C": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3, 0), (4, 1)]],
    "D": [[(0, 0), (0, 6), (2.6, 6), (4, 4.6), (4, 1.4), (2.6, 0), (0, 0)]],
    "E": [[(4, 6), (0, 6), (0, 0), (4, 0)], [(0, 3.1), (3, 3.1)]],
    "F": [[(4, 6), (0, 6), (0, 0)], [(0, 3.1), (3, 3.1)]],
    "G": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2.8), (2.2, 2.8)]],
    "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3.1), (4, 3.1)]],
    "I": [[(1, 0), (3, 0)], [(2, 0), (2, 6)], [(1, 6), (3, 6)]],
    "J": [[(1.5, 6), (4, 6), (4, 1), (3, 0), (1, 0), (0, 1), (0, 1.6)]],
    "K": [[(0, 0), (0, 6)], [(4, 6), (0.3, 2.6)], [(1.6, 3.6), (4, 0)]],
    "L": [[(0, 6), (0, 0), (4, 0)]],
    "M": [[(0, 0), (0, 6), (2, 3), (4, 6), (4, 0)]],
    "N": [[(0, 0), (0, 6), (4, 0), (4, 6)]],
    "O": [_O],
    "P": [_P],
    "Q": [_O, [(2.4, 1.6), (4.2, -0.2)]],
    "R": [_P, [(2, 2.8), (4, 0)]],
    "S": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 4.1), (1, 3.1), (3, 3.1), (4, 2.1), (4, 1), (3, 0), (1, 0), (0, 1)]],
    "T": [[(0, 6), (4, 6)], [(2, 6), (2, 0)]],
    "U": [[(0, 6), (0, 1), (1, 0), (3, 0), (4, 1), (4, 6)]],
    "V": [[(0, 6), (2, 0), (4, 6)]],
    "W": [[(0, 6), (0.9, 0), (2, 4), (3.1, 0), (4, 6)]],
    "X": [[(0, 6), (4, 0)], [(4, 6), (0, 0)]],
    "Y": [[(0, 6), (2, 3), (4, 6)], [(2, 3), (2, 0)]],
    "Z": [[(0, 6), (4, 6), (0, 0), (4, 0)]],
    "0": [_O, [(1.2, 1.4), (2.8, 4.6)]],
    "1": [[(0.8, 4.8), (2.2, 6), (2.2, 0)], [(0.8, 0), (3.6, 0)]],
    "2": [[(0, 5), (1, 6), (3, 6), (4, 5), (4, 3.8), (0, 0), (4, 0)]],
    "3": [[(0, 5), (1, 6), (3, 6), (4, 5), (4, 4), (3, 3.1), (1.4, 3.1)], [(3, 3.1), (4, 2.2), (4, 1), (3, 0), (1, 0), (0, 1)]],
    "4": [[(3, 0), (3, 6), (0, 1.8), (4.2, 1.8)]],
    "5": [[(4, 6), (0, 6), (0, 3.4), (3, 3.4), (4, 2.4), (4, 1), (3, 0), (1, 0), (0, 1)]],
    "6": [[(3.6, 6), (2, 6), (0, 4), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2.4), (3, 3.4), (1, 3.4), (0, 2.6)]],
    "7": [[(0, 6), (4, 6), (1.4, 0)]],
    "8": [[(1, 3.1), (0, 4), (0, 5), (1, 6), (3, 6), (4, 5), (4, 4), (3, 3.1), (1, 3.1), (0, 2.2), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2.2), (3, 3.1)]],
    "9": [[(0.4, 0), (2, 0), (4, 2), (4, 5), (3, 6), (1, 6), (0, 5), (0, 3.6), (1, 2.6), (3, 2.6), (4, 3.4)]],
    "-": [[(0.8, 3), (3.2, 3)]],
    ".": [[(1.9, 0.2), (2.1, 0.2)]],
    "/": [[(0, 0), (4, 6)]],
    ":": [[(2, 1.2), (2, 1.3)], [(2, 4.2), (2, 4.3)]],
    "+": [[(0.6, 3), (3.4, 3)], [(2, 1.6), (2, 4.4)]],
    " ": [],
}


def _blur(a, r):
    """A small box blur, done twice, to round pixel corners."""
    if r <= 0:
        return a
    k = 2 * r + 1
    for _ in range(2):
        p = np.pad(a, ((r, r), (0, 0)), mode="edge")
        c = np.cumsum(p, axis=0)
        c = np.vstack([np.zeros((1, a.shape[1])), c])
        a = (c[k:] - c[:-k]) / k
        p = np.pad(a, ((0, 0), (r, r)), mode="edge")
        c = np.cumsum(p, axis=1)
        c = np.hstack([np.zeros((a.shape[0], 1)), c])
        a = (c[:, k:] - c[:, :-k]) / k
    return a


def text_mask(lines, cell=6, spacing=1.7, line_gap=2.4, weight=1):
    """Coverage (0..1, rows top-down) of lines of text in our stencil font.
    `cell` is pixels per grid unit (a capital is 6 units tall)."""
    width = 0.95 if weight <= 1 else 1.4
    pad = 1.5
    advances = [len(l) * (4 + spacing) - spacing for l in lines]
    wu = max(advances) + 2 * pad
    hu = len(lines) * 6 + (len(lines) - 1) * line_gap + 2 * pad
    W, H = int(math.ceil(wu * cell)), int(math.ceil(hu * cell))
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float64)
    ux = (xx + 0.5) / cell
    uy = hu - (yy + 0.5) / cell
    dist = np.full((H, W), 1e9)
    for li, line in enumerate(lines):
        x0 = pad + (max(advances) - advances[li]) / 2
        y0 = hu - pad - 6 - li * (6 + line_gap)
        for ci, ch in enumerate(line.upper()):
            ox = x0 + ci * (4 + spacing)
            for stroke in STROKES.get(ch, []):
                for (ax, ay), (bx, by) in zip(stroke[:-1], stroke[1:]):
                    ax, ay, bx, by = ax + ox, ay + y0, bx + ox, by + y0
                    lo_x, hi_x = min(ax, bx) - width, max(ax, bx) + width
                    lo_y, hi_y = min(ay, by) - width, max(ay, by) + width
                    c0 = max(0, int(lo_x * cell) - 2)
                    c1 = min(W, int(hi_x * cell) + 3)
                    r0 = max(0, int((hu - hi_y) * cell) - 2)
                    r1 = min(H, int((hu - lo_y) * cell) + 3)
                    if c0 >= c1 or r0 >= r1:
                        continue
                    px = ux[r0:r1, c0:c1]
                    py = uy[r0:r1, c0:c1]
                    dx, dy = bx - ax, by - ay
                    ll = dx * dx + dy * dy
                    t = np.clip(((px - ax) * dx + (py - ay) * dy) / ll, 0, 1) if ll > 0 else 0.0
                    d = np.hypot(px - (ax + t * dx), py - (ay + t * dy))
                    dist[r0:r1, c0:c1] = np.minimum(dist[r0:r1, c0:c1], d)
    edge = (width / 2 - dist) * cell
    return np.clip(edge + 0.5, 0, 1)


def rgba_from_mask(mask, rgb, alpha=1.0):
    h, w = mask.shape
    img = np.zeros((h, w, 4))
    img[..., 0] = rgb[0]
    img[..., 1] = rgb[1]
    img[..., 2] = rgb[2]
    img[..., 3] = mask * alpha
    return img


def text_image(lines, rgb, cell=8, **kw):
    return rgba_from_mask(text_mask(lines, cell=cell, **kw), rgb)


def stripes_image(w, h, rgb_a, rgb_b, period=0.25, angle=45, border=0.0):
    """Diagonal hazard stripes; returns a fully opaque RGBA image."""
    y, x = np.mgrid[0:h, 0:w] / float(max(w, h))
    a = math.radians(angle)
    t = (x * math.cos(a) + y * math.sin(a)) / period
    s = (np.sin(t * 2 * math.pi) > 0).astype(float)
    s = _blur(s, 1)
    img = np.zeros((h, w, 4))
    for i in range(3):
        img[..., i] = rgb_a[i] * s + rgb_b[i] * (1 - s)
    img[..., 3] = 1.0
    return img


def emblem_image(size, rgb, ring=True):
    """Our crescent emblem: a crescent inside a ring."""
    y, x = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r = np.sqrt(x * x + y * y)
    m = np.zeros((size, size))
    if ring:
        m = np.maximum(m, ((r < 0.98) & (r > 0.86)).astype(float))
    c1 = np.sqrt((x + 0.08) ** 2 + y ** 2) < 0.62
    c2 = np.sqrt((x - 0.18) ** 2 + (y + 0.12) ** 2) < 0.52
    m = np.maximum(m, (c1 & ~c2).astype(float))
    m = _blur(m, max(1, size // 128))
    return rgba_from_mask(np.clip((m - 0.5) * 3 + 0.5, 0, 1), rgb)


def panel_image(w, h, line=0.03, rivets=0, rivet_r=0.012, dark=(0.1, 0.1, 0.1), strength=0.55):
    """A panel seam outline with optional rivet rows, as a dark overlay."""
    y, x = (np.mgrid[0:h, 0:w] + 0.5)
    u = x / w
    v = y / h
    asp = w / float(h)
    d = np.minimum(np.minimum(u, 1 - u) * asp, np.minimum(v, 1 - v))
    m = (d < line).astype(float) * (d > line * 0.15)
    if rivets > 0:
        inset = line * 2.6
        for i in range(rivets):
            t = (i + 0.5) / rivets
            for cx, cy in ((t, inset), (t, 1 - inset)):
                m = np.maximum(m, (((u - cx) * asp) ** 2 + (v - cy) ** 2 < rivet_r ** 2).astype(float) * 0.8)
            for cx, cy in ((inset / asp, t), (1 - inset / asp, t)):
                m = np.maximum(m, (((u - cx) * asp) ** 2 + (v - cy) ** 2 < rivet_r ** 2).astype(float) * 0.8)
    m = _blur(m, 1)
    return rgba_from_mask(m, dark, strength)


def compose(*layers):
    """Stacks RGBA images of the same size, later ones on top."""
    out = np.zeros_like(layers[0])
    for l in layers:
        a = l[..., 3:4]
        out[..., :3] = out[..., :3] * (1 - a) + l[..., :3] * a
        out[..., 3:4] = out[..., 3:4] + a * (1 - out[..., 3:4])
    return out


def pad_to(img, w, h):
    """Centers an image on a transparent canvas of w by h."""
    ih, iw = img.shape[:2]
    out = np.zeros((h, w, 4))
    y0 = max(0, (h - ih) // 2)
    x0 = max(0, (w - iw) // 2)
    out[y0:y0 + min(ih, h), x0:x0 + min(iw, w)] = img[:min(ih, h), :min(iw, w)]
    return out


def to_blender_image(name, img):
    """An RGBA array (rows top-down, sRGB values) as a packed Blender image."""
    h, w = img.shape[:2]
    im = bpy.data.images.new(name, w, h, alpha=True)
    im.pixels.foreach_set(np.ascontiguousarray(img[::-1].reshape(-1)).astype(np.float32))
    path = os.path.join(SCRATCH, name + ".png")
    im.filepath_raw = path
    im.file_format = "PNG"
    im.save()
    im.pack()
    return im


# ---------------------------------------------------------------------------
# Decals: images projected onto the asset during the bake
# ---------------------------------------------------------------------------

class Decal:
    def __init__(self, image, matrix, axis, kinds, depth):
        self.image = image
        self.matrix = matrix
        self.axis = axis
        self.kinds = kinds
        self.depth = depth


DECALS = []


def decal(image, center, normal, up, width, height=None, kinds=("paint",), depth=0.08, name="Decal"):
    """Projects `image` onto surfaces facing `normal` around `center`, `width` meters wide.
    `up` is the direction of the image's top edge."""
    if height is None:
        h, w = image.size[1], image.size[0]
        height = width * h / float(w)
    n = Vector(normal).normalized()
    u = Vector(up)
    u = (u - n * u.dot(n)).normalized()
    r = u.cross(n)
    m = Matrix.Identity(4)
    m.col[0] = (*(r * width), 0)
    m.col[1] = (*(u * height), 0)
    m.col[2] = (*(n * depth), 0)
    m.col[3] = (*Vector(center), 1)
    empty = bpy.data.objects.new(name, None)
    empty.matrix_world = m
    empty.empty_display_type = "CUBE"
    empty.empty_display_size = 0.5
    link(empty)
    d = Decal(image, m, n, set(kinds), depth)
    d.empty = empty
    DECALS.append(d)
    return d


# ---------------------------------------------------------------------------
# Material kinds and the bake
# ---------------------------------------------------------------------------

DUST = (0.42, 0.40, 0.37)


def kind(color, metallic=0.0, roughness=0.5, vary=0.06, vary_scale=4.0, wear=0.0, wear_color=(0.62, 0.62, 0.6),
         dust=0.35, dust_low=0.25, ao=0.85, ao_distance=0.25, edge_dark=0.0, pattern=None, pattern_args=None,
         emission=None, grime=0.15, label=None, dust_all=0.0):
    d = dict(color=color, metallic=metallic, roughness=roughness, vary=vary, vary_scale=vary_scale, wear=wear,
                wear_color=wear_color, dust=dust, dust_low=dust_low, ao=ao, ao_distance=ao_distance, edge_dark=edge_dark,
                pattern=pattern, pattern_args=pattern_args or {}, emission=emission, grime=grime, dust_all=dust_all)
    if label:
        d["label"] = label
    return d


class Graph:
    """Small helper to wire shader nodes."""

    def __init__(self, mat):
        mat.use_nodes = True
        self.nt = mat.node_tree
        self.nt.nodes.clear()
        self.x = 0

    def node(self, typ, **props):
        n = self.nt.nodes.new(typ)
        n.location = (self.x, 0)
        self.x += 40
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def link(self, out, inp):
        self.nt.links.new(out, inp)

    def value(self, v):
        n = self.node("ShaderNodeValue")
        n.outputs[0].default_value = v
        return n.outputs[0]

    def rgb(self, c):
        n = self.node("ShaderNodeRGB")
        n.outputs[0].default_value = lin(c)
        return n.outputs[0]

    def math(self, op, a, b=None, clamp=False):
        n = self.node("ShaderNodeMath", operation=op)
        n.use_clamp = clamp
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                self.link(v, n.inputs[i])
        return n.outputs[0]

    def maprange(self, v, a, b, c=0.0, d=1.0, clamp=True):
        n = self.node("ShaderNodeMapRange")
        n.clamp = clamp
        self.link(v, n.inputs["Value"])
        n.inputs["From Min"].default_value = a
        n.inputs["From Max"].default_value = b
        n.inputs["To Min"].default_value = c
        n.inputs["To Max"].default_value = d
        return n.outputs["Result"]

    def mix(self, fac, a, b, blend="MIX"):
        n = self.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        n.clamp_factor = True
        ins = {s.identifier: s for s in n.inputs}
        if isinstance(fac, (int, float)):
            ins["Factor_Float"].default_value = fac
        else:
            self.link(fac, ins["Factor_Float"])
        for key, v in (("A_Color", a), ("B_Color", b)):
            if isinstance(v, tuple):
                ins[key].default_value = lin(v)
            else:
                self.link(v, ins[key])
        outs = {s.identifier: s for s in n.outputs}
        return outs["Result_Color"]

    def noise(self, vec, scale, detail=4.0, rough=0.55, distortion=0.0, out="Fac", dims="3D"):
        n = self.node("ShaderNodeTexNoise", noise_dimensions=dims)
        self.link(vec, n.inputs["Vector"])
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = distortion
        return n.outputs[out]

    def voronoi(self, vec, scale, feature="F1", out="Distance", rand=1.0):
        n = self.node("ShaderNodeTexVoronoi", feature=feature)
        self.link(vec, n.inputs["Vector"])
        n.inputs["Scale"].default_value = scale
        n.inputs["Randomness"].default_value = rand
        return n.outputs[out]


def _bake_material(mat, spec, atlas, seed, channel="color"):
    """Replaces the material's nodes with a bake into `atlas`: channel 'color' bakes the base color,
    'data' the roughness (green) and metalness (blue), 'normal' the crinkles, weave, cell lines and
    chips as a tangent-space normal map."""
    g = Graph(mat)
    tex = g.node("ShaderNodeTexCoord")
    geo = g.node("ShaderNodeNewGeometry")
    obj_co = tex.outputs["Object"]
    pos = geo.outputs["Position"]
    nrm = geo.outputs["Normal"]
    seedvec = g.node("ShaderNodeVectorMath", operation="ADD")
    g.link(pos, seedvec.inputs[0])
    seedvec.inputs[1].default_value = (seed * 7.31, seed * 3.17, seed * 1.93)
    p = seedvec.outputs[0]

    base = g.rgb(spec["color"])
    color = base
    # What the data and normal channels need from the color's masks: a height and the masks
    height = None
    rough = spec["roughness"]
    metal = spec["metallic"]

    def lerp(f, a, b):
        return g.math("ADD", a, g.math("MULTIPLY", f, g.math("SUBTRACT", b, a)))

    def add_height(h):
        return h if height is None else g.math("ADD", height, h)

    # large and small tone variation, as paint and anodizing never are even
    if spec["vary"] > 0:
        n1 = g.noise(p, spec["vary_scale"], 3.0, 0.5)
        n2 = g.noise(p, spec["vary_scale"] * 6.0, 2.0, 0.6)
        v = g.math("ADD", g.math("MULTIPLY", n1, 0.7), g.math("MULTIPLY", n2, 0.3))
        f = g.maprange(v, 0.3, 0.7, 1.0 - spec["vary"], 1.0 + spec["vary"], clamp=False)
        color = g.mix(1.0, color, _gray(g, f), "MULTIPLY")

    pat = spec["pattern"]
    pa = spec["pattern_args"]
    if pat == "foil":
        # crinkled foil: long wrinkles of light and shade, small facets, bright crests
        sc = pa.get("scale", 9.0)
        mp = g.node("ShaderNodeMapping")
        g.link(p, mp.inputs["Vector"])
        mp.inputs["Scale"].default_value = (1.0, 1.0, pa.get("stretch", 0.35))
        wp = mp.outputs[0]
        wr = g.noise(wp, sc, 6.0, 0.62, distortion=1.2)
        tone = g.maprange(wr, 0.32, 0.68, 1.0 - pa.get("facet", 0.35), 1.0 + pa.get("facet", 0.35) * 0.7)
        cell = g.voronoi(p, sc * 2.2, out="Color")
        sep = g.node("ShaderNodeSeparateColor")
        g.link(cell, sep.inputs[0])
        fac = g.maprange(sep.outputs[0], 0.0, 1.0, 0.88, 1.1)
        tone = g.math("MULTIPLY", tone, fac)
        color = g.mix(1.0, color, _gray(g, tone), "MULTIPLY")
        crest = g.noise(wp, sc * 1.7, 3.0, 0.5, distortion=0.8)
        ridge = g.math("SUBTRACT", 1.0, g.math("MULTIPLY", g.math("ABSOLUTE", g.math("SUBTRACT", crest, 0.5)), 2.0))
        ridge = g.maprange(ridge, 0.86, 0.98, 0.0, 0.55)
        color = g.mix(ridge, color, pa.get("tint", (0.95, 0.95, 0.95)))
        height = add_height(g.math("ADD", g.math("MULTIPLY", wr, 1.2), g.math("MULTIPLY", crest, 0.5)))
        rough = g.math("SUBTRACT", rough, g.math("MULTIPLY", ridge, 0.2))
    elif pat == "solar":
        # solar cells: a grid of dark cells with silver gaps and bus lines
        cs = pa.get("cell", 0.12)
        sepp = g.node("ShaderNodeSeparateXYZ")
        g.link(obj_co, sepp.inputs[0])
        ax = pa.get("axes", ("X", "Y"))
        lines = []
        for a in ax:
            fr = g.math("FRACT", g.math("DIVIDE", sepp.outputs[a], cs))
            gap = g.math("SUBTRACT", 1.0, g.math("MULTIPLY", g.math("ABSOLUTE", g.math("SUBTRACT", fr, 0.5)), 2.0))
            lines.append(g.maprange(gap, 0.0, 0.06, 1.0, 0.0))
        grid = g.math("MAXIMUM", lines[0], lines[1])
        bus = g.math("FRACT", g.math("DIVIDE", sepp.outputs[ax[0]], cs / 4.0))
        busm = g.maprange(g.math("ABSOLUTE", g.math("SUBTRACT", bus, 0.5)), 0.0, 0.04, 0.6, 0.0)
        color = g.mix(g.math("MAXIMUM", grid, busm), color, pa.get("line", (0.55, 0.57, 0.6)))
        height = add_height(g.math("MULTIPLY", grid, -0.4))
    elif pat == "weave":
        # woven wire mesh: dark gaps between strands
        sc = pa.get("scale", 60.0)
        w = g.node("ShaderNodeTexWave", wave_type="BANDS", bands_direction="DIAGONAL")
        g.link(obj_co, w.inputs["Vector"])
        w.inputs["Scale"].default_value = sc
        w2 = g.node("ShaderNodeTexWave", wave_type="BANDS")
        w2.bands_direction = "DIAGONAL"
        mapn = g.node("ShaderNodeMapping")
        g.link(obj_co, mapn.inputs["Vector"])
        mapn.inputs["Rotation"].default_value = (0, 0, math.radians(90))
        g.link(mapn.outputs[0], w2.inputs["Vector"])
        w2.inputs["Scale"].default_value = sc
        m = g.math("MULTIPLY", w.outputs["Fac"], w2.outputs["Fac"])
        holes = g.maprange(m, 0.0, 0.25, 1.0, 0.0)
        color = g.mix(g.math("MULTIPLY", holes, pa.get("depth", 0.85)), color, pa.get("gap", (0.03, 0.03, 0.03)))
        height = add_height(g.math("MULTIPLY", holes, -0.5))

    # decals
    for i, d in enumerate(DECALS):
        if spec["_name"] not in d.kinds:
            continue
        tc = g.node("ShaderNodeTexCoord")
        tc.object = d.empty
        mp = g.node("ShaderNodeMapping")
        g.link(tc.outputs["Object"], mp.inputs["Vector"])
        mp.inputs["Location"].default_value = (0.5, 0.5, 0.0)
        im = g.node("ShaderNodeTexImage", image=d.image, extension="CLIP", interpolation="Cubic")
        g.link(mp.outputs[0], im.inputs["Vector"])
        sep = g.node("ShaderNodeSeparateXYZ")
        g.link(tc.outputs["Object"], sep.inputs[0])
        depth_ok = g.math("LESS_THAN", g.math("ABSOLUTE", sep.outputs["Z"]), 0.5)
        dp = g.node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        g.link(nrm, dp.inputs[0])
        dp.inputs[1].default_value = tuple(d.axis)
        face_ok = g.maprange(dp.outputs["Value"], 0.35, 0.6)
        a = g.math("MULTIPLY", g.math("MULTIPLY", im.outputs["Alpha"], depth_ok), face_ok)
        # stencils wear off a little
        chip = g.maprange(g.noise(p, 38.0, 3.0, 0.6), 0.62, 0.7, 1.0, 0.15)
        a = g.math("MULTIPLY", a, chip)
        color = g.mix(a, color, im.outputs["Color"])

    # ambient occlusion and grime in corners
    if spec["ao"] > 0:
        ao = g.node("ShaderNodeAmbientOcclusion", samples=12)
        ao.inputs["Distance"].default_value = spec["ao_distance"]
        aof = g.maprange(ao.outputs["AO"], 0.0, 1.0, 1.0 - spec["ao"], 1.0)
        aof = g.math("POWER", aof, 1.3)
        color = g.mix(1.0, color, _gray(g, aof), "MULTIPLY")
        if spec["grime"] > 0:
            gm = g.math("MULTIPLY", g.maprange(ao.outputs["AO"], 0.35, 0.85, 1.0, 0.0),
                        g.maprange(g.noise(p, 6.0, 4.0, 0.6), 0.35, 0.65, 0.3, 1.0))
            color = g.mix(g.math("MULTIPLY", gm, spec["grime"]), color, (0.12, 0.11, 0.10))
            rough = lerp(g.math("MULTIPLY", gm, spec["grime"]), rough, 0.85)

    # convex edges: chipped paint showing metal, or darker rubbed edges
    if spec["wear"] > 0 or spec["edge_dark"] > 0:
        ai = g.node("ShaderNodeAmbientOcclusion", samples=12, inside=True)
        ai.inputs["Distance"].default_value = 0.025
        edge = g.maprange(ai.outputs["AO"], 0.55, 0.95, 1.0, 0.0)
        if spec["wear"] > 0:
            nz = g.noise(p, 22.0, 6.0, 0.7)
            cut = g.maprange(nz, 0.25, 0.75, 0.0, 1.0)
            wm = g.maprange(g.math("SUBTRACT", g.math("MULTIPLY", edge, 1.2), g.math("MULTIPLY", cut, 1.0 - spec["wear"] * 0.6)), 0.0, 0.08)
            color = g.mix(wm, color, spec["wear_color"])
            bare = sum(spec["wear_color"]) / 3.0 > 0.4
            rough = lerp(wm, rough, 0.38 if bare else 0.7)
            if bare:
                metal = lerp(wm, metal, 1.0)
            height = add_height(g.math("MULTIPLY", wm, -0.3))
        if spec["edge_dark"] > 0:
            color = g.mix(g.math("MULTIPLY", edge, spec["edge_dark"]), color, (0.05, 0.05, 0.05))

    # regolith dust: on faces that look up, and kicked up low on the sides
    if spec["dust"] > 0 or spec["dust_low"] > 0 or spec.get("dust_all", 0) > 0:
        sn = g.node("ShaderNodeSeparateXYZ")
        g.link(nrm, sn.inputs[0])
        sp = g.node("ShaderNodeSeparateXYZ")
        g.link(pos, sp.inputs[0])
        dn = g.noise(p, 3.5, 5.0, 0.62)
        up = g.math("MULTIPLY", g.maprange(sn.outputs["Z"], 0.35, 0.95), g.maprange(dn, 0.4, 0.75, 0.15, 1.0))
        low = g.math("MULTIPLY", g.maprange(sp.outputs["Z"], 0.9, 0.0), g.maprange(dn, 0.3, 0.7, 0.2, 1.0))
        dm = g.math("ADD", g.math("MULTIPLY", up, spec["dust"]), g.math("MULTIPLY", low, spec["dust_low"]))
        if spec.get("dust_all", 0) > 0:
            # parts that turn get dust all around instead of on top
            dm = g.math("ADD", dm, g.math("MULTIPLY", g.maprange(dn, 0.3, 0.7, 0.25, 1.0), spec["dust_all"]))
        color = g.mix(g.math("MINIMUM", dm, 0.85), color, DUST)
        rough = lerp(g.math("MINIMUM", dm, 0.85), rough, 0.95)
        metal = lerp(g.math("MINIMUM", dm, 0.85), metal, 0.0)

    out = g.node("ShaderNodeOutputMaterial")
    if channel == "normal":
        # A shader with the bumped normal: the normal bake reads it
        bsdf = g.node("ShaderNodeBsdfDiffuse")
        g.link(bsdf.outputs[0], out.inputs["Surface"])
        if height is not None:
            bump = g.node("ShaderNodeBump")
            bump.inputs["Strength"].default_value = 0.6
            bump.inputs["Distance"].default_value = 0.003
            g.link(height, bump.inputs["Height"])
            g.link(bump.outputs["Normal"], bsdf.inputs["Normal"])
    else:
        if channel == "data":
            color = g.node("ShaderNodeCombineColor")
            for i, v in enumerate((0.0, rough, metal)):
                if isinstance(v, (int, float)):
                    color.inputs[i].default_value = v
                else:
                    g.link(v, color.inputs[i])
            color = color.outputs[0]
        em = g.node("ShaderNodeEmission")
        g.link(color, em.inputs["Color"])
        g.link(em.outputs[0], out.inputs["Surface"])
    target = g.node("ShaderNodeTexImage", image=atlas)
    g.nt.nodes.active = target
    target.select = True


def _gray(g, f):
    n = g.node("ShaderNodeCombineColor")
    for i in range(3):
        g.link(f, n.inputs[i])
    return n.outputs[0]


def _export_material(mat, spec, atlas):
    """The export material: a Principled BSDF reading the atlas's base color, roughness and
    metalness, and normal images."""
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs[0], out.inputs["Surface"])
    im = nt.nodes.new("ShaderNodeTexImage")
    im.image = atlas["color"]
    nt.links.new(im.outputs["Color"], bsdf.inputs["Base Color"])
    data = nt.nodes.new("ShaderNodeTexImage")
    data.image = atlas["data"]
    split = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(data.outputs["Color"], split.inputs[0])
    nt.links.new(split.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(split.outputs["Blue"], bsdf.inputs["Metallic"])
    bumps = nt.nodes.new("ShaderNodeTexImage")
    bumps.image = atlas["normal"]
    normal_map = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(bumps.outputs["Color"], normal_map.inputs["Color"])
    nt.links.new(normal_map.outputs["Normal"], bsdf.inputs["Normal"])
    if spec["emission"] is not None:
        col, strength = spec["emission"]
        bsdf.inputs["Emission Color"].default_value = lin(col)
        bsdf.inputs["Emission Strength"].default_value = strength


def assign_materials(objs, kinds, prefix=""):
    mats = {}
    for o in objs:
        k = o["kind"]
        if k not in kinds:
            raise KeyError("No material kind '%s' for %s" % (k, o.name))
        name = "M_" + prefix + kinds[k].get("label", k)
        if name not in mats:
            mats[name] = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        o.data.materials.clear()
        o.data.materials.append(mats[name])
    return mats


def unwrap(objs, angle=60):
    """Unwraps the parts that do not come unwrapped, then packs every island of the group
    into one image at the same pixels per meter."""
    rest = [o for o in objs if not (o.get("uv_done") and o.data.uv_layers)]
    bpy.ops.object.select_all(action="DESELECT")
    if rest:
        for o in rest:
            o.select_set(True)
        bpy.context.view_layer.objects.active = rest[0]
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=0.0, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    # a gap of a few pixels whatever the island count
    bpy.ops.uv.pack_islands(rotate=True, rotate_method="ANY", margin_method="FRACTION", margin=0.003, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")


def bake_atlas(objs, kinds, atlas_name, size, samples=32, prefix=""):
    """Bakes every procedural material of `objs` into three images they share, named after
    `atlas_name`: _BaseColor, _MetalRough (roughness in green, metalness in blue) and _Normal."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    scene.render.bake.margin = 4
    scene.render.bake.use_clear = True
    scene.render.bake.normal_space = "TANGENT"
    mats = {}
    for o in objs:
        for slot in o.material_slots:
            key = [k for k, s in kinds.items() if "M_" + prefix + s.get("label", k) == slot.material.name][0]
            mats[slot.material.name] = (slot.material, key)
    atlas = {}
    # The data and normals hold no contact shadow, so they need fewer samples; the chips still need a few
    for channel, label, space, bake_type, count in (("color", "BaseColor", "sRGB", "EMIT", samples),
                                                ("data", "MetalRough", "Non-Color", "EMIT", max(8, samples // 2)),
                                                ("normal", "Normal", "Non-Color", "NORMAL", max(8, samples // 2))):
        image = bpy.data.images.new("%s_%s" % (atlas_name, label), size, size, alpha=False)
        image.colorspace_settings.name = space
        image.generated_color = (0.5, 0.5, 1.0, 1.0) if channel == "normal" else (0.5, 0.5, 0.5, 1.0)
        for m, key in mats.values():
            spec = dict(kinds[key])
            spec["_name"] = key
            _bake_material(m, spec, image, seed=sum(ord(ch) for ch in key) % 97, channel=channel)
        scene.cycles.samples = count
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.bake(type=bake_type, margin=4, use_clear=True)
        image.filepath_raw = os.path.join(SCRATCH, image.name + ".png")
        image.file_format = "PNG"
        image.save()
        image.pack()
        atlas[channel] = image
    for m, key in mats.values():
        _export_material(m, kinds[key], atlas)
    return atlas


def prepare(objs):
    """Applies modifiers, then shades every part."""
    for o in objs:
        apply_all(o)
        shade(o)


def merge_by_material(objs, name):
    """Joins parts that share a material, so the engine draws one section per material."""
    groups = {}
    for o in objs:
        m = o.data.materials[0].name if o.data.materials else "None"
        groups.setdefault(m, []).append(o)
    out = []
    for m, parts in groups.items():
        label = m[2:] if m.startswith("M_") else m
        out.append(join(parts, "%s_%s" % (name, label)) if len(parts) > 1 else parts[0])
        out[-1].name = "%s_%s" % (name, label)
        out[-1].data.name = out[-1].name
    return out


def export_glb(objs, name):
    os.makedirs(MESHES, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    path = os.path.join(MESHES, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_image_format="AUTO",
                              use_selection=True, export_materials="EXPORT", export_texcoords=True, export_normals=True,
                              export_tangents=True, export_vertex_color="NONE", export_animations=False,
                              export_cameras=False, export_lights=False,
                              export_extras=False, export_yup=True)
    return path


def finish_asset(objs, kinds, name, atlas_size=1024, samples=32, ground=False, prefix="", export=True, collision=(),
                 levels=(0.5, 0.25)):
    """Shades, unwraps, bakes and exports parts as Content/Meshes/<name>.glb.
    `collision` lists COL_ objects exported beside the parts, untouched by the baking; `levels` gives the share of
    the triangles each simpler level of detail keeps."""
    prepare(objs)
    assign_materials(objs, kinds, prefix)
    unwrap(objs)
    temp = []
    if ground:
        bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, -0.001))
        temp.append(bpy.context.active_object)
    bake_atlas(objs, kinds, "T_" + name, atlas_size, samples, prefix)
    for t in temp:
        bpy.data.objects.remove(t, do_unlink=True)
    if export:
        merged = merge_by_material(objs, name)
        export_glb(merged + ExportCommon.SimplerLevels(merged, levels, shade) + list(collision), name)
        return merged
    return objs


def finish_groups(objs, kinds, name, groups, atlas_size=1024, samples=32, ground=False, export=True, collision=(),
                  levels=(0.5, 0.25)):
    """Like finish_asset, with one set of images for each group of material kinds."""
    prepare(objs)
    assign_materials(objs, kinds)
    temp = []
    if ground:
        bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, -0.001))
        temp.append(bpy.context.active_object)
    for gname, gkinds in groups.items():
        gobjs = [o for o in objs if o["kind"] in gkinds]
        if not gobjs:
            continue
        unwrap(gobjs)
        bake_atlas(gobjs, {k: kinds[k] for k in gkinds}, "T_%s_%s" % (name, gname), atlas_size, samples)
    for t in temp:
        bpy.data.objects.remove(t, do_unlink=True)
    if export:
        merged = merge_by_material(objs, name)
        export_glb(merged + ExportCommon.SimplerLevels(merged, levels, shade) + list(collision), name)
        return merged
    return objs


def clear_decals():
    for d in DECALS:
        bpy.data.objects.remove(d.empty, do_unlink=True)
    DECALS.clear()


# ---------------------------------------------------------------------------
# The check: import the .glb into an empty scene, measure it, render a preview
# ---------------------------------------------------------------------------

def import_glb(path, loc=(0, 0, 0), rot_z=0.0):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new, levels, shapes = ExportCommon.Split([o for o in bpy.data.objects if o not in before])
    # collision pieces and simpler levels are listed, then left out of the numbers and the preview
    for o in shapes:
        print("CHECK collision %s size=%.3f x %.3f x %.3f" % (o.name, *o.dimensions))
        bpy.data.objects.remove(o, do_unlink=True)
    for o in [o for level in levels.values() for o in level]:
        print("CHECK level %s triangles=%d" % (o.name, sum(len(p.vertices) - 2 for p in o.data.polygons)))
        bpy.data.objects.remove(o, do_unlink=True)
    roots = [o for o in new if o.parent is None]
    from mathutils import Euler
    for r in roots:
        r.matrix_world = Matrix.Translation(Vector(loc)) @ Euler((0, 0, rot_z)).to_matrix().to_4x4() @ r.matrix_world
    return new


def measure(objs):
    tris = 0
    lo = Vector((1e9, 1e9, 1e9))
    hi = Vector((-1e9, -1e9, -1e9))
    mats = set()
    images = set()
    bpy.context.view_layer.update()
    for o in objs:
        if o.type != "MESH":
            continue
        for p in o.data.polygons:
            tris += len(p.vertices) - 2
        for v in o.data.vertices:
            w = o.matrix_world @ v.co
            lo = Vector(map(min, lo, w))
            hi = Vector(map(max, hi, w))
        for m in o.data.materials:
            if m is None:
                continue
            mats.add(m.name)
            if m.node_tree:
                for n in m.node_tree.nodes:
                    if n.type == "TEX_IMAGE" and n.image:
                        images.add("%s %dx%d" % (n.image.name, n.image.size[0], n.image.size[1]))
    return dict(triangles=tris, min=tuple(lo), max=tuple(hi), size=tuple(hi - lo), materials=sorted(mats), images=sorted(images))


def mannequin(loc, facing=0.0):
    """A plain 1.8 m figure for scale in previews."""
    mat = bpy.data.materials.new("Preview_Figure")
    mat.use_nodes = True
    mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.32, 0.32, 0.33, 1)
    mat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.7
    parts = []

    def add(o):
        o.data.materials.append(mat)
        bpy.ops.object.shade_smooth()
        parts.append(o)

    for sx in (-1, 1):
        bpy.ops.mesh.primitive_cylinder_add(radius=0.075, depth=0.86, location=(sx * 0.1, 0, 0.43), vertices=16)
        add(bpy.context.active_object)
        bpy.ops.mesh.primitive_cylinder_add(radius=0.05, depth=0.62, location=(sx * 0.27, 0, 1.12), rotation=(0, sx * 0.12, 0), vertices=12)
        add(bpy.context.active_object)
    bpy.ops.mesh.primitive_cylinder_add(radius=0.17, depth=0.62, location=(0, 0, 1.15), vertices=20)
    o = bpy.context.active_object
    o.scale = (1.25, 0.7, 1.0)
    add(o)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.2, location=(0, 0, 1.43), segments=20, ring_count=10)
    o = bpy.context.active_object
    o.scale = (1.15, 0.65, 0.35)
    add(o)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.11, location=(0, 0, 1.68), segments=20, ring_count=10)
    o = bpy.context.active_object
    o.scale = (0.9, 1.0, 1.05)
    add(o)
    from mathutils import Euler
    m = Matrix.Translation(Vector(loc)) @ Euler((0, 0, facing)).to_matrix().to_4x4()
    for o in parts:
        o.matrix_world = m @ o.matrix_world
    return parts


def render_preview(objs, out_path, figure=None, size=(1400, 900), view=(1.0, -1.25, 0.55), sun=(-0.75, -0.45, 0.28),
                   lens=50, margin=0.85, target_z=None, ambient=0.06):
    scene = bpy.context.scene
    framed = list(objs)
    if figure is not None:
        framed += mannequin(figure)
    st = measure(framed)
    lo, hi = Vector(st["min"]), Vector(st["max"])
    center = (lo + hi) / 2
    if target_z is not None:
        center.z = target_z
    radius = (hi - lo).length / 2
    foot = max(hi.x - lo.x, hi.y - lo.y) / 2

    # ground of regolith, black sky
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, 0))
    ground = bpy.context.active_object
    gm = bpy.data.materials.new("Preview_Ground")
    gm.use_nodes = True
    gp = gm.node_tree.nodes["Principled BSDF"]
    gp.inputs["Roughness"].default_value = 1.0
    # a pool of ground that fades into the black
    gnt = gm.node_tree
    gtc = gnt.nodes.new("ShaderNodeTexCoord")
    glen = gnt.nodes.new("ShaderNodeVectorMath")
    glen.operation = "LENGTH"
    gnt.links.new(gtc.outputs["Object"], glen.inputs[0])
    gmr = gnt.nodes.new("ShaderNodeMapRange")
    gmr.inputs["From Min"].default_value = foot * 1.1
    gmr.inputs["From Max"].default_value = foot * 2.6
    gmr.inputs["To Min"].default_value = 1.0
    gmr.inputs["To Max"].default_value = 0.0
    gnt.links.new(glen.outputs["Value"], gmr.inputs["Value"])
    gmix = gnt.nodes.new("ShaderNodeMix")
    gmix.data_type = "RGBA"
    gins = {x.identifier: x for x in gmix.inputs}
    gnt.links.new(gmr.outputs["Result"], gins["Factor_Float"])
    gins["A_Color"].default_value = (0, 0, 0, 1)
    gins["B_Color"].default_value = lin((0.36, 0.35, 0.33))
    gnt.links.new({x.identifier: x for x in gmix.outputs}["Result_Color"], gp.inputs["Base Color"])
    ground.data.materials.append(gm)

    world = bpy.data.worlds.new("Preview_World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (ambient, ambient, ambient * 1.05, 1)
    # the sky stays black to the camera; the world only lights
    lp = world.node_tree.nodes.new("ShaderNodeLightPath")
    mixw = world.node_tree.nodes.new("ShaderNodeMixShader")
    black = world.node_tree.nodes.new("ShaderNodeBackground")
    black.inputs["Color"].default_value = (0, 0, 0, 1)
    wout = world.node_tree.nodes["World Output"]
    world.node_tree.links.new(lp.outputs["Is Camera Ray"], mixw.inputs[0])
    world.node_tree.links.new(world.node_tree.nodes["Background"].outputs[0], mixw.inputs[1])
    world.node_tree.links.new(black.outputs[0], mixw.inputs[2])
    world.node_tree.links.new(mixw.outputs[0], wout.inputs["Surface"])
    scene.world = world

    sd = bpy.data.lights.new("Sun", "SUN")
    sd.energy = 5.0
    sd.angle = math.radians(0.6)
    sun_obj = bpy.data.objects.new("Sun", sd)
    link(sun_obj)
    sv = Vector(sun).normalized()
    sun_obj.rotation_euler = (-sv).to_track_quat("-Z", "Y").to_euler()

    cd = bpy.data.cameras.new("Camera")
    cd.lens = lens
    cam = bpy.data.objects.new("Camera", cd)
    link(cam)
    scene.camera = cam
    v = Vector(view).normalized()
    fov = 2 * math.atan(36 / 2 / lens) * min(1.0, size[1] / size[0])
    dist = radius / math.sin(fov / 2) * margin
    cam.location = center + v * dist
    cam.rotation_euler = (-v).to_track_quat("-Z", "Y").to_euler()
    cd.clip_end = 1000

    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 48
    try:
        scene.eevee.use_shadows = True
    except AttributeError:
        pass
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast" if "AgX - Medium High Contrast" in [i.identifier for i in bpy.types.ColorManagedViewSettings.bl_rna.properties["look"].enum_items] else "None"
    tmp = os.path.join(SCRATCH, "preview_tmp_%d.png" % os.getpid())
    scene.render.filepath = tmp
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    bpy.ops.render.render(write_still=True)

    # onto black
    im = bpy.data.images.load(tmp)
    px = np.array(im.pixels[:]).reshape(-1, 4)
    px[:, :3] *= px[:, 3:4]
    px[:, 3] = 1.0
    out = bpy.data.images.new("Preview_Out", im.size[0], im.size[1], alpha=False)
    out.pixels.foreach_set(px.reshape(-1).astype(np.float32))
    out.filepath_raw = out_path
    out.file_format = "PNG"
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    out.save()
    return out_path


def check(name, extra=(), figure=None, out=None, loc=(0, 0, 0), **kw):
    """Re-imports the exported asset in an empty scene, prints its numbers and renders its preview.
    `extra` lists (glb name, location, z rotation) to place around it, such as wheels."""
    reset_scene()
    objs = import_glb(os.path.join(MESHES, name + ".glb"))
    st = measure(objs)
    if tuple(loc) != (0, 0, 0):
        for o in objs:
            if o.parent is None:
                o.location = Vector(o.location) + Vector(loc)
    print("CHECK %s triangles=%d size=%.3f x %.3f x %.3f min=%s materials=%s images=%s" % (
        name, st["triangles"], st["size"][0], st["size"][1], st["size"][2],
        tuple(round(c, 3) for c in st["min"]), st["materials"], st["images"]))
    allo = list(objs)
    for glb, loc, rz in extra:
        allo += import_glb(os.path.join(MESHES, glb + ".glb"), loc, rz)
    if extra:
        st2 = measure(allo)
        print("CHECK %s+parts triangles=%d size=%.3f x %.3f x %.3f" % (name, st2["triangles"], *st2["size"]))
    render_preview(allo, out or os.path.join(PREVIEWS, name + ".png"), figure=figure, **kw)
    return st
