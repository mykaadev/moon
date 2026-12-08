"""Shared tools for the Structures team's Outpost assets.

Each asset script builds its parts in world space (meters, Z up, the front facing -Y, the
origin on the ground), then calls Finish(). Finish() applies the modifiers, joins the parts
into a few named meshes, lays out one texture atlas over all of them, bakes the full base
color (paint, panel lines, decals, worn edges, contact shadow and dust) into that atlas with
Cycles on the CPU, swaps in plain Principled materials that read the atlas, and exports a
.glb. Check() then imports the .glb into an empty scene, measures it and renders a preview.
"""

import bpy
import bmesh
import json
import math
import os
import sys

import numpy as np
from mathutils import Matrix, Vector

ART_DIR = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
PROJECT_DIR = os.path.abspath(os.path.join(ART_DIR, ".."))
MESH_DIR = os.path.join(PROJECT_DIR, "Content", "Meshes")
PREVIEW_DIR = os.path.join(ART_DIR, "Previews")

# Linear colors used across the team's assets
DUST = (0.20, 0.188, 0.172)
REGOLITH = (0.125, 0.118, 0.108)
WHITE_PAINT = (0.70, 0.70, 0.68)
LIGHT_GRAY = (0.46, 0.47, 0.47)
MID_GRAY = (0.22, 0.225, 0.23)
DARK_GRAY = (0.045, 0.047, 0.05)
SAFETY_ORANGE = (0.80, 0.21, 0.025)
GOLD_FOIL = (0.80, 0.52, 0.16)
SILVER = (0.78, 0.78, 0.76)
BARE_METAL = (0.55, 0.55, 0.54)
STENCIL_BLACK = (0.02, 0.02, 0.022)
WARM_GLOW = (1.0, 0.62, 0.30)
COOL_GLOW = (0.92, 0.96, 1.0)


# ---------------------------------------------------------------------------------------------
# Scene
# ---------------------------------------------------------------------------------------------

