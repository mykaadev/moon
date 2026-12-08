"""Steps every Outpost asset script shares at export and check time.

HullBm makes a convex collision hull, SimplerLevels makes the _LOD1, _LOD2... copies of the
finished parts by collapsing them, and Split sorts an imported asset into the drawn parts,
the simpler levels and the COL_ collision shapes, so a check counts each apart.
"""

import bmesh
import bpy


def HullBm(Points):
    """The convex hull of Points (meters) as a bmesh, with the points inside it removed."""
    Bm = bmesh.new()
    for P in Points:
        Bm.verts.new(P)
    Hull = bmesh.ops.convex_hull(Bm, input=Bm.verts)
    bmesh.ops.delete(Bm, geom=[V for V in Hull["geom_interior"] if isinstance(V, bmesh.types.BMVert)], context="VERTS")
    return Bm


def SimplerLevels(Objects, Ratios, Shade):
    """Copies of the finished Objects collapsed to each ratio of their triangles, named <name>_LOD1,
    _LOD2... A copy keeps its object's origin and parent. The collapse keeps the UVs, so a level shares
    its object's material and images and needs no bake; Shade(Copy) shades it again afterwards."""
    Made = []
    for Level, Ratio in enumerate(Ratios, 1):
        for Object in Objects:
            Copy = Object.copy()
            Copy.data = Object.data.copy()
            Copy.name = Copy.data.name = "%s_LOD%d" % (Object.name, Level)
            for Collection in Object.users_collection:
                Collection.objects.link(Copy)
            bpy.ops.object.select_all(action="DESELECT")
            Copy.select_set(True)
            bpy.context.view_layer.objects.active = Copy
            Modifier = Copy.modifiers.new("Decimate", "DECIMATE")
            Modifier.decimate_type = "COLLAPSE"
            Modifier.ratio = Ratio
            Modifier.use_collapse_triangulate = True
            bpy.ops.object.modifier_apply(modifier=Modifier.name)
            # The collapse leaves the old split normals behind
            if Copy.data.has_custom_normals:
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
            Shade(Copy)
            Made.append(Copy)
    return Made


def Split(Objects):
    """Sorts imported objects into (Drawn, Levels, Shapes): the full level's meshes and everything
    else, the meshes of simpler levels by level number, and the COL_ collision shapes."""
    Drawn, Levels, Shapes = [], {}, []
    for Object in Objects:
        Name = Object.name.upper()
        if Object.type == "MESH" and Name.startswith("COL_"):
            Shapes.append(Object)
        elif Object.type == "MESH" and "_LOD" in Name:
            Levels.setdefault(int(Name.rsplit("_LOD", 1)[1][:1]), []).append(Object)
        else:
            Drawn.append(Object)
    return Drawn, Levels, Shapes
