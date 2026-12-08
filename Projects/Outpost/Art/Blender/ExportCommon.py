"""Steps every Outpost asset script shares at export and check time.

HullBm makes a convex collision hull; NewImages, BakeImages and FullMaterial make the three images
of the full material and the material that reads them; SimplerLevels makes the _LOD1, _LOD2...
copies of the finished parts; ExportGlb writes the .glb; Split sorts an imported asset into the
drawn parts, the simpler levels and the COL_ collision shapes, so a check counts each apart.
"""

import os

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


def Select(Objects, Active=None):
    """Selects only Objects, Active (or the first one) active."""
    bpy.ops.object.select_all(action="DESELECT")
    for Object in Objects:
        Object.select_set(True)
    bpy.context.view_layer.objects.active = Active or Objects[0]


# The images of the full material: its key, the image name's ending, color space and bake type
CHANNELS = (("Color", "BaseColor", "sRGB", "EMIT"), ("Data", "MetalRough", "Non-Color", "EMIT"),
            ("Normal", "Normal", "Non-Color", "NORMAL"))


def NewImages(Prefix, Size, Suffix=""):
    """The empty Size px images <Prefix>_BaseColor, _MetalRough and _Normal (each ending in Suffix),
    by channel key, for BakeImages to fill."""
    Images = {}
    for Channel, Label, Space, _ in CHANNELS:
        Image = bpy.data.images.new("%s_%s%s" % (Prefix, Label, Suffix), Size, Size, alpha=False)
        Image.colorspace_settings.name = Space
        Image.generated_color = (0.5, 0.5, 1.0, 1.0) if Channel == "Normal" else (0.5, 0.5, 0.5, 1.0)
        Images[Channel] = Image
    return Images