def Reset():
    """Starts from an empty scene with metric units."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    Scene = bpy.context.scene
    Scene.unit_settings.system = "METRIC"
    Scene.unit_settings.scale_length = 1.0


# ---------------------------------------------------------------------------------------------
# Materials: a description per material; the bake and the export material are made from it
# ---------------------------------------------------------------------------------------------

class Mat:
    """What a surface is made of.

    Color: linear base color. Metallic, Roughness: the export values.
    Pattern: None, 'panels', 'cells', 'foil', 'grate', 'concrete', 'speckle', 'stripes'.
    PanelSize: (u, v) meters between panel lines. LineWidth: meters. LineDark: how dark lines are.
    Tone: how much panels vary in brightness. Wear: how much edges chip to WearColor.
    Dust: how much dust settles on it. Decals: whether decals print on it.
    Emission, Strength: glow color and strength (1 to 20).
    """

    Registry = {}

    def __init__(self, Name, Color, Metallic=0.0, Roughness=0.6, Pattern=None, PanelSize=(1.0, 1.0),
                 LineWidth=0.02, LineDark=0.45, Tone=0.05, Wear=0.0, WearColor=BARE_METAL, Dust=1.0,
                 Decals=False, Emission=None, Strength=0.0, Ao=1.0, Accent=None, Atlas=0, Density=1.0):
        self.Name = Name
        self.Atlas = Atlas
        self.Density = Density
        self.Color = Color
        self.Metallic = Metallic
        self.Roughness = Roughness
        self.Pattern = Pattern
        self.PanelSize = PanelSize
        self.LineWidth = LineWidth
        self.LineDark = LineDark
        self.Tone = Tone
        self.Wear = Wear
        self.WearColor = WearColor
        self.Dust = Dust
        self.Decals = Decals
        self.Emission = Emission
        self.Strength = Strength
        self.Ao = Ao
        self.Accent = Accent if Accent is not None else Color
        # A simpler level is built again with the same names, so it shares the full level's material
        self.Material = Mat.Registry[Name].Material if Name in Mat.Registry else bpy.data.materials.new(Name)
        Mat.Registry[Name] = self


# ---------------------------------------------------------------------------------------------
# Geometry: everything is made in world space; objects stay at the origin
# ---------------------------------------------------------------------------------------------

Parts = []

# The level of detail being built: 0 is the full asset; a simpler level drops the bevels, and each
# level halves the sides of round shapes again
Detail = 0


def DetailSides(Count, Least=4):
    """The number of sides a round shape of Count sides gets at the level being built."""
    return max(Least, Count >> Detail) if Count >= Least else Count


class Part:
    """One piece of geometry waiting to be joined: its object, its group, how to map its pattern."""

    def __init__(self, Object, Group, Mapping):
        self.Object = Object
        self.Group = Group
        self.Mapping = Mapping


def _Frame(Location=(0, 0, 0), Rotation=(0, 0, 0)):
    """Location and XYZ Euler rotation (degrees) as a matrix."""
    from mathutils import Euler
    R = Euler([math.radians(a) for a in Rotation], "XYZ").to_matrix().to_4x4()
    return Matrix.Translation(Vector(Location)) @ R


def MakeObject(Name, Bm, Materials, Group="Body", Mapping=("box",), Bevel=0.0, Segments=1,
               BevelAngle=35.0, Smooth=True, Frame=None, PresetUv=False, Away=None):
    """Turns a bmesh into an object part. Materials: list of Mat; faces use material_index.
    PresetUv lays the part into its atlas with its meter-based mapping instead of a projection.
    Away: a world point the faces should face away from, for open surfaces."""
    if Detail > 0:
        Bevel = 0.0
    if Frame is not None:
        bmesh.ops.transform(Bm, matrix=Frame, verts=Bm.verts)
    if Away is not None:
        for F in Bm.faces:
            F.normal_update()
            if (F.calc_center_median() - Vector(Away)).dot(F.normal) < 0:
                F.normal_flip()
    Mesh = bpy.data.meshes.new(Name)
    Bm.normal_update()
    Bm.to_mesh(Mesh)
    Bm.free()
    Object = bpy.data.objects.new(Name, Mesh)
    bpy.context.scene.collection.objects.link(Object)
    for M in Materials:
        Mesh.materials.append(M.Material)
    if Smooth:
        for Poly in Mesh.polygons:
            Poly.use_smooth = True
        # Sharp by angle so flat faces stay flat after the bevel
        Bm2 = bmesh.new()
        Bm2.from_mesh(Mesh)
        for Edge in Bm2.edges:
            if len(Edge.link_faces) == 2:
                Angle = Edge.calc_face_angle(0.0)
                Edge.smooth = Angle < math.radians(BevelAngle)
            else:
                Edge.smooth = False
        Bm2.to_mesh(Mesh)
        Bm2.free()
    if Bevel > 0.0:
        Mod = Object.modifiers.new("Bevel", "BEVEL")
        Mod.width = Bevel
        Mod.segments = Segments
        Mod.limit_method = "ANGLE"
        Mod.angle_limit = math.radians(BevelAngle)
        Mod.harden_normals = True
        Mod.miter_outer = "MITER_ARC"
        Mod.use_clamp_overlap = True
    Parts.append(Part(Object, Group, Mapping))
    Flag = Mesh.attributes.new("PresetUv", "INT", "FACE")
    Flag.data.foreach_set("value", [1 if PresetUv else 0] * len(Mesh.polygons))
    return Object


def BoxBm(Size, Center=(0, 0, 0), Taper=None):
    """A box bmesh. Taper: (sx, sy) scale of the top face."""
    Bm = bmesh.new()
    bmesh.ops.create_cube(Bm, size=1.0)
    for V in Bm.verts:
        if Taper is not None and V.co.z > 0:
            V.co.x *= Taper[0]
            V.co.y *= Taper[1]
        V.co = Vector((V.co.x * Size[0], V.co.y * Size[1], V.co.z * Size[2])) + Vector(Center)
    return Bm


def Box(Name, Size, Location=(0, 0, 0), Rotation=(0, 0, 0), Material=None, Group="Body", Bevel=0.02,
        Segments=1, Taper=None, Mapping=("box",), DeleteBottom=False, PresetUv=False):
    """A box centered on Location, turned by Rotation (degrees). Mapping ("local",) maps its
    pattern in its own axes, so turned boxes keep square panels."""
    Bm = BoxBm(Size, Taper=Taper)
    if DeleteBottom:
        bmesh.ops.delete(Bm, geom=[F for F in Bm.faces if F.normal.z < -0.9], context="FACES")
    Frame = _Frame(Location, Rotation)
    if Mapping[0] == "local":
        Rot = Frame.to_3x3()
        Mapping = ("plane", tuple(Frame @ Vector((-Size[0] / 2, -Size[1] / 2, 0))), tuple(Rot @ Vector((1, 0, 0))), tuple(Rot @ Vector((0, 1, 0))))
    return MakeObject(Name, Bm, [Material], Group, Mapping, Bevel, Segments, Frame=Frame, PresetUv=PresetUv)


def CylinderBm(Radius, Depth, Sides=24, Radius2=None, Caps=True):
    """A cylinder along Z from z=0 to z=Depth. Radius2: top radius for a cone."""
    Bm = bmesh.new()
    R2 = Radius if Radius2 is None else Radius2
    Bottom = []
    Top = []
    for i in range(Sides):
        A = 2.0 * math.pi * i / Sides
        Bottom.append(Bm.verts.new((Radius * math.cos(A), Radius * math.sin(A), 0.0)))
        Top.append(Bm.verts.new((R2 * math.cos(A), R2 * math.sin(A), Depth)))
    for i in range(Sides):
        j = (i + 1) % Sides
        Bm.faces.new((Bottom[i], Bottom[j], Top[j], Top[i]))
    if Caps:
        Bm.faces.new(list(reversed(Bottom)))
        Bm.faces.new(Top)
    return Bm


def Cylinder(Name, Radius, Depth, Location=(0, 0, 0), Rotation=(0, 0, 0), Material=None, Group="Body",
             Sides=24, Radius2=None, Bevel=0.0, Segments=1, Caps=True, Mapping=None):
    """A cylinder whose base center is at Location, its axis along the turned Z."""
    Bm = CylinderBm(Radius, Depth, DetailSides(Sides), Radius2, Caps)
    Frame = _Frame(Location, Rotation)
    Axis = (Frame.to_3x3() @ Vector((0, 0, 1))).normalized()
    if Mapping is None:
        Mapping = ("cyl", tuple(Location), tuple(Axis), Radius)
    return MakeObject(Name, Bm, [Material], Group, Mapping, Bevel, Segments, Frame=Frame)


def LatheBm(Profile, Sides=24, Arc=360.0, Start=0.0, CapEnds=False):
    """Spins (radius, z) points around Z. Points at radius 0 become poles. An Arc under 360
    degrees starts at Start degrees; CapEnds closes the two cut ends with the profile shape."""
    Bm = bmesh.new()
    Wrap = Arc >= 360.0
    Steps = Sides if Wrap else Sides + 1
    Rings = []
    for R, Z in Profile:
        Ring = []
        Count = 1 if R < 1e-6 else Steps
        for i in range(Count):
            A = math.radians(Start + Arc * i / Sides)
            Ring.append(Bm.verts.new((R * math.cos(A), R * math.sin(A), Z)))
        Rings.append(Ring)
    for k in range(len(Rings) - 1):
        A, B = Rings[k], Rings[k + 1]
        for i in range(Sides):
            i2 = (i + 1) % Steps if Wrap else i + 1
            if len(A) == 1 and len(B) == 1:
                continue
            if len(A) == 1:
                Bm.faces.new((A[0], B[i], B[i2]))
            elif len(B) == 1:
                Bm.faces.new((A[i], B[0], A[i2]))
            else:
                Bm.faces.new((A[i], A[i2], B[i2], B[i]))
    if CapEnds and not Wrap:
        Bm.faces.new([Ring[0] for Ring in Rings])
        Bm.faces.new([Ring[-1] for Ring in Rings])
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    return Bm


def Lathe(Name, Profile, Location=(0, 0, 0), Rotation=(0, 0, 0), Material=None, Group="Body", Sides=24,
          Bevel=0.0, Segments=1, Mapping=None, BevelAngle=35.0, Arc=360.0, Start=0.0, CapEnds=False, Pieces=1, Away=None):
    """A turned shape: Profile is (radius, z) from bottom to top, around the turned Z. Pieces
    splits a full turn into separate arcs, so large flat rings pack tightly in the atlas."""
    Sides = DetailSides(Sides, max(4, Pieces))
    if Pieces > 1:
        Bm = bmesh.new()
        for k in range(Pieces):
            Piece = LatheBm(Profile, max(1, Sides // Pieces), Arc / Pieces, Start + k * Arc / Pieces, CapEnds and Arc < 360.0)
            Temp = bpy.data.meshes.new("LathePiece")
            Piece.to_mesh(Temp)
            Piece.free()
            Bm.from_mesh(Temp)
            bpy.data.meshes.remove(Temp)
    else:
        Bm = LatheBm(Profile, Sides, Arc, Start, CapEnds)
    Frame = _Frame(Location, Rotation)
    Axis = (Frame.to_3x3() @ Vector((0, 0, 1))).normalized()
    if Mapping is None:
        Mapping = ("cyl", tuple(Location), tuple(Axis), max(P[0] for P in Profile))
    return MakeObject(Name, Bm, [Material], Group, Mapping, Bevel, Segments, BevelAngle=BevelAngle, Frame=Frame, Away=Away)


def Tube(Name, Points, Radius, Material=None, Group="Body", Sides=8, Caps=True):
    """A round tube along a polyline of world points, for pipes, rails and cables."""
    Sides = DetailSides(Sides)
    Bm = bmesh.new()
    P = [Vector(p) for p in Points]
    Rings = []
    Prev = None
    for k, C in enumerate(P):
        if k == 0:
            T = (P[1] - P[0]).normalized()
        elif k == len(P) - 1:
            T = (P[-1] - P[-2]).normalized()
        else:
            T = ((P[k] - P[k - 1]).normalized() + (P[k + 1] - P[k]).normalized()).normalized()
        if Prev is None:
            Ref = Vector((0, 0, 1)) if abs(T.z) < 0.9 else Vector((1, 0, 0))
            N = T.cross(Ref).normalized()
        else:
            N = (Prev - T * Prev.dot(T)).normalized()
        B = T.cross(N).normalized()
        Prev = N
        Scale = 1.0
        if 0 < k < len(P) - 1:
            D = (P[k] - P[k - 1]).normalized()
            Scale = 1.0 / max(0.4, D.dot(T))
        Ring = []
        for i in range(Sides):
            A = 2.0 * math.pi * i / Sides
            Off = N * math.cos(A) * Radius + B * math.sin(A) * Radius
            # Stretch the ring in the bend plane so the tube keeps its thickness at a miter
            if Scale != 1.0:
                D = (P[k] - P[k - 1]).normalized()
                Bend = (D - T * D.dot(T))
                if Bend.length > 1e-5:
                    Bend.normalize()
                    Off = Off + Bend * Off.dot(Bend) * (Scale - 1.0)
            Ring.append(Bm.verts.new(C + Off))
        Rings.append(Ring)
    for k in range(len(Rings) - 1):
        for i in range(Sides):
            j = (i + 1) % Sides
            Bm.faces.new((Rings[k][i], Rings[k][j], Rings[k + 1][j], Rings[k + 1][i]))
    if Caps:
        Bm.faces.new(list(reversed(Rings[0])))
        Bm.faces.new(Rings[-1])
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    Length = sum((P[k + 1] - P[k]).length for k in range(len(P) - 1))
    return MakeObject(Name, Bm, [Material], Group, ("box",), 0.0, BevelAngle=50.0)


def Strut(Name, A, B, Radius, Material=None, Group="Body", Sides=8):
    """A straight round bar between two points."""
    return Tube(Name, [A, B], Radius, Material, Group, Sides)


def BeamBm(A, B, Width, Height, Up=(0, 0, 1)):
    """A rectangular beam bmesh between two points."""
    A, B = Vector(A), Vector(B)
    T = (B - A).normalized()
    U = Vector(Up)
    if abs(T.dot(U)) > 0.95:
        U = Vector((1, 0, 0))
    S = T.cross(U).normalized()
    U = S.cross(T).normalized()
    Bm = bmesh.new()
    Corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    Ra = [Bm.verts.new(A + S * cx * Width * 0.5 + U * cy * Height * 0.5) for cx, cy in Corners]
    Rb = [Bm.verts.new(B + S * cx * Width * 0.5 + U * cy * Height * 0.5) for cx, cy in Corners]
    for i in range(4):
        j = (i + 1) % 4
        Bm.faces.new((Ra[i], Ra[j], Rb[j], Rb[i]))
    Bm.faces.new(list(reversed(Ra)))
    Bm.faces.new(Rb)
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    return Bm


def Beam(Name, A, B, Width, Height, Material=None, Group="Body", Bevel=0.01, Up=(0, 0, 1)):
    """A rectangular beam between two points."""
    return MakeObject(Name, BeamBm(A, B, Width, Height, Up), [Material], Group, ("box",), Bevel)


def ExtrudeBm(Outline, Depth, Holes=()):
    """A flat outline (list of (x, y)) extruded along Z from 0 to Depth."""
    Bm = bmesh.new()
    Bottom = [Bm.verts.new((x, y, 0.0)) for x, y in Outline]
    Face = Bm.faces.new(Bottom)
    Res = bmesh.ops.extrude_face_region(Bm, geom=[Face])
    Top = [e for e in Res["geom"] if isinstance(e, bmesh.types.BMVert)]
    for V in Top:
        V.co.z = Depth
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    return Bm


def Extrude(Name, Outline, Depth, Location=(0, 0, 0), Rotation=(0, 0, 0), Material=None, Group="Body",
            Bevel=0.0, Segments=1):
    """A flat outline extruded along the turned Z."""
    Bm = ExtrudeBm(Outline, Depth)
    return MakeObject(Name, Bm, [Material], Group, ("box",), Bevel, Segments, Frame=_Frame(Location, Rotation))


def FrameBm(Width, Height, Border, Depth, Corner=0.0):
    """A rectangular ring in the XZ plane, Depth thick along Y (front at -Depth/2): window and door frames.
    Corner cuts the outer and inner corners at 45 degrees."""
    Bm = bmesh.new()

    def Rect(W, H, C):
        w, h = W * 0.5, H * 0.5
        if C <= 0.0:
            return [(-w, -h), (w, -h), (w, h), (-w, h)]
        return [(-w + C, -h), (w - C, -h), (w, -h + C), (w, h - C), (w - C, h), (-w + C, h), (-w, h - C), (-w, -h + C)]

    Outer = Rect(Width, Height, Corner)
    Inner = Rect(Width - 2 * Border, Height - 2 * Border, max(0.0, Corner - Border * 0.4) if Corner > 0 else 0.0)
    Rings = []
    for Y in (-Depth * 0.5, Depth * 0.5):
        Rings.append([Bm.verts.new((x, Y, z)) for x, z in Outer])
        Rings.append([Bm.verts.new((x, Y, z)) for x, z in Inner])
    Of, If, Ob, Ib = Rings
    n = len(Outer)
    for i in range(n):
        j = (i + 1) % n
        Bm.faces.new((Of[i], Of[j], If[j], If[i]))
        Bm.faces.new((Ob[j], Ob[i], Ib[i], Ib[j]))
        Bm.faces.new((Of[j], Of[i], Ob[i], Ob[j]))
        Bm.faces.new((If[i], If[j], Ib[j], Ib[i]))
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    # Cut the ring at its corners into separate bars, so the atlas has no hollow islands
    Corners = set()
    for i in range(n):
        for A, B in ((Of[i], If[i]), (Ob[i], Ib[i]), (Of[i], Ob[i]), (If[i], Ib[i])):
            for E in A.link_edges:
                if E.other_vert(A) == B:
                    Corners.add(E)
    bmesh.ops.split_edges(Bm, edges=list(Corners))
    return Bm


def Frame(Name, Width, Height, Border, Depth, Location=(0, 0, 0), Rotation=(0, 0, 0), Material=None,
          Group="Body", Bevel=0.01, Corner=0.0):
    """A window or door frame facing -Y once turned by Rotation."""
    return MakeObject(Name, FrameBm(Width, Height, Border, Depth, Corner), [Material], Group, ("box",), Bevel,
                      Frame=_Frame(Location, Rotation))


def Copy(Object, Name, Matrix4):
    """A full copy of a part, moved by Matrix4 (applied in world space)."""
    Source = next(P for P in Parts if P.Object == Object)
    New = Object.copy()
    New.data = Object.data.copy()
    New.name = Name
    New.data.name = Name
    New.data.transform(Matrix4)
    for Mod in New.modifiers:
        pass
    bpy.context.scene.collection.objects.link(New)
    Mapping = Source.Mapping
    if Mapping[0] == "cyl":
        Center = Matrix4 @ Vector(Mapping[1])
        Axis = (Matrix4.to_3x3() @ Vector(Mapping[2])).normalized()
        Mapping = ("cyl", tuple(Center), tuple(Axis), Mapping[3])
    Parts.append(Part(New, Source.Group, Mapping))
    return New


def Mirror(Object, Name, Axis="X"):
    """A mirrored copy across the world plane through the origin."""
    S = {"X": (-1, 1, 1), "Y": (1, -1, 1)}[Axis]
    M = Matrix.Diagonal((S[0], S[1], S[2], 1.0))
    New = Copy(Object, Name, M)
    New.data.flip_normals()
    return New


# ---------------------------------------------------------------------------------------------
# Lamps and collision: exported beside the meshes, read by the engine by node type and name
# ---------------------------------------------------------------------------------------------

Lights = []
Collisions = []


def Lamp(Name, Location, Direction=(0, 0, -1), Candela=100.0, Color=(1.0, 1.0, 1.0), Cone=None, Blend=0.4):
    """A lamp the engine lights with the asset: a point light, or with Cone (degrees across) a spot
    light shining along Direction. Candela is its intensity; the exporter writes it as is."""
    if Detail > 0:
        return None
    Data = bpy.data.lights.new(Name, "SPOT" if Cone is not None else "POINT")
    Data.energy = Candela
    Data.color = Color
    Data.shadow_soft_size = 0.0
    if Cone is not None:
        Data.spot_size = math.radians(Cone)
        Data.spot_blend = Blend
    Object = bpy.data.objects.new(Name, Data)
    Object.location = Vector(Location)
    Object.rotation_euler = Vector(Direction).normalized().to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(Object)
    Lights.append(Object)
    return Object


def _CollisionObject(Name, Bm, Frame):
    """Links a collision shape made from Bm at Frame; simpler levels share the full level's shapes."""
    if Detail > 0:
        Bm.free()
        return None
    Mesh = bpy.data.meshes.new(Name)
    Bm.to_mesh(Mesh)
    Bm.free()
    Object = bpy.data.objects.new(Name, Mesh)
    Object.matrix_world = Frame
    Object.hide_render = True
    bpy.context.scene.collection.objects.link(Object)
    Collisions.append(Object)
    return Object


