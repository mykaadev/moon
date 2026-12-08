"""Steps every Outpost asset script shares at export and check time.

HullBm makes a convex collision hull, SimplerLevels makes the _LOD1, _LOD2... copies of the
finished parts by collapsing them piece by piece, and Split sorts an imported asset into the
drawn parts, the simpler levels and the COL_ collision shapes, so a check counts each apart.
"""

import bmesh
import bpy
from mathutils.bvhtree import BVHTree


def HullBm(Points):
    """The convex hull of Points (meters) as a bmesh, with the points inside it removed."""
    Bm = bmesh.new()
    for P in Points:
        Bm.verts.new(P)
    Hull = bmesh.ops.convex_hull(Bm, input=Bm.verts)
    bmesh.ops.delete(Bm, geom=[V for V in Hull["geom_interior"] if isinstance(V, bmesh.types.BMVert)], context="VERTS")
    return Bm


# The shares of its triangles a loose piece may be collapsed to, from the most to the least
PIECE_RATIOS = (0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875)


def SimplerLevels(Objects, Ratios, Shade):
    """Copies of the finished Objects collapsed to each ratio of their triangles, named <name>_LOD1,
    _LOD2... A copy keeps its object's origin and parent. The collapse keeps the UVs, so a level shares
    its object's material and images and needs no bake; Shade(Copy) shades it again afterwards.

    A level is made two ways and keeps the one that strays least from the full mesh: each object
    collapsed whole, and each loose piece collapsed on its own, as far as the smallest deviation
    that still meets the ratio allows. Whole suits one-piece shapes; piece by piece suits hard
    surfaces, whose flat panels and round shells give up triangles while thin rails and struts,
    which bend when collapsed, stay whole."""
    Pieces = [_Pieces(Object) for Object in Objects]
    Total = sum(Piece[0][0] for List in Pieces for Piece in List)
    Matrices = [Object.matrix_world for Object in Objects]
    Full = _Tree([Object.data for Object in Objects], Matrices)
    Made = []
    for Level, Ratio in enumerate(Ratios, 1):
        Limit = _Limit([Piece for List in Pieces for Piece in List], Ratio * Total)
        ByPiece = [_Joined([min((C for C in Piece if C[1] <= Limit), key=lambda C: C[0])[2] for Piece in List],
                           Object.data.materials) for Object, List in zip(Objects, Pieces)]
        Whole = [_Collapsed(Object, Ratio) for Object in Objects]
        Errors = [_Deviation(Full, _Tree(Meshes, Matrices)) for Meshes in (ByPiece, Whole)]
        Chosen, Dropped = (ByPiece, Whole) if Errors[0] < Errors[1] else (Whole, ByPiece)
        print("[%s] level %d: %.1f cm from the full mesh piece by piece, %.1f cm whole; %s kept" % (
            Objects[0].name, Level, Errors[0] * 100.0, Errors[1] * 100.0, "piece by piece" if Chosen is ByPiece else "whole"))
        for Object, Mesh, Other in zip(Objects, Chosen, Dropped):
            Copy = Object.copy()
            Copy.data = Mesh
            Copy.name = Copy.data.name = "%s_LOD%d" % (Object.name, Level)
            for Collection in Object.users_collection:
                Collection.objects.link(Copy)
            bpy.data.meshes.remove(Other)
            _Select([Copy])
            # The collapse leaves the old split normals behind
            if Copy.data.has_custom_normals:
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
            Shade(Copy)
            Made.append(Copy)
    for List in Pieces:
        for Piece in List:
            for _, _, Mesh in Piece:
                bpy.data.meshes.remove(Mesh)
    return Made


def _Joined(Meshes, Materials):
    """A new mesh holding all of Meshes, which share their UV layers and the slots of Materials."""
    Bm = bmesh.new()
    for Mesh in Meshes:
        Bm.from_mesh(Mesh)
    Joined = bpy.data.meshes.new("Joined")
    Bm.to_mesh(Joined)
    Bm.free()
    for Material in Materials:
        Joined.materials.append(Material)
    return Joined


def _Select(Objects):
    """Selects only Objects, the first one active."""
    bpy.ops.object.select_all(action="DESELECT")
    for Object in Objects:
        Object.select_set(True)
    bpy.context.view_layer.objects.active = Objects[0]


def _Pieces(Object):
    """Object's loose pieces, each a list of (triangles, deviation in meters, mesh) for the piece
    whole and collapsed to each of PIECE_RATIOS."""
    Scratch = Object.copy()
    Scratch.data = Object.data.copy()
    bpy.context.scene.collection.objects.link(Scratch)
    _Select([Scratch])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    Pieces = []
    for Part in list(bpy.context.selected_objects):
        Full = _Tree([Part.data])
        Whole = Part.data.copy()
        Piece = [(_Triangles(Whole), 0.0, Whole)]
        for Ratio in PIECE_RATIOS:
            Mesh = _Collapsed(Part, Ratio)
            Piece.append((_Triangles(Mesh), _Deviation(Full, _Tree([Mesh])), Mesh))
        Pieces.append(Piece)
        Old = Part.data
        bpy.data.objects.remove(Part)
        bpy.data.meshes.remove(Old)
    return Pieces


def _Limit(Pieces, Budget):
    """The smallest deviation at which collapsing each piece as far as it allows keeps the pieces
    within Budget triangles."""
    def Count(Limit):
        return sum(min(C[0] for C in Piece if C[1] <= Limit) for Piece in Pieces)
    Limits = sorted(set(C[1] for Piece in Pieces for C in Piece))
    Low, High = 0, len(Limits) - 1
    while Low < High:
        Middle = (Low + High) // 2
        if Count(Limits[Middle]) <= Budget:
            High = Middle
        else:
            Low = Middle + 1
    return Limits[Low]


def _Triangles(Mesh):
    """The triangles of Mesh."""
    return sum(len(Polygon.vertices) - 2 for Polygon in Mesh.polygons)


def _Collapsed(Object, Ratio):
    """A new mesh of Object collapsed to Ratio of its triangles; Object itself is left as it is."""
    Modifier = Object.modifiers.new("Decimate", "DECIMATE")
    Modifier.decimate_type = "COLLAPSE"
    Modifier.ratio = Ratio
    Modifier.use_collapse_triangulate = True
    Mesh = bpy.data.meshes.new_from_object(Object.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    Object.modifiers.remove(Modifier)
    return Mesh


def _Tree(Meshes, Matrices=None):
    """The surface of Meshes, each placed by its matrix, to find nearest points on, and its corners."""
    Bm = bmesh.new()
    for Index, Mesh in enumerate(Meshes):
        if Matrices is None:
            Bm.from_mesh(Mesh)
            continue
        Placed = Mesh.copy()
        Placed.transform(Matrices[Index])
        Bm.from_mesh(Placed)
        bpy.data.meshes.remove(Placed)
    Points = [V.co.copy() for V in Bm.verts]
    Tree = BVHTree.FromBMesh(Bm)
    Bm.free()
    return Tree, Points


def _Deviation(A, B):
    """The farthest any corner of A lies from B's surface, or any corner of B from A's, in meters."""
    Worst = 0.0
    for (Tree, _), (_, Points) in ((A, B), (B, A)):
        for P in Points:
            Hit = Tree.find_nearest(P)
            Worst = max(Worst, Hit[3] if Hit[0] is not None else float("inf"))
    return Worst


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