def BakeImages(Objects, ImageSets, Prepare, Samples, Margin):
    """Bakes Objects' materials into ImageSets with Cycles, one channel at a time, then packs the
    images into the file. Prepare(Channel) points every material at its image for that channel.
    The base color takes Samples; roughness and metal a third, as they hold no contact shadow; the
    normals 4, as a normal bake only needs its edges smoothed. Margin is in pixels."""
    Scene = bpy.context.scene
    Scene.render.engine = "CYCLES"
    Scene.cycles.device = "CPU"
    Scene.cycles.use_denoising = False
    Scene.render.bake.margin = Margin
    Scene.render.bake.margin_type = "EXTEND"
    Scene.render.bake.use_clear = True
    Scene.render.bake.normal_space = "TANGENT"
    Counts = {"Color": Samples, "Data": max(8, Samples // 3), "Normal": 4}
    for Channel, _, _, Type in CHANNELS:
        Prepare(Channel)
        Scene.cycles.samples = Counts[Channel]
        Select(Objects)
        bpy.ops.object.bake(type=Type, margin=Margin, use_clear=True)
    for Images in ImageSets:
        for Image in Images.values():
            Image.pack()


def FullMaterial(Material, Color, Data=None, Normal=None, Emission=None, Roughness=0.9):
    """Rebuilds Material as the Principled BSDF the engine reads: base color from the Color image,
    roughness from Data's green and metalness from its blue (or Roughness and no metal without
    Data), and Normal, a tangent-space normal image. Emission is (linear color, strength) or None."""
    Material.use_nodes = True
    Tree = Material.node_tree
    Tree.nodes.clear()
    Bsdf = Tree.nodes.new("ShaderNodeBsdfPrincipled")
    Tree.links.new(Bsdf.outputs[0], Tree.nodes.new("ShaderNodeOutputMaterial").inputs["Surface"])
    Image = Tree.nodes.new("ShaderNodeTexImage")
    Image.image = Color
    Tree.links.new(Image.outputs["Color"], Bsdf.inputs["Base Color"])
    Bsdf.inputs["Roughness"].default_value = Roughness
    Bsdf.inputs["Metallic"].default_value = 0.0
    if Data is not None:
        Image = Tree.nodes.new("ShaderNodeTexImage")
        Image.image = Data
        Split = Tree.nodes.new("ShaderNodeSeparateColor")
        Tree.links.new(Image.outputs["Color"], Split.inputs[0])
        Tree.links.new(Split.outputs["Green"], Bsdf.inputs["Roughness"])
        Tree.links.new(Split.outputs["Blue"], Bsdf.inputs["Metallic"])
    if Normal is not None:
        Image = Tree.nodes.new("ShaderNodeTexImage")
        Image.image = Normal
        Map = Tree.nodes.new("ShaderNodeNormalMap")
        Tree.links.new(Image.outputs["Color"], Map.inputs["Color"])
        Tree.links.new(Map.outputs["Normal"], Bsdf.inputs["Normal"])
    Bsdf.inputs["Emission Strength"].default_value = 0.0
    if Emission is not None:
        Bsdf.inputs["Emission Color"].default_value = tuple(Emission[0][:3]) + (1.0,)
        Bsdf.inputs["Emission Strength"].default_value = Emission[1]
    return Material


def ExportGlb(Path, Objects, Lights=False):
    """Exports Objects as one binary glTF at Path, Y up, with its images inside, normals and
    tangents, and the light objects among them when Lights is set."""
    os.makedirs(os.path.dirname(Path), exist_ok=True)
    Select(Objects)
    bpy.ops.export_scene.gltf(filepath=Path, export_format="GLB", export_apply=True, export_image_format="AUTO",
                              use_selection=True, export_yup=True, export_materials="EXPORT", export_texcoords=True,
                              export_normals=True, export_tangents=True, export_vertex_color="NONE",
                              export_animations=False, export_cameras=False, export_extras=False,
                              export_lights=Lights, export_import_convert_lighting_mode="RAW")
    print("[%s] exported %s, %d bytes" % (os.path.basename(Path), Path, os.path.getsize(Path)))
    return Path


# The shares of its triangles a loose piece may be collapsed to
PIECE_RATIOS = (0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875)


def SimplerLevels(Objects, Ratios, Shade):
    """Copies of the finished Objects collapsed to each ratio of their triangles, named <name>_LOD1,
    _LOD2... A copy keeps its object's origin and parent. The collapse keeps the UVs, so a level shares
    its object's material and images and needs no bake; Shade(Copy) shades it again afterwards.

    Each loose piece is collapsed on its own, as far as the smallest deviation that keeps the level
    within its share of the triangles allows: flat panels and round shells give up triangles while
    thin rails and struts, which bend when collapsed, stay whole. A one-piece mesh, or pieces that
    cannot reach the share, are collapsed whole. Deviations are measured in meters, in the world."""
    Parts = [_Loose(Object) for Object in Objects]
    Pieces = [] if sum(len(List) for List in Parts) == 1 else [[_Candidates(Part) for Part in List] for List in Parts]
    for List in Parts:
        for Part in List:
            Old = Part.data
            bpy.data.objects.remove(Part)
            bpy.data.meshes.remove(Old)
    Every = [Piece for List in Pieces for Piece in List]
    Matrices = [Object.matrix_world for Object in Objects]
    Full = _Tree([Object.data for Object in Objects], Matrices)
    Total = sum(_Triangles(Object.data) for Object in Objects)
    Made = []
    for Level, Ratio in enumerate(Ratios, 1):
        Limit = _Limit(Every, Ratio * Total) if Every else None
        ByPiece = Limit is not None and _Count(Every, Limit) <= Ratio * Total
        if ByPiece:
            Meshes = [_Joined([_Pick(Piece, Limit)[2] for Piece in List], Object.data.materials)
                      for Object, List in zip(Objects, Pieces)]
        else:
            Meshes = [_Collapsed(Object, Ratio) for Object in Objects]
        Triangles = sum(_Triangles(Mesh) for Mesh in Meshes)
        print("[%s] level %d: %d of %d triangles (%.0f%%), %.1f cm from the full mesh, %s" % (
            Objects[0].name, Level, Triangles, Total, 100.0 * Triangles / Total,
            _Deviation(Full, _Tree(Meshes, Matrices)) * 100.0, "piece by piece" if ByPiece else "whole"))
        for Object, Mesh in zip(Objects, Meshes):
            Copy = Object.copy()
            Copy.data = Mesh
            Copy.name = Copy.data.name = "%s_LOD%d" % (Object.name, Level)
            for Collection in Object.users_collection:
                Collection.objects.link(Copy)
            Select([Copy])
            # The collapse leaves the old split normals behind
            if Copy.data.has_custom_normals:
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
            Shade(Copy)
            Made.append(Copy)
    for Piece in Every:
        for _, _, Mesh in Piece:
            bpy.data.meshes.remove(Mesh)
    return Made


def _Loose(Object):
    """Object's loose pieces, as new objects placed where it is."""
    Scratch = Object.copy()
    Scratch.data = Object.data.copy()
    bpy.context.scene.collection.objects.link(Scratch)
    Select([Scratch])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    return list(bpy.context.selected_objects)


def _Candidates(Part):
    """A loose piece's choices, each (triangles, deviation in meters, mesh): the piece whole and
    collapsed to each of PIECE_RATIOS, leaving out collapses that lose every triangle."""
    Full = _Tree([Part.data], [Part.matrix_world])
    Whole = Part.data.copy()
    Candidates = [(_Triangles(Whole), 0.0, Whole)]
    for Ratio in PIECE_RATIOS:
        Mesh = _Collapsed(Part, Ratio)
        if _Triangles(Mesh) == 0:
            bpy.data.meshes.remove(Mesh)
            continue
        Candidates.append((_Triangles(Mesh), _Deviation(Full, _Tree([Mesh], [Part.matrix_world])), Mesh))
    return Candidates


def _Pick(Piece, Limit):
    """The piece's choice with the fewest triangles that strays no more than Limit."""
    return min((C for C in Piece if C[1] <= Limit), key=lambda C: C[0])


def _Count(Pieces, Limit):
    """The triangles of Pieces when each is collapsed as far as Limit allows."""
    return sum(_Pick(Piece, Limit)[0] for Piece in Pieces)


def _Limit(Pieces, Budget):
    """The smallest deviation at which collapsing each piece as far as it allows keeps the pieces
    within Budget triangles, or the largest deviation when none does."""
    Limits = sorted(set(C[1] for Piece in Pieces for C in Piece))
    Low, High = 0, len(Limits) - 1
    while Low < High:
        Middle = (Low + High) // 2
        if _Count(Pieces, Limits[Middle]) <= Budget:
            High = Middle
        else:
            Low = Middle + 1
    return Limits[Low]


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


def _Tree(Meshes, Matrices):
    """The surface of Meshes, each placed by its matrix, to find nearest points on, and the points
    to measure it by: its corners and the middles of its edges."""
    Bm = bmesh.new()
    for Mesh, Matrix in zip(Meshes, Matrices):
        Placed = Mesh.copy()
        Placed.transform(Matrix)
        Bm.from_mesh(Placed)
        bpy.data.meshes.remove(Placed)
    Points = [V.co.copy() for V in Bm.verts] + [(E.verts[0].co + E.verts[1].co) * 0.5 for E in Bm.edges]
    Tree = BVHTree.FromBMesh(Bm)
    Bm.free()
    return Tree, Points


def _Deviation(A, B):
    """The farthest any corner or edge middle of A lies from B's surface, or of B from A's, in meters."""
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