def CollisionBox(Name, Size, Location=(0, 0, 0), Rotation=(0, 0, 0)):
    """A box the engine collides on, Size meters, never drawn (a COL_Box_ node)."""
    return _CollisionObject("COL_Box_" + Name, BoxBm(Size), _Frame(Location, Rotation))


def CollisionHull(Name, Points):
    """The convex hull of Points (world meters) as a shape the engine collides on, never drawn (a COL_Hull_ node)."""
    Bm = bmesh.new()
    for P in Points:
        Bm.verts.new(P)
    Hull = bmesh.ops.convex_hull(Bm, input=Bm.verts)
    bmesh.ops.delete(Bm, geom=[V for V in Hull["geom_interior"] if isinstance(V, bmesh.types.BMVert)], context="VERTS")
    return _CollisionObject("COL_Hull_" + Name, Bm, Matrix.Identity(4))


def Translate(x, y, z):
    return Matrix.Translation(Vector((x, y, z)))


def RotateZ(Degrees, Pivot=(0, 0, 0)):
    P = Vector(Pivot)
    return Matrix.Translation(P) @ Matrix.Rotation(math.radians(Degrees), 4, "Z") @ Matrix.Translation(-P)


def RotateX(Degrees, Pivot=(0, 0, 0)):
    P = Vector(Pivot)
    return Matrix.Translation(P) @ Matrix.Rotation(math.radians(Degrees), 4, "X") @ Matrix.Translation(-P)


def RotateY(Degrees, Pivot=(0, 0, 0)):
    P = Vector(Pivot)
    return Matrix.Translation(P) @ Matrix.Rotation(math.radians(Degrees), 4, "Y") @ Matrix.Translation(-P)


# ---------------------------------------------------------------------------------------------
# Decals: images projected onto the surface during the bake
# ---------------------------------------------------------------------------------------------

Decals = []


class Decal:
    """An image projected along -Normal onto painted surfaces within Depth of Location."""

    def __init__(self, Image, Location, Normal, Size, Up=(0, 0, 1), Depth=0.15):
        # Decals are baked into the atlas once, at the full level
        self.Empty = None
        if Detail > 0:
            return
        N = Vector(Normal).normalized()
        U = Vector(Up)
        U = (U - N * U.dot(N)).normalized()
        X = U.cross(N).normalized()
        M = Matrix.Identity(4)
        M.col[0] = (X.x, X.y, X.z, 0)
        M.col[1] = (U.x, U.y, U.z, 0)
        M.col[2] = (N.x, N.y, N.z, 0)
        M.col[3] = (Location[0], Location[1], Location[2], 1)
        Empty = bpy.data.objects.new("Decal_%d" % len(Decals), None)
        Empty.matrix_world = M
        bpy.context.scene.collection.objects.link(Empty)
        self.Empty = Empty
        self.Image = Image
        self.Size = Size
        self.Normal = tuple(N)
        self.Depth = Depth
        Decals.append(self)


# A 4 by 6 stroke font made for these markings: strokes are polylines on the glyph grid
Glyphs = {
    "A": [[(0, 0), (0, 4), (2, 6), (4, 4), (4, 0)], [(0, 2.6), (4, 2.6)]],
    "B": [[(0, 0), (0, 6), (3, 6), (4, 5), (4, 4), (3, 3), (0, 3)], [(3, 3), (4, 2), (4, 1), (3, 0), (0, 0)]],
    "C": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3, 0), (4, 1)]],
    "D": [[(0, 0), (0, 6), (3, 6), (4, 5), (4, 1), (3, 0), (0, 0)]],
    "E": [[(4, 6), (0, 6), (0, 0), (4, 0)], [(0, 3), (3, 3)]],
    "F": [[(4, 6), (0, 6), (0, 0)], [(0, 3), (3, 3)]],
    "G": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3, 0), (4, 1), (4, 3), (2, 3)]],
    "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3), (4, 3)]],
    "I": [[(1, 6), (3, 6)], [(2, 6), (2, 0)], [(1, 0), (3, 0)]],
    "J": [[(4, 6), (4, 1), (3, 0), (1, 0), (0, 1)]],
    "K": [[(0, 0), (0, 6)], [(4, 6), (0, 2)], [(1.4, 3.4), (4, 0)]],
    "L": [[(0, 6), (0, 0), (4, 0)]],
    "M": [[(0, 0), (0, 6), (2, 3), (4, 6), (4, 0)]],
    "N": [[(0, 0), (0, 6), (4, 0), (4, 6)]],
    "O": [[(1, 0), (0, 1), (0, 5), (1, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1, 0)]],
    "P": [[(0, 0), (0, 6), (3, 6), (4, 5), (4, 4), (3, 3), (0, 3)]],
    "Q": [[(1, 0), (0, 1), (0, 5), (1, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1, 0)], [(2.5, 1.5), (4, 0)]],
    "R": [[(0, 0), (0, 6), (3, 6), (4, 5), (4, 4), (3, 3), (0, 3)], [(2, 3), (4, 0)]],
    "S": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 4), (1, 3), (3, 3), (4, 2), (4, 1), (3, 0), (1, 0), (0, 1)]],
    "T": [[(0, 6), (4, 6)], [(2, 6), (2, 0)]],
    "U": [[(0, 6), (0, 1), (1, 0), (3, 0), (4, 1), (4, 6)]],
    "V": [[(0, 6), (2, 0), (4, 6)]],
    "W": [[(0, 6), (1, 0), (2, 3), (3, 0), (4, 6)]],
    "X": [[(0, 0), (4, 6)], [(0, 6), (4, 0)]],
    "Y": [[(0, 6), (2, 3), (4, 6)], [(2, 3), (2, 0)]],
    "Z": [[(0, 6), (4, 6), (0, 0), (4, 0)]],
    "0": [[(1, 0), (0, 1), (0, 5), (1, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1, 0)], [(1.2, 1.5), (2.8, 4.5)]],
    "1": [[(0.8, 4.8), (2, 6), (2, 0)], [(0.8, 0), (3.2, 0)]],
    "2": [[(0, 5), (1, 6), (3, 6), (4, 5), (4, 4), (0, 0), (4, 0)]],
    "3": [[(0, 5), (1, 6), (3, 6), (4, 5), (4, 4), (3, 3), (4, 2), (4, 1), (3, 0), (1, 0), (0, 1)], [(1.2, 3), (3, 3)]],
    "4": [[(3, 0), (3, 6), (0, 2), (4, 2)]],
    "5": [[(4, 6), (0, 6), (0, 3.4), (3, 3.4), (4, 2.4), (4, 1), (3, 0), (0, 0)]],
    "6": [[(4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2), (3, 3), (0, 3)]],
    "7": [[(0, 6), (4, 6), (1.2, 0)]],
    "8": [[(1, 3), (0, 4), (0, 5), (1, 6), (3, 6), (4, 5), (4, 4), (3, 3), (1, 3), (0, 2), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2), (3, 3)]],
    "9": [[(0, 1), (1, 0), (3, 0), (4, 1), (4, 5), (3, 6), (1, 6), (0, 5), (0, 4), (1, 3), (4, 3)]],
    "-": [[(0.8, 3), (3.2, 3)]],
    "/": [[(0, 0), (4, 6)]],
    ".": [[(2, 0), (2, 0.2)]],
    ">": [[(0.5, 6), (3.5, 3), (0.5, 0)]],
    "+": [[(2, 1), (2, 5)], [(0, 3), (4, 3)]],
    " ": [],
}


def _Segments(Canvas, Lines, Color, Thickness):
    """Paints thick line segments into an RGBA float canvas (pixel coordinates, y up)."""
    H, W = Canvas.shape[:2]
    for (x0, y0), (x1, y1) in Lines:
        Pad = Thickness + 2
        xa, xb = int(max(0, min(x0, x1) - Pad)), int(min(W, max(x0, x1) + Pad + 1))
        ya, yb = int(max(0, min(y0, y1) - Pad)), int(min(H, max(y0, y1) + Pad + 1))
        if xa >= xb or ya >= yb:
            continue
        Y, X = np.mgrid[ya:yb, xa:xb].astype(np.float32)
        Dx, Dy = x1 - x0, y1 - y0
        L2 = max(Dx * Dx + Dy * Dy, 1e-6)
        T = np.clip(((X - x0) * Dx + (Y - y0) * Dy) / L2, 0, 1)
        D = np.hypot(X - (x0 + T * Dx), Y - (y0 + T * Dy))
        A = np.clip(Thickness * 0.5 - D + 0.5, 0, 1)
        Region = Canvas[ya:yb, xa:xb]
        for c in range(3):
            Region[..., c] = Region[..., c] * (1 - A) + Color[c] * A
        Region[..., 3] = np.maximum(Region[..., 3], A)


def TextLines(Text, X, Y, Height, Spacing=1.45):
    """Line segments in pixels for a text whose bottom-left corner is at (X, Y)."""
    Unit = Height / 6.0
    Lines = []
    Cursor = X
    for Char in Text.upper():
        for Stroke in Glyphs.get(Char, []):
            for k in range(len(Stroke) - 1):
                a, b = Stroke[k], Stroke[k + 1]
                Lines.append(((Cursor + a[0] * Unit, Y + a[1] * Unit), (Cursor + b[0] * Unit, Y + b[1] * Unit)))
        Cursor += 4 * Unit * Spacing
    return Lines, Cursor - X - 4 * Unit * (Spacing - 1)


def NewCanvas(Width, Height):
    return np.zeros((Height, Width, 4), dtype=np.float32)


def PaintText(Canvas, Text, X, Y, Height, Color, Weight=0.16, Center=False):
    Lines, Width = TextLines(Text, 0, 0, Height)
    if Center:
        X = X - Width * 0.5
    Lines = [((a[0] + X, a[1] + Y), (b[0] + X, b[1] + Y)) for a, b in Lines]
    _Segments(Canvas, Lines, Color, Height * Weight)


def PaintRect(Canvas, x0, y0, x1, y1, Color, Alpha=1.0):
    H, W = Canvas.shape[:2]
    xa, xb = int(max(0, x0)), int(min(W, x1))
    ya, yb = int(max(0, y0)), int(min(H, y1))
    Canvas[ya:yb, xa:xb, :3] = Canvas[ya:yb, xa:xb, :3] * (1 - Alpha) + np.array(Color[:3]) * Alpha
    Canvas[ya:yb, xa:xb, 3] = np.maximum(Canvas[ya:yb, xa:xb, 3], Alpha)


def PaintLines(Canvas, Lines, Color, Thickness):
    _Segments(Canvas, Lines, Color, Thickness)


def PaintStripes(Canvas, x0, y0, x1, y1, ColorA, ColorB, Period, Angle=45.0):
    """Diagonal hazard stripes inside a rectangle."""
    H, W = Canvas.shape[:2]
    xa, xb = int(max(0, x0)), int(min(W, x1))
    ya, yb = int(max(0, y0)), int(min(H, y1))
    Y, X = np.mgrid[ya:yb, xa:xb].astype(np.float32)
    S = math.sin(math.radians(Angle))
    C = math.cos(math.radians(Angle))
    Phase = ((X * C + Y * S) / Period) % 1.0
    A = np.clip((np.abs(Phase - 0.5) - 0.25) * Period + 0.5, 0, 1)[..., None]
    Region = Canvas[ya:yb, xa:xb]
    Region[..., :3] = np.array(ColorA) * A + np.array(ColorB) * (1 - A)
    Region[..., 3] = 1.0


def PaintRing(Canvas, Cx, Cy, Radius, Width, Color, Dashes=0, DashFill=0.5):
    H, W = Canvas.shape[:2]
    Y, X = np.mgrid[0:H, 0:W].astype(np.float32)
    D = np.hypot(X - Cx, Y - Cy)
    A = np.clip(Width * 0.5 - np.abs(D - Radius) + 0.5, 0, 1)
    if Dashes > 0:
        T = (np.arctan2(Y - Cy, X - Cx) / (2 * math.pi) * Dashes) % 1.0
        A = A * (T < DashFill)
    for c in range(3):
        Canvas[..., c] = Canvas[..., c] * (1 - A) + Color[c] * A
    Canvas[..., 3] = np.maximum(Canvas[..., 3], A)


def CanvasImage(Name, Canvas):
    """A Blender image from an RGBA float canvas whose colors are linear."""
    H, W = Canvas.shape[:2]
    Image = bpy.data.images.new(Name, W, H, alpha=True, float_buffer=True)
    Image.colorspace_settings.name = "Linear Rec.709"
    Image.pixels.foreach_set(Canvas.astype(np.float32).ravel())
    Image.pack()
    return Image


def TextDecal(Name, Text, Color, Location, Normal, Height, Up=(0, 0, 1), Depth=0.15, Weight=0.16):
    """A line of stencil text projected onto the surface; Height in meters."""
    Px = 96
    Lines, Width = TextLines(Text, 0, 0, Px)
    W = int(Width + Px * 0.6)
    Canvas = NewCanvas(W, int(Px * 1.6))
    PaintText(Canvas, Text, Px * 0.3, Px * 0.3, Px, Color, Weight)
    Image = CanvasImage(Name, Canvas)
    Scale = Height / Px
    return Decal(Image, Location, Normal, (W * Scale, Canvas.shape[0] * Scale), Up, Depth)


def ImageDecal(Name, Canvas, Location, Normal, Size, Up=(0, 0, 1), Depth=0.15):
    return Decal(CanvasImage(Name, Canvas), Location, Normal, Size, Up, Depth)


# ---------------------------------------------------------------------------------------------
# Bake shader: builds the full base color of a material as an emission
# ---------------------------------------------------------------------------------------------

class Graph:
    """Small helper to wire shader nodes."""

    def __init__(self, Tree):
        self.Tree = Tree
        self.Nodes = Tree.nodes
        self.Links = Tree.links

    def Node(self, Type, **Props):
        N = self.Nodes.new(Type)
        for K, V in Props.items():
            setattr(N, K, V)
        return N

    def Wire(self, Socket, Target):
        if isinstance(Socket, (int, float)):
            Target.default_value = Socket
        elif isinstance(Socket, (tuple, list)):
            V = list(Socket)
            if len(Target.default_value) == 4 and len(V) == 3:
                V.append(1.0)
            Target.default_value = V
        else:
            self.Links.new(Socket, Target)

    def Math(self, Op, A, B=0.0, C=0.0, Clamp=False):
        N = self.Node("ShaderNodeMath", operation=Op, use_clamp=Clamp)
        self.Wire(A, N.inputs[0])
        self.Wire(B, N.inputs[1])
        self.Wire(C, N.inputs[2])
        return N.outputs[0]

    def Vec(self, Op, A, B=(0, 0, 0), Scale=None):
        N = self.Node("ShaderNodeVectorMath", operation=Op)
        self.Wire(A, N.inputs[0])
        self.Wire(B, N.inputs[1])
        if Scale is not None:
            self.Wire(Scale, N.inputs[3])
        return N.outputs["Value"] if Op in ("DOT_PRODUCT", "LENGTH", "DISTANCE") else N.outputs["Vector"]

    def Mix(self, Factor, A, B, Blend="MIX"):
        N = self.Node("ShaderNodeMix", data_type="RGBA", blend_type=Blend)
        Inputs = {S.identifier: S for S in N.inputs}
        self.Wire(Factor, Inputs["Factor_Float"])
        self.Wire(A, Inputs["A_Color"])
        self.Wire(B, Inputs["B_Color"])
        return next(S for S in N.outputs if S.identifier == "Result_Color")

    def Separate(self, V):
        N = self.Node("ShaderNodeSeparateXYZ")
        self.Wire(V, N.inputs[0])
        return N.outputs[0], N.outputs[1], N.outputs[2]

    def Combine(self, X, Y, Z):
        N = self.Node("ShaderNodeCombineXYZ")
        self.Wire(X, N.inputs[0])
        self.Wire(Y, N.inputs[1])
        self.Wire(Z, N.inputs[2])
        return N.outputs[0]

    def Noise(self, Vector, Scale, Detail=4.0, Roughness=0.55):
        N = self.Node("ShaderNodeTexNoise")
        self.Wire(Vector, N.inputs["Vector"])
        N.inputs["Scale"].default_value = Scale
        N.inputs["Detail"].default_value = Detail
        N.inputs["Roughness"].default_value = Roughness
        return N.outputs["Fac"]

    def White(self, Vector):
        N = self.Node("ShaderNodeTexWhiteNoise", noise_dimensions="3D")
        self.Wire(Vector, N.inputs["Vector"])
        return N.outputs["Value"]

    def Smooth(self, Value, Low, High):
        N = self.Node("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
        self.Wire(Value, N.inputs[0])
        N.inputs[1].default_value = Low
        N.inputs[2].default_value = High
        N.inputs[3].default_value = 0.0
        N.inputs[4].default_value = 1.0
        return N.outputs[0]


def _LineMask(G, Coord, Size, Width):
    """1 on panel lines of a grid with cells Size meters wide, lines Width meters wide."""
    Cell = G.Math("FLOORED_MODULO", Coord, Size)
    Dist = G.Math("MINIMUM", Cell, G.Math("SUBTRACT", Size, Cell))
    return G.Math("SUBTRACT", 1.0, G.Smooth(Dist, Width * 0.35, Width * 0.75))


def _BakeTree(M, Target, Channel="Color"):
    """Replaces the material's nodes with a bake into Target: Channel 'Color' bakes the base color,
    'Data' the roughness (green) and metalness (blue), 'Normal' the panel lines, crinkles and chips
    as a tangent-space normal map."""
    Material = M.Material
    Material.use_nodes = True
    Tree = Material.node_tree
    Tree.nodes.clear()
    G = Graph(Tree)
    Out = G.Node("ShaderNodeOutputMaterial")
    Emit = G.Node("ShaderNodeEmission")
    G.Wire(Emit.outputs[0], Out.inputs["Surface"])
    Img = G.Node("ShaderNodeTexImage")
    Img.image = Target
    Tree.nodes.active = Img

    Geo = G.Node("ShaderNodeNewGeometry")
    Pos = Geo.outputs["Position"]
    Nrm = Geo.outputs["Normal"]
    Px, Py, Pz = G.Separate(Pos)
    Nx, Ny, Nz = G.Separate(Nrm)
    UvNode = G.Node("ShaderNodeUVMap", uv_map="Pattern")
    U, V, _ = G.Separate(UvNode.outputs[0])

    Color = M.Color
    Base = Color
    # What the other channels need from the color's masks, and a height for the normals
    Lines = None
    WearMask = None
    DustMask = None
    Height = None

    # Panels: lines between plates, each plate a slightly different tone
    if M.Pattern in ("panels", "foil", "cells", "grate", "concrete", "stripes", "speckle"):
        CellU = G.Math("FLOOR", G.Math("DIVIDE", U, M.PanelSize[0]))
        CellV = G.Math("FLOOR", G.Math("DIVIDE", V, M.PanelSize[1]))
        Hash = G.White(G.Combine(CellU, CellV, G.Math("FLOOR", G.Math("MULTIPLY", Px, 0.01))))
        Tone = G.Math("ADD", 1.0 - M.Tone, G.Math("MULTIPLY", Hash, 2.0 * M.Tone))
        Base = G.Mix(1.0, Color, G.Combine(Tone, Tone, Tone), "MULTIPLY")
        if M.Pattern == "stripes":
            # Alternating color bands across U (hazard stripes on rails and posts)
            Band = G.Math("FLOORED_MODULO", G.Math("ADD", U, V), M.PanelSize[0] * 2.0)
            IsB = G.Math("GREATER_THAN", Band, M.PanelSize[0])
            Base = G.Mix(IsB, Base, M.Accent)
        if M.Pattern in ("panels", "foil", "cells", "stripes"):
            Lines = G.Math("MAXIMUM", _LineMask(G, U, M.PanelSize[0], M.LineWidth), _LineMask(G, V, M.PanelSize[1], M.LineWidth))
            Base = G.Mix(G.Math("MULTIPLY", Lines, M.LineDark), Base, (0.0, 0.0, 0.0))
            Height = G.Math("MULTIPLY", Lines, -1.0)
        if M.Pattern == "foil":
            # Crinkled foil: bright and dark wrinkles
            UvW = G.Combine(U, V, G.Math("MULTIPLY", Pz, 0.3))
            Crinkle = G.Noise(UvW, 9.0, 6.0, 0.7)
            Crinkle2 = G.Noise(UvW, 38.0, 3.0, 0.6)
            Shade = G.Math("ADD", G.Math("MULTIPLY", Crinkle, 0.9), G.Math("MULTIPLY", Crinkle2, 0.5))
            Shade = G.Math("ADD", Shade, 0.25)
            Base = G.Mix(1.0, Base, G.Combine(Shade, Shade, Shade), "MULTIPLY")
            Height = G.Math("ADD", Height, G.Math("MULTIPLY", Shade, 0.6))
        if M.Pattern == "cells":
            # Solar cells: dark blue cells, thin silver fingers, white gaps between cells
            Gap = G.Math("MAXIMUM", _LineMask(G, U, M.PanelSize[0], 0.006), _LineMask(G, V, M.PanelSize[1], 0.006))
            Finger = _LineMask(G, U, M.PanelSize[0] / 3.0, 0.0025)
            Sheen = G.Noise(G.Combine(U, V, 0.0), 0.8, 2.0, 0.5)
            CellColor = G.Mix(Sheen, Color, M.Accent)
            Base = G.Mix(G.Math("MULTIPLY", Finger, 0.6), CellColor, (0.12, 0.13, 0.15))
            Base = G.Mix(Gap, Base, (0.35, 0.36, 0.38))
        if M.Pattern == "grate":
            Slots = _LineMask(G, U, M.PanelSize[0], M.LineWidth)
            Base = G.Mix(Slots, Base, (0.01, 0.01, 0.01))
        if M.Pattern in ("concrete", "speckle"):
            Big = G.Noise(G.Combine(U, V, 0.0), 0.35, 5.0, 0.6)
            Fine = G.Noise(G.Combine(U, V, 0.0), 14.0, 3.0, 0.7)
            Shade = G.Math("ADD", 0.72, G.Math("ADD", G.Math("MULTIPLY", Big, 0.45), G.Math("MULTIPLY", Fine, 0.25)))
            Base = G.Mix(1.0, Base, G.Combine(Shade, Shade, Shade), "MULTIPLY")
            Height = G.Math("MULTIPLY", Fine, 0.5)
            if M.Pattern == "concrete":
                Lines = G.Math("MAXIMUM", _LineMask(G, U, M.PanelSize[0], M.LineWidth), _LineMask(G, V, M.PanelSize[1], M.LineWidth))
                Base = G.Mix(G.Math("MULTIPLY", Lines, M.LineDark), Base, (0.0, 0.0, 0.0))
                Height = G.Math("SUBTRACT", Height, Lines)
    else:
        Base = Color

    # Decals printed on painted surfaces
    if M.Decals:
        for D in Decals:
            Tc = G.Node("ShaderNodeTexCoord")
            Tc.object = D.Empty
            Lx, Ly, Lz = G.Separate(Tc.outputs["Object"])
            Su = G.Math("ADD", G.Math("DIVIDE", Lx, D.Size[0]), 0.5)
            Sv = G.Math("ADD", G.Math("DIVIDE", Ly, D.Size[1]), 0.5)
            DImg = G.Node("ShaderNodeTexImage", extension="CLIP", interpolation="Linear")
            DImg.image = D.Image
            G.Wire(G.Combine(Su, Sv, 0.0), DImg.inputs[0])
            Facing = G.Vec("DOT_PRODUCT", Nrm, D.Normal)
            Within = G.Math("LESS_THAN", G.Math("ABSOLUTE", Lz), D.Depth)
            Mask = G.Math("MULTIPLY", DImg.outputs["Alpha"], G.Math("MULTIPLY", Within, G.Smooth(Facing, 0.35, 0.6)))
            Base = G.Mix(Mask, Base, DImg.outputs["Color"])

    # Worn edges: the bevel node's rounded normal leaves the true normal near edges
    if M.Wear > 0.0:
        Bevel = G.Node("ShaderNodeBevel", samples=8)
        Bevel.inputs["Radius"].default_value = 0.035
        Edge = G.Math("SUBTRACT", 1.0, G.Vec("DOT_PRODUCT", Bevel.outputs[0], Nrm))
        Edge = G.Smooth(Edge, 0.004, 0.05)
        Chips = G.Noise(Pos, 6.0, 8.0, 0.7)
        Chips = G.Smooth(G.Math("ADD", Chips, G.Math("MULTIPLY", Edge, 0.5)), 0.78 - 0.18 * M.Wear, 0.84 - 0.18 * M.Wear)
        Scuff = G.Smooth(G.Noise(Pos, 2.5, 6.0, 0.65), 0.66, 0.78)
        WearMask = G.Math("MAXIMUM", G.Math("MULTIPLY", Edge, Chips), G.Math("MULTIPLY", Scuff, 0.18 * M.Wear))
        Base = G.Mix(WearMask, Base, M.WearColor)
        # A chip sits a little below the paint around it
        Chip = G.Math("MULTIPLY", Edge, Chips)
        Height = G.Math("MULTIPLY", Chip, -0.3) if Height is None else G.Math("SUBTRACT", Height, G.Math("MULTIPLY", Chip, 0.3))

    # Contact shadow in creases and under things
    if M.Ao > 0.0:
        Ao = G.Node("ShaderNodeAmbientOcclusion", samples=16)
        Ao.inputs["Distance"].default_value = 0.6
        AoValue = G.Math("POWER", Ao.outputs["AO"], 1.2)
        AoValue = G.Math("ADD", 1.0 - M.Ao * 0.75, G.Math("MULTIPLY", AoValue, M.Ao * 0.75))
        Base = G.Mix(1.0, Base, G.Combine(AoValue, AoValue, AoValue), "MULTIPLY")

    # Dust: settles on surfaces facing up and kicks up onto the lowest meter
    if M.Dust > 0.0:
        Up = G.Smooth(Nz, 0.45, 0.95)
        Blot = G.Noise(Pos, 0.9, 6.0, 0.6)
        Fine = G.Noise(Pos, 16.0, 4.0, 0.6)
        OnTop = G.Math("MULTIPLY", Up, G.Smooth(G.Math("ADD", G.Math("MULTIPLY", Blot, 0.8), G.Math("MULTIPLY", Fine, 0.45)), 0.42, 0.95))
        Low = G.Math("SUBTRACT", 1.0, G.Smooth(G.Math("ADD", Pz, G.Math("MULTIPLY", Blot, 0.9)), 0.15, 1.35))
        DustMask = G.Math("MAXIMUM", G.Math("MULTIPLY", OnTop, 0.5), G.Math("MULTIPLY", Low, 0.8))
        DustMask = G.Math("MULTIPLY", DustMask, M.Dust, Clamp=True)
        Base = G.Mix(DustMask, Base, DUST)

    def Lerp(Factor, A, B):
        return G.Math("ADD", A, G.Math("MULTIPLY", Factor, G.Math("SUBTRACT", B, A)))

    if Channel == "Color":
        G.Wire(Base, Emit.inputs["Color"])
    elif Channel == "Data":
        # Panel lines hold grime, chips show the metal under the paint, dust is rough and dull
        Rough = M.Roughness
        Metal = M.Metallic
        if Lines is not None:
            Rough = G.Math("ADD", Rough, G.Math("MULTIPLY", Lines, 0.2), Clamp=True)
        if WearMask is not None:
            Bare = sum(M.WearColor) / 3.0 > 0.3
            Rough = Lerp(WearMask, Rough, 0.4 if Bare else 0.7)
            Metal = Lerp(WearMask, Metal, 1.0 if Bare else 0.0)
        if DustMask is not None:
            Rough = Lerp(DustMask, Rough, 0.95)
            Metal = Lerp(DustMask, Metal, 0.0)
        G.Wire(G.Combine(0.0, Rough, Metal), Emit.inputs["Color"])
    else:
        # A shader with the bumped normal: the normal bake reads it
        Tree.nodes.remove(Emit)
        Bsdf = G.Node("ShaderNodeBsdfDiffuse")
        G.Wire(Bsdf.outputs[0], Out.inputs["Surface"])
        if Height is not None:
            Bump = G.Node("ShaderNodeBump")
            Bump.inputs["Strength"].default_value = 0.6
            Bump.inputs["Distance"].default_value = 0.004
            G.Wire(Height, Bump.inputs["Height"])
            G.Wire(Bump.outputs["Normal"], Bsdf.inputs["Normal"])
        return
    Emit.inputs["Strength"].default_value = 1.0


def _FinalTree(M, Atlas):
    """The export material: Principled BSDF reading the atlas's three images."""
    Material = M.Material
    Tree = Material.node_tree
    Tree.nodes.clear()
    G = Graph(Tree)
    Out = G.Node("ShaderNodeOutputMaterial")
    Bsdf = G.Node("ShaderNodeBsdfPrincipled")
    G.Wire(Bsdf.outputs[0], Out.inputs["Surface"])
    Img = G.Node("ShaderNodeTexImage")
    Img.image = Atlas["Color"]
    G.Wire(Img.outputs["Color"], Bsdf.inputs["Base Color"])
    Data = G.Node("ShaderNodeTexImage")
    Data.image = Atlas["Data"]
    Split = G.Node("ShaderNodeSeparateColor")
    G.Wire(Data.outputs["Color"], Split.inputs[0])
    G.Wire(Split.outputs["Green"], Bsdf.inputs["Roughness"])
    G.Wire(Split.outputs["Blue"], Bsdf.inputs["Metallic"])
    Bumps = G.Node("ShaderNodeTexImage")
    Bumps.image = Atlas["Normal"]
    NormalMap = G.Node("ShaderNodeNormalMap")
    G.Wire(Bumps.outputs["Color"], NormalMap.inputs["Color"])
    G.Wire(NormalMap.outputs["Normal"], Bsdf.inputs["Normal"])
    if M.Emission is not None:
        Bsdf.inputs["Emission Color"].default_value = list(M.Emission) + [1.0]
        Bsdf.inputs["Emission Strength"].default_value = M.Strength
    else:
        Bsdf.inputs["Emission Strength"].default_value = 0.0


# ---------------------------------------------------------------------------------------------
# Pattern coordinates in meters, for panel lines and cells
# ---------------------------------------------------------------------------------------------

def _PatternUv(Object, Mapping):
    Mesh = Object.data
    if "UVMap" not in Mesh.uv_layers:
        Mesh.uv_layers.new(name="UVMap")
    Layer = Mesh.uv_layers.get("Pattern") or Mesh.uv_layers.new(name="Pattern")
    Verts = Mesh.vertices
    Kind = Mapping[0]
    if Kind == "cyl":
        C = Vector(Mapping[1])
        A = Vector(Mapping[2]).normalized()
        R = Mapping[3]
        Ref = Vector((0, 0, 1)) if abs(A.z) < 0.9 else Vector((1, 0, 0))
        E1 = (Ref - A * Ref.dot(A)).normalized()
        E2 = A.cross(E1)
    if Kind == "plane":
        O = Vector(Mapping[1])
        Ua = Vector(Mapping[2]).normalized()
        Va = Vector(Mapping[3]).normalized()
    for Poly in Mesh.polygons:
        N = Poly.normal
        Center = Poly.center
        for Li in Poly.loop_indices:
            P = Verts[Mesh.loops[Li].vertex_index].co
            if Kind == "plane":
                Uv = ((P - O).dot(Ua), (P - O).dot(Va))
            elif Kind == "cyl":
                D = P - C
                H = D.dot(A)
                Radial = D - A * H
                if abs(N.dot(A)) > 0.7 and not (len(Mapping) > 4 and Mapping[4]):
                    # Caps: planar
                    Uv = (Radial.dot(E1), Radial.dot(E2))
                else:
                    Ang = math.atan2(Radial.dot(E2), Radial.dot(E1))
                    Cang = math.atan2((Center - C).dot(E2), (Center - C).dot(E1))
                    if Ang - Cang > math.pi:
                        Ang -= 2 * math.pi
                    elif Cang - Ang > math.pi:
                        Ang += 2 * math.pi
                    Uv = (Ang * R, H)
            else:
                Ax = (abs(N.x), abs(N.y), abs(N.z))
                if Ax[2] >= Ax[0] and Ax[2] >= Ax[1]:
                    Uv = (P.x, P.y)
                elif Ax[0] >= Ax[1]:
                    Uv = (P.y, P.z)
                else:
                    Uv = (P.x, P.z)
            Layer.data[Li].uv = Uv


# ---------------------------------------------------------------------------------------------
# Finish: apply, join, unwrap, bake, export
# ---------------------------------------------------------------------------------------------

def _Select(Objects, Active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for O in Objects:
        O.select_set(True)
    bpy.context.view_layer.objects.active = Active or Objects[0]


def _ScaleIslands(Objects):
    """In edit mode: scales each selected UV island about its center by its material's Density."""
    from bpy_extras import bmesh_utils
    for O in Objects:
        Bm = bmesh.from_edit_mesh(O.data)
        Layer = Bm.loops.layers.uv["UVMap"]
        Faces = [F for F in Bm.faces if F.select]
        if not Faces:
            continue
        Islands = bmesh_utils.bmesh_linked_uv_islands(Bm, Layer)
        for Island in Islands:
            if not Island[0].select:
                continue
            Density = Mat.Registry[O.material_slots[Island[0].material_index].material.name].Density
            if Density == 1.0:
                continue
            Loops = [L for F in Island for L in F.loops]
            Cx = sum(L[Layer].uv.x for L in Loops) / len(Loops)
            Cy = sum(L[Layer].uv.y for L in Loops) / len(Loops)
            for L in Loops:
                L[Layer].uv.x = Cx + (L[Layer].uv.x - Cx) * Density
                L[Layer].uv.y = Cy + (L[Layer].uv.y - Cy) * Density
        bmesh.update_edit_mesh(O.data)


def Finish(Name, Size=1024, Samples=24, Margin=0.004, GroundAo=True, Pieces=(), Build=None, Levels=1):
    """Joins, unwraps, bakes and exports the asset; returns the path of the .glb. Pieces are
    groups that move on their own in the game: (Group, NodeName, Pivot, ParentGroup), each
    exported as a node called NodeName (PART_...) with its origin at Pivot, the point it turns
    about, under the node of ParentGroup (None for the top). With Build, it is run again for
    each of Levels simpler levels of detail, exported as _LOD1, _LOD2... nodes on the same atlas."""
    Scene = bpy.context.scene
    print("[%s] %d parts" % (Name, len(Parts)))

    # Pattern UVs and modifiers, then join by group
    for P in Parts:
        _PatternUv(P.Object, P.Mapping)
        bpy.context.view_layer.objects.active = P.Object
        for Mod in list(P.Object.modifiers):
            bpy.ops.object.modifier_apply(modifier=Mod.name)
    Groups = {}
    for P in Parts:
        Groups.setdefault(P.Group, []).append(P.Object)
    Joined = []
    for Group, Objects in Groups.items():
        _Select(Objects)
        if len(Objects) > 1:
            bpy.ops.object.join()
        O = bpy.context.view_layer.objects.active
        O.name = "%s_%s" % (Name, Group)
        O.data.name = O.name
        Joined.append(O)

    # Remove doubles left by joins and drop unused material slots
    for O in Joined:
        Bm = bmesh.new()
        Bm.from_mesh(O.data)
        bmesh.ops.dissolve_degenerate(Bm, dist=1e-5, edges=Bm.edges)
        Bm.to_mesh(O.data)
        Bm.free()
        _Select([O])
        bpy.ops.object.material_slot_remove_unused()

    # Atlases: each material names one; islands inside an atlas share an even density
    Used = set()
    for O in Joined:
        for Slot in O.material_slots:
            Used.add(Slot.material.name)
    AtlasIds = sorted(set(Mat.Registry[N].Atlas for N in Used))
    _Select(Joined)
    for O in Joined:
        O.data.uv_layers["UVMap"].active = True
        O.data.uv_layers["UVMap"].active_render = True
    for O in Joined:
        Flags = O.data.attributes["PresetUv"].data if "PresetUv" in O.data.attributes else None
        for Poly in O.data.polygons:
            Poly.select = not (Flags is not None and Flags[Poly.index].value)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_mode(type="FACE")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60.0), island_margin=Margin, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    for O in Joined:
        if "PresetUv" not in O.data.attributes:
            continue
        Flags = O.data.attributes["PresetUv"].data
        Atlas = O.data.uv_layers["UVMap"].data
        Pattern = O.data.uv_layers["Pattern"].data
        for Poly in O.data.polygons:
            if Flags[Poly.index].value:
                for L in Poly.loop_indices:
                    Atlas[L].uv = Pattern[L].uv
    Scene.tool_settings.use_uv_select_sync = True
    for Id in AtlasIds:
        for O in Joined:
            Slots = [Mat.Registry[S.material.name].Atlas == Id for S in O.material_slots]
            for V in O.data.vertices:
                V.select = False
            for E in O.data.edges:
                E.select = False
            for Poly in O.data.polygons:
                Poly.select = Slots[Poly.material_index]
                if Poly.select:
                    for Vi in Poly.vertices:
                        O.data.vertices[Vi].select = True
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_mode(type="FACE")
        bpy.ops.uv.average_islands_scale()
        _ScaleIslands(Joined)
        bpy.ops.uv.pack_islands(margin=Margin, rotate=True, shape_method="CONCAVE")
        bpy.ops.object.mode_set(mode="OBJECT")
    # Report how each atlas is filled
    for Id in AtlasIds:
        Area = 0.0
        World = 0.0
        Lo, Hi = [9, 9], [-9, -9]
        for O in Joined:
            Uv = O.data.uv_layers["UVMap"].data
            Slots = [Mat.Registry[S.material.name].Atlas == Id for S in O.material_slots]
            for Poly in O.data.polygons:
                if not Slots[Poly.material_index]:
                    continue
                Pts = [Uv[L].uv for L in Poly.loop_indices]
                for P in Pts:
                    Lo = [min(Lo[0], P.x), min(Lo[1], P.y)]
                    Hi = [max(Hi[0], P.x), max(Hi[1], P.y)]
                for k in range(1, len(Pts) - 1):
                    Area += abs((Pts[k] - Pts[0]).cross(Pts[k + 1] - Pts[0])) * 0.5
                World += Poly.area
        print("[%s] atlas %d: %.1f m2, %.0f%% filled, uv %.3f..%.3f, %.2f cm per pixel" % (
            Name, Id, World, Area * 100, min(Lo), max(Hi), 100.0 * math.sqrt(World / max(Area, 1e-6)) / Size))

    # With STRUCTURES_UV_DEBUG set to a folder, draw each atlas's islands there, colored by material
    Debug = os.environ.get("STRUCTURES_UV_DEBUG")
    if Debug:
        Names = sorted(Used)
        for Id in AtlasIds:
            Canvas = np.zeros((512, 512, 4), dtype=np.float32)
            Canvas[..., 3] = 1.0
            for O in Joined:
                Uv = O.data.uv_layers["UVMap"].data
                for Poly in O.data.polygons:
                    MName = O.material_slots[Poly.material_index].material.name
                    if Mat.Registry[MName].Atlas != Id:
                        continue
                    Hue = (Names.index(MName) * 0.618) % 1.0
                    Col = (0.4 + 0.6 * abs(math.sin(Hue * 6.28)), 0.4 + 0.6 * abs(math.sin(Hue * 6.28 + 2)), 0.4 + 0.6 * abs(math.sin(Hue * 6.28 + 4)))
                    Pts = [Uv[L].uv * 511 for L in Poly.loop_indices]
                    for k in range(1, len(Pts) - 1):
                        A, B, Cc = Pts[0], Pts[k], Pts[k + 1]
                        x0, x1 = int(max(0, min(A.x, B.x, Cc.x))), int(min(511, max(A.x, B.x, Cc.x)) + 1)
                        y0, y1 = int(max(0, min(A.y, B.y, Cc.y))), int(min(511, max(A.y, B.y, Cc.y)) + 1)
                        if x1 <= x0 or y1 <= y0:
                            continue
                        Y, X = np.mgrid[y0:y1, x0:x1].astype(np.float32) + 0.5
                        D = (B.x - A.x) * (Cc.y - A.y) - (B.y - A.y) * (Cc.x - A.x)
                        if abs(D) < 1e-9:
                            continue
                        W1 = ((X - A.x) * (Cc.y - A.y) - (Y - A.y) * (Cc.x - A.x)) / D
                        W2 = ((B.x - A.x) * (Y - A.y) - (B.y - A.y) * (X - A.x)) / D
                        Inside = (W1 >= 0) & (W2 >= 0) & (W1 + W2 <= 1)
                        Canvas[y0:y1, x0:x1, :3][Inside] = Col
            Img = bpy.data.images.new("UvDebug%d" % Id, 512, 512)
            Img.pixels.foreach_set(Canvas.ravel())
            Img.filepath_raw = os.path.join(Debug, "%s_Atlas%d.png" % (Name, Id))
            Img.file_format = "PNG"
            Img.save()

    # Three images per atlas: base color, roughness and metalness, normals
    Images = {}
    for Id in AtlasIds:
        Suffix = "" if Id == AtlasIds[0] else "%d" % (Id + 1)
        Set = {}
        for Channel, Label, ColorSpace in (("Color", "BaseColor", "sRGB"), ("Data", "MetalRough", "Non-Color"), ("Normal", "Normal", "Non-Color")):
            Image = bpy.data.images.new("T_%s_%s%s" % (Name, Label, Suffix), Size, Size, alpha=False, float_buffer=False)
            Image.colorspace_settings.name = ColorSpace
            Set[Channel] = Image
        Images[Id] = Set

    Ground = None
    if GroundAo:
        Bm = bmesh.new()
        bmesh.ops.create_grid(Bm, x_segments=1, y_segments=1, size=200.0)
        GMesh = bpy.data.meshes.new("BakeGround")
        Bm.to_mesh(GMesh)
        Bm.free()
        Ground = bpy.data.objects.new("BakeGround", GMesh)
        Scene.collection.objects.link(Ground)

    Scene.render.engine = "CYCLES"
    Scene.cycles.device = "CPU"
    Scene.cycles.use_denoising = False
    Scene.render.bake.margin = 6
    Scene.render.bake.margin_type = "EXTEND"
    Scene.render.bake.use_clear = True
    Scene.render.bake.normal_space = "TANGENT"
    _Select(Joined)
    # The data and normals need fewer samples: they hold no contact shadow
    for Channel, Type, Count in (("Color", "EMIT", Samples), ("Data", "EMIT", max(4, Samples // 3)), ("Normal", "NORMAL", 4)):
        for MName in Used:
            _BakeTree(Mat.Registry[MName], Images[Mat.Registry[MName].Atlas][Channel], Channel)
        Scene.cycles.samples = Count
        print("[%s] baking %s into %d atlases of %d px" % (Name, Channel, len(Images), Size))
        bpy.ops.object.bake(type=Type, margin=6, use_clear=True)
    for Set in Images.values():
        for Image in Set.values():
            if Debug:
                Pixels = np.empty(Size * Size * 4, dtype=np.float32)
                Image.pixels.foreach_get(Pixels)
                Copy0 = bpy.data.images.new(Image.name + "_Debug", Size, Size)
                Copy0.pixels.foreach_set(Pixels)
                Copy0.filepath_raw = os.path.join(Debug, Image.name + ".png")
                Copy0.file_format = "PNG"
                Copy0.save()
            Image.pack()

    if Ground is not None:
        bpy.data.objects.remove(Ground)
    for D in Decals:
        bpy.data.objects.remove(D.Empty)
    for MName in Used:
        _FinalTree(Mat.Registry[MName], Images[Mat.Registry[MName].Atlas])
    for O in Joined:
        O.data.uv_layers.remove(O.data.uv_layers["Pattern"])

    # Moving pieces: their origin at their pivot, then hung from their parent piece in place
    ByGroup = {O.name[len(Name) + 1:]: O for O in Joined}
    for Group, NodeName, Pivot, ParentGroup in Pieces:
        O = ByGroup[Group]
        Scene.cursor.location = Vector(Pivot)
        _Select([O])
        bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
        O.name = NodeName
        O.data.name = NodeName
    Scene.cursor.location = Vector((0.0, 0.0, 0.0))
    for Group, NodeName, Pivot, ParentGroup in Pieces:
        if ParentGroup is not None:
            Child = ByGroup[Group]
            World = Child.matrix_world.copy()
            Child.parent = ByGroup[ParentGroup]
            Child.matrix_parent_inverse.identity()
            Child.matrix_world = World

    Simpler = []
    if Build is not None:
        global Detail
        for Level in range(1, Levels + 1):
            Detail = Level
            Simpler += _BuildLevel(Name, Level, Build, ByGroup, Pieces)
        Detail = 0

    print("[%s] %d lamps, %d collision shapes" % (Name, len(Lights), len(Collisions)))

    os.makedirs(MESH_DIR, exist_ok=True)
    Path = os.path.join(MESH_DIR, Name + ".glb")
    _Select(Joined + Simpler + Lights + Collisions)
    bpy.ops.export_scene.gltf(filepath=Path, export_format="GLB", export_apply=True, export_image_format="AUTO",
                              use_selection=True, export_yup=True, export_materials="EXPORT", export_cameras=False,
                              export_lights=True, export_import_convert_lighting_mode="RAW", export_tangents=True,
                              export_extras=False)
    print("[%s] exported %s" % (Name, Path))
    return Path


def _CopyAtlasUv(Target, Source):
    """Gives Target, at the origin, the atlas UVs of Source. Each face takes them from the one
    triangle of Source nearest its middle that faces its way, carried on past that triangle to
    the face's corners, so a face never spans two islands of the atlas."""
    from mathutils.bvhtree import BVHTree
    from mathutils.geometry import barycentric_transform
    Full = bmesh.new()
    Full.from_mesh(Source.data)
    Full.transform(Source.matrix_world)
    bmesh.ops.triangulate(Full, faces=Full.faces)
    Full.faces.ensure_lookup_table()
    FullUv = Full.loops.layers.uv["UVMap"]
    Tree = BVHTree.FromBMesh(Full)
    Bm = bmesh.new()
    Bm.from_mesh(Target.data)
    Uv = Bm.loops.layers.uv.new("UVMap")
    for F in Bm.faces:
        Middle = F.calc_center_median()
        Nearest = Tree.find_nearest(Middle)
        Index = Nearest[2]
        Best = None
        for Hit in Tree.find_nearest_range(Middle, Nearest[3] * 1.5 + 0.03):
            if Hit[1].dot(F.normal) > 0.5 and (Best is None or Hit[3] < Best):
                Best, Index = Hit[3], Hit[2]
        Triangle = Full.faces[Index]
        Corners = [L.vert.co for L in Triangle.loops]
        Uvs = [Vector((L[FullUv].uv.x, L[FullUv].uv.y, 0.0)) for L in Triangle.loops]
        for L in F.loops:
            At = barycentric_transform(L.vert.co, Corners[0], Corners[1], Corners[2], Uvs[0], Uvs[1], Uvs[2])
            L[Uv].uv = (At.x, At.y)
    Bm.to_mesh(Target.data)
    Bm.free()
    Full.free()


def _BuildLevel(Name, Level, Build, Full, Pieces):
    """Builds the asset again at a simpler level and joins it by group into objects named after
    the full ones with a _LOD ending. Each takes its atlas UVs from the full group's object, so
    the level needs no bake of its own. Full maps groups to the full level's finished objects."""
    Parts.clear()
    Build()
    for P in Parts:
        bpy.context.view_layer.objects.active = P.Object
        for Mod in list(P.Object.modifiers):
            bpy.ops.object.modifier_apply(modifier=Mod.name)
    Groups = {}
    for P in Parts:
        Groups.setdefault(P.Group, []).append(P.Object)
    PieceOf = {Group: (NodeName, Pivot, ParentGroup) for Group, NodeName, Pivot, ParentGroup in Pieces}
    Made = []
    for Group, Objects in Groups.items():
        _Select(Objects)
        if len(Objects) > 1:
            bpy.ops.object.join()
        O = bpy.context.view_layer.objects.active
        Source = Full[Group]
        O.name = "%s_LOD%d" % (PieceOf[Group][0] if Group in PieceOf else "%s_%s" % (Name, Group), Level)
        O.data.name = O.name
        Bm = bmesh.new()
        Bm.from_mesh(O.data)
        bmesh.ops.dissolve_degenerate(Bm, dist=1e-5, edges=Bm.edges)
        Bm.to_mesh(O.data)
        Bm.free()
        _Select([O])
        bpy.ops.object.material_slot_remove_unused()
        if "PresetUv" in O.data.attributes:
            O.data.attributes.remove(O.data.attributes["PresetUv"])
        while O.data.uv_layers:
            O.data.uv_layers.remove(O.data.uv_layers[0])
        _CopyAtlasUv(O, Source)
        Made.append(O)
        if Group in PieceOf:
            bpy.context.scene.cursor.location = Vector(PieceOf[Group][1])
            bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
            bpy.context.scene.cursor.location = Vector((0.0, 0.0, 0.0))
            if PieceOf[Group][2] is not None:
                World = O.matrix_world.copy()
                O.parent = Full[PieceOf[Group][2]]
                O.matrix_parent_inverse.identity()
                O.matrix_world = World
    Missing = sorted(set(Full) - set(Groups))
    if Missing:
        raise RuntimeError("[%s] level %d has no %s" % (Name, Level, ", ".join(Missing)))
    print("[%s] level %d: %d objects" % (Name, Level, len(Made)))
    return Made


# ---------------------------------------------------------------------------------------------
# Check: import the .glb into an empty scene, measure it, render a preview
# ---------------------------------------------------------------------------------------------

def _Mannequin(Location):
    """A plain 1.8 m figure standing at Location, for scale in previews."""
    Mat0 = bpy.data.materials.new("Preview_Figure")
    Mat0.use_nodes = True
    B = Mat0.node_tree.nodes["Principled BSDF"]
    B.inputs["Base Color"].default_value = (0.75, 0.75, 0.73, 1)
    B.inputs["Roughness"].default_value = 0.7
    Pieces = []
    X, Y = Location[0], Location[1]

    def Add(Bm):
        M = bpy.data.meshes.new("Figure")
        Bm.to_mesh(M)
        Bm.free()
        O = bpy.data.objects.new("Figure", M)
        bpy.context.scene.collection.objects.link(O)
        O.data.materials.append(Mat0)
        for P in O.data.polygons:
            P.use_smooth = True
        Pieces.append(O)

    for Side in (-1, 1):
        Bm = CylinderBm(0.075, 0.86, 10)
        bmesh.ops.translate(Bm, verts=Bm.verts, vec=(X + Side * 0.11, Y, 0.0))
        Add(Bm)
        Bm = CylinderBm(0.055, 0.66, 10)
        bmesh.ops.rotate(Bm, verts=Bm.verts, matrix=Matrix.Rotation(math.radians(Side * 8), 3, "Y"))
        bmesh.ops.translate(Bm, verts=Bm.verts, vec=(X + Side * 0.25, Y, 0.78))
        Add(Bm)
    Bm = BoxBm((0.40, 0.26, 0.62), (X, Y, 1.17))
    Add(Bm)
    Bm = bmesh.new()
    bmesh.ops.create_uvsphere(Bm, u_segments=16, v_segments=10, radius=0.15)
    bmesh.ops.translate(Bm, verts=Bm.verts, vec=(X, Y, 1.63))
    Add(Bm)
    Bm = BoxBm((0.36, 0.2, 0.5), (X, Y + 0.2, 1.2))
    Add(Bm)
    return Pieces


def Check(Name, CameraDirection=(0.62, -0.78, 0.42), SunDirection=(-0.55, -0.62, 0.20), FigureAt=None,
          Lens=50.0, Extra=None, Distance=0.95, Target=None, Output=None, Ambient=0.03, Level=0):
    """Imports the exported asset fresh, prints its numbers and renders its preview, of the
    full asset or of the simpler level Level."""
    Path = os.path.join(MESH_DIR, Name + ".glb")
    Reset()
    bpy.ops.import_scene.gltf(filepath=Path)
    Scene = bpy.context.scene
    # The engine's lamps are in candela, which the preview's lights do not take; levels of detail
    # and collision shapes are counted apart and left out of the picture
    Lamps = [O.name for O in Scene.objects if O.type == "LIGHT"]
    for O in [O for O in Scene.objects if O.type == "LIGHT"]:
        bpy.data.objects.remove(O)
    Shapes = sorted(O.name for O in Scene.objects if O.type == "MESH" and O.name.upper().startswith("COL_"))
    LevelTris = {}
    for O in Scene.objects:
        if O.type == "MESH" and "_LOD" in O.name.upper() and not O.name.upper().startswith("COL_"):
            O.data.calc_loop_triangles()
            Number = O.name.upper().rsplit("_LOD", 1)[1][:1]
            LevelTris[Number] = LevelTris.get(Number, 0) + len(O.data.loop_triangles)
    # Hidden rather than removed, so pieces hung from hidden ones stay in place
    Meshes = []
    for O in Scene.objects:
        if O.type != "MESH":
            continue
        Name0 = O.name.upper()
        Shown = not Name0.startswith("COL_") and (Name0.endswith("_LOD%d" % Level) if Level > 0 else "_LOD" not in Name0)
        O.hide_render = not Shown
        if Shown:
            Meshes.append(O)
    Tris = 0
    Lo = Vector((1e9, 1e9, 1e9))
    Hi = Vector((-1e9, -1e9, -1e9))
    MaterialNames = set()
    Images = set()
    for O in Meshes:
        O.data.calc_loop_triangles()
        Tris += len(O.data.loop_triangles)
        for V in O.data.vertices:
            W = O.matrix_world @ V.co
            Lo = Vector((min(Lo.x, W.x), min(Lo.y, W.y), min(Lo.z, W.z)))
            Hi = Vector((max(Hi.x, W.x), max(Hi.y, W.y), max(Hi.z, W.z)))
        for S in O.material_slots:
            if S.material:
                MaterialNames.add(S.material.name)
                for N in S.material.node_tree.nodes:
                    if N.type == "TEX_IMAGE" and N.image:
                        Images.add("%s %dx%d" % (N.image.name, N.image.size[0], N.image.size[1]))
    Size = Hi - Lo
    Stats = {"name": Name, "triangles": Tris, "size": [round(Size.x, 2), round(Size.y, 2), round(Size.z, 2)],
             "min": [round(Lo.x, 2), round(Lo.y, 2), round(Lo.z, 2)], "materials": sorted(MaterialNames),
             "images": sorted(Images), "meshes": sorted(O.name for O in Meshes), "bytes": os.path.getsize(Path),
             "lods": LevelTris, "lamps": Lamps, "collision": Shapes}
    print("STATS " + json.dumps(Stats))
    os.makedirs(PREVIEW_DIR, exist_ok=True)

    # Ground, figure, sun, camera
    Bm = bmesh.new()
    bmesh.ops.create_circle(Bm, cap_ends=True, segments=64, radius=max(Size.x, Size.y) * 2.2 + 6)
    GMesh = bpy.data.meshes.new("PreviewGround")
    Bm.to_mesh(GMesh)
    Bm.free()
    Ground = bpy.data.objects.new("PreviewGround", GMesh)
    Scene.collection.objects.link(Ground)
    GMat = bpy.data.materials.new("Preview_Ground")
    GMat.use_nodes = True
    GB = GMat.node_tree.nodes["Principled BSDF"]
    GB.inputs["Base Color"].default_value = list(REGOLITH) + [1]
    GB.inputs["Roughness"].default_value = 0.95
    GMesh.materials.append(GMat)
    if FigureAt is None:
        FigureAt = (Hi.x + 1.0, Lo.y - 0.5, 0)
    _Mannequin(FigureAt)

    Sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    Sun.data.energy = 4.0
    Sun.data.angle = math.radians(0.5)
    Sun.rotation_euler = Vector(SunDirection).to_track_quat("Z", "Y").to_euler()
    Scene.collection.objects.link(Sun)

    World = bpy.data.worlds.new("World")
    World.use_nodes = True
    World.node_tree.nodes["Background"].inputs["Color"].default_value = (Ambient, Ambient, Ambient * 1.1, 1)
    World.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0
    Scene.world = World

    Cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    Cam.data.lens = Lens
    Scene.collection.objects.link(Cam)
    Scene.camera = Cam
    # Fit the bounds and the figure in the frame from the given direction
    BLo = Vector((min(Lo.x, FigureAt[0] - 0.3), min(Lo.y, FigureAt[1] - 0.3), Lo.z))
    BHi = Vector((max(Hi.x, FigureAt[0] + 0.3), max(Hi.y, FigureAt[1] + 0.3), max(Hi.z, 1.8)))
    Center = (BLo + BHi) * 0.5 if Target is None else Vector(Target)
    Dir = Vector(CameraDirection).normalized()
    Right = Vector((0, 0, 1)).cross(Dir).normalized()
    UpV = Dir.cross(Right).normalized()
    TanH = 18.0 / Lens
    TanV = TanH * 800.0 / 1280.0
    Dist = 0.0
    for Cx in (BLo.x, BHi.x):
        for Cy in (BLo.y, BHi.y):
            for Cz in (BLo.z, BHi.z):
                P = Vector((Cx, Cy, Cz)) - Center
                Dist = max(Dist, P.dot(Dir) + abs(P.dot(Right)) / (TanH * 0.9), P.dot(Dir) + abs(P.dot(UpV)) / (TanV * 0.88))
    Dist *= Distance
    Cam.location = Center + Dir * Dist
    Cam.rotation_euler = (-Dir).to_track_quat("-Z", "Y").to_euler()
    Cam.data.clip_end = Dist * 10

    if Extra is not None:
        Extra(Scene)

    Scene.render.engine = "BLENDER_EEVEE"
    Scene.eevee.taa_render_samples = 48
    Scene.render.film_transparent = True
    Scene.render.resolution_x = 1280
    Scene.render.resolution_y = 800
    Scene.render.image_settings.file_format = "PNG"
    Scene.render.image_settings.color_mode = "RGB"
    Scene.view_settings.view_transform = "AgX"
    Scene.view_settings.look = "AgX - Medium High Contrast"
    Scene.render.filepath = Output or os.path.join(PREVIEW_DIR, Name + ".png")
    bpy.ops.render.render(write_still=True)
    print("[%s] preview %s" % (Name, Scene.render.filepath))
    return Stats


def Main(Build, Name, Views=(), Pieces=(), **CheckArgs):
    """Runs an asset script: build, finish, check. After '--': '--check' only re-checks, and
    '--views DIR' also renders the extra Views (dicts of Check arguments) into DIR, and
    '--levels DIR' renders each simpler level of detail into DIR."""
    Args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--check" not in Args:
        Reset()
        Parts.clear()
        Decals.clear()
        Lights.clear()
        Collisions.clear()
        Mat.Registry.clear()
        Build()
        Finish(Name, Pieces=Pieces, Build=Build)
    Stats = Check(Name, **CheckArgs)
    if "--views" in Args:
        Dir = Args[Args.index("--views") + 1]
        for i, View in enumerate(Views):
            Merged = dict(CheckArgs)
            Merged.update(View)
            Check(Name, Output=os.path.join(Dir, "%s_View%d.png" % (Name, i)), **Merged)
    if "--levels" in Args:
        Dir = Args[Args.index("--levels") + 1]
        for Level in sorted(int(Number) for Number in Stats["lods"]):
            Check(Name, Output=os.path.join(Dir, "%s_LOD%d.png" % (Name, Level)), Level=Level, **CheckArgs)
