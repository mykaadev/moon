"""Hangar: a half-cylinder vehicle shelter with one open end, big enough for the rover.

A corrugated arch 11 m wide, 6 m tall and 14 m long on low concrete stem walls, with five
outside arch ribs, a heavy front portal with hazard-striped jambs, a closed back wall with a
personnel door, regolith berms piled along both sides, and a dark interior: lining, inner
ribs, six ceiling lamps, a marked floor with a rover bay, a workbench, a parts rack and a
charging post. Origin at the bottom center; the opening faces -Y.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmesh
import numpy as np
import StructuresCommon as C

Name = "Hangar"

Ri = 5.2         # inner radius of the arch
Ro = 5.5         # outer radius of the shell
Zs = 0.4         # height where the arch springs from the stem walls
Y0, Y1 = -7.0, 7.0


def ArchRotation():
    """Turns a lathe's Z onto +Y; its arc 180..360 then runs over the top."""
    return (-90, 0, 0)


def CorrugatedShell(Name, Material, Group):
    """The outer skin: trapezoid corrugations running along the hangar."""
    Bm = bmesh.new()
    Period = 0.32
    Count = int(round(Ro * math.pi / Period))
    Rings = []
    for k in range(Count * 4 + 1):
        A = math.pi * k / (Count * 4)
        R = Ro + (0.06 if (k % 4) in (1, 2) else 0.0)
        Rings.append(A)
    Front = []
    Back = []
    for k, A in enumerate(Rings):
        R = Ro + (0.06 if (k % 4) in (1, 2) else 0.0)
        X, Z = R * math.cos(A), Zs + R * math.sin(A)
        Front.append(Bm.verts.new((X, Y0, Z)))
        Back.append(Bm.verts.new((X, Y1, Z)))
    for k in range(len(Rings) - 1):
        Bm.faces.new((Front[k], Front[k + 1], Back[k + 1], Back[k]))
    for F in Bm.faces:
        Center = F.calc_center_median()
        F.normal_update()
        if F.normal.x * Center.x + F.normal.z * (Center.z - Zs) < 0:
            F.normal_flip()
    return C.MakeObject(Name, Bm, [Material], Group, ("cyl", (0, 0, Zs), (0, 1, 0), Ro), BevelAngle=30, PresetUv=True)


def Berm(Name, Side, Material, Group):
    """A pile of regolith pushed up against one side of the shell."""
    Bm = bmesh.new()
    Rng = np.random.default_rng(7 if Side > 0 else 11)
    Us = np.linspace(-7.6, 7.6, 33)
    Vs = np.linspace(0.0, 1.0, 10)
    Lumps = [(Rng.uniform(-6.5, 6.5), Rng.uniform(0.15, 0.8), Rng.uniform(0.5, 1.4), Rng.uniform(-0.18, 0.22)) for _ in range(14)]
    Grid = []
    for u in Us:
        Row = []
        Taper = 1.0 - min(1.0, max(0.0, (abs(u) - 5.8) / 1.8)) ** 1.5
        for v in Vs:
            # Across the berm: from against the shell out to the ground
            X = Ro - 0.05 + v * 3.2 * (0.6 + 0.4 * Taper)
            Height = (1.0 - v) ** 1.35 * 1.7 * Taper
            for Lu, Lv, Lr, La in Lumps:
                D2 = ((u - Lu) / Lr) ** 2 + ((v - Lv) * 3.0 / Lr) ** 2
                Height += La * math.exp(-D2 * 2.0) * Taper * min(1.0, v * 4.0)
            Height += (Rng.random() - 0.5) * 0.06 * v * (1.0 - v) * Taper
            if v >= 1.0:
                Height = -0.05
            # Hug the shell where the pile leans on it
            Wall = Ro * math.cos(math.asin(min(1.0, max(0.0, (Height - Zs) / Ro)))) if Height > Zs else Ro
            X = Wall - 0.1 if v == 0.0 else X
            if v >= 1.0:
                X += (Rng.random() - 0.5) * 0.5
            Row.append(Bm.verts.new((Side * X, u + (Rng.random() - 0.5) * 0.06 * v, Height)))
        Grid.append(Row)
    for i in range(len(Us) - 1):
        for j in range(len(Vs) - 1):
            Bm.faces.new((Grid[i][j], Grid[i + 1][j], Grid[i + 1][j + 1], Grid[i][j + 1]))
    bmesh.ops.recalc_face_normals(Bm, faces=Bm.faces)
    for F in Bm.faces:
        if F.normal.z < 0:
            F.normal_flip()
    return C.MakeObject(Name, Bm, [Material], Group, ("box",), BevelAngle=60)


def Build():
    M = C.Mat
    Shell = M("M_HangarShell", (0.62, 0.62, 0.60), 0.1, 0.45, Pattern="panels", PanelSize=(2.4, 3.5), LineWidth=0.03, LineDark=0.4,
              Tone=0.05, Wear=0.35, WearColor=(0.35, 0.35, 0.35), Decals=True, Atlas=0)
    Rib = M("M_HangarRib", C.LIGHT_GRAY, 0.2, 0.45, Wear=0.6, Atlas=1, Density=0.5)
    Trim = M("M_HangarTrim", (0.52, 0.52, 0.5), 0.15, 0.5, Pattern="panels", PanelSize=(1.5, 1.5), LineWidth=0.015, LineDark=0.35,
             Tone=0.03, Wear=0.6, Decals=True, Atlas=1)
    Hazard = M("M_HangarHazard", (0.85, 0.55, 0.03), 0.0, 0.55, Pattern="stripes", PanelSize=(0.18, 1.0), Accent=C.STENCIL_BLACK,
               Tone=0.0, LineDark=0.0, Wear=0.9, Atlas=1)
    Concrete = M("M_HangarConcrete", (0.24, 0.23, 0.21), 0.0, 0.9, Pattern="concrete", PanelSize=(2.0, 2.0), LineWidth=0.02,
                 LineDark=0.35, Tone=0.04, Wear=0.3, WearColor=(0.3, 0.29, 0.27), Atlas=1, Density=0.6)
    Floor = M("M_HangarFloor", (0.20, 0.195, 0.18), 0.0, 0.85, Pattern="concrete", PanelSize=(3.5, 3.5), LineWidth=0.03,
              LineDark=0.45, Tone=0.05, Dust=0.35, Decals=True, Atlas=2)
    Lining = M("M_HangarLining", (0.035, 0.036, 0.04), 0.0, 0.7, Pattern="panels", PanelSize=(1.2, 3.5), LineWidth=0.03,
               LineDark=0.5, Tone=0.15, Dust=0.25, Decals=True, Atlas=1, Density=0.5)
    Frame = M("M_HangarInnerFrame", (0.06, 0.062, 0.066), 0.4, 0.5, Wear=0.5, WearColor=(0.2, 0.2, 0.2), Dust=0.3, Atlas=1, Density=0.5)
    Equipment = M("M_HangarEquipment", (0.10, 0.14, 0.20), 0.2, 0.45, Pattern="panels", PanelSize=(0.6, 0.6), LineWidth=0.008,
                  LineDark=0.35, Wear=0.6, WearColor=(0.4, 0.4, 0.4), Decals=True, Atlas=1)
    Orange = M("M_HangarSafetyOrange", C.SAFETY_ORANGE, 0.0, 0.5, Wear=0.7, WearColor=(0.3, 0.3, 0.3), Decals=True, Atlas=1)
    Rubber = M("M_HangarRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.5, Atlas=1, Density=0.4)
    BermMat = M("M_HangarBerm", C.REGOLITH, 0.0, 0.98, Pattern="speckle", PanelSize=(1.0, 1.0), Tone=0.06, Dust=0.0, Ao=0.6,
                Atlas=2, Density=0.35)
    Lamp = M("M_HangarLampGlow", (0.9, 0.9, 0.9), 0.0, 0.1, Emission=C.COOL_GLOW, Strength=12.0, Dust=0.0, Ao=0.0, Atlas=1, Density=0.2)
    Sign = M("M_HangarSignGlow", (0.05, 0.4, 0.1), 0.0, 0.2, Emission=(0.15, 1.0, 0.3), Strength=5.0, Dust=0.0, Ao=0.0, Atlas=1, Density=0.2)
    Amber = M("M_HangarBeaconGlow", (0.6, 0.35, 0.05), 0.0, 0.2, Emission=(1.0, 0.55, 0.08), Strength=8.0, Dust=0.0, Ao=0.0, Atlas=1,
              Density=0.2)
    Warm = M("M_HangarWindowGlow", (0.3, 0.22, 0.14), 0.0, 0.1, Emission=C.WARM_GLOW, Strength=5.0, Dust=0.0, Ao=0.0, Atlas=1, Density=0.2)

    Rot = ArchRotation()

    # ---- Shell, lining and the edges that close them
    CorrugatedShell("Shell", Shell, "Shell")
    C.Lathe("Lining", [(Ri, Y0 + 0.02), (Ri, Y1 - 0.02)], (0, 0, Zs), Rot, Lining, "Interior", Sides=40, Arc=180, Start=180)
    for k, Y in enumerate((Y0, Y1)):
        C.Lathe("ShellEdge%d" % k, [(Ri - 0.01, Y), (Ro + 0.07, Y)], (0, 0, Zs), Rot, Trim, "Shell", Sides=40, Arc=180, Start=180, Pieces=4)

    # Stem walls under the arch on both sides, and footings at each rib
    for Side in (-1, 1):
        C.Box("StemWall%d" % Side, (0.55, Y1 - Y0 + 0.3, Zs + 0.08), (Side * (Ri + 0.22), 0.0, (Zs + 0.08) / 2 - 0.04), (0, 0, 0),
              Concrete, "Shell", Bevel=0.03)

    # ---- Outside arch ribs, with footing plates
    for i, Y in enumerate((-3.5, 0.0, 3.5)):
        C.Lathe("Rib%d" % i, [(Ro, Y - 0.16), (Ro + 0.32, Y - 0.16), (Ro + 0.32, Y + 0.16), (Ro, Y + 0.16)], (0, 0, Zs), Rot, Rib,
                "Shell", Sides=40, Arc=180, Start=180, Bevel=0.025, Pieces=4)

    # ---- Front portal: a heavy arch with striped jambs and a floodlight
    C.Lathe("Portal", [(Ri - 0.12, Y0 - 0.42), (Ro + 0.45, Y0 - 0.42), (Ro + 0.45, Y0 + 0.02), (Ri - 0.12, Y0 + 0.02)], (0, 0, Zs), Rot,
            Trim, "Shell", Sides=40, Arc=180, Start=180, Bevel=0.035, Segments=2, Pieces=4)
    for Side in (-1, 1):
        X = Side * (Ri + 0.27)
        C.Box("Jamb%d" % Side, (0.84, 0.46, Zs + 1.6), (X, Y0 - 0.2, (Zs + 1.6) / 2), (0, 0, 0), Hazard, "Shell", Bevel=0.03)
        C.Box("JambFoot%d" % Side, (1.1, 0.8, 0.2), (X, Y0 - 0.2, 0.1), (0, 0, 0), Concrete, "Shell", Bevel=0.03)
        C.Cylinder("JambBeaconBase%d" % Side, 0.13, 0.08, (X, Y0 - 0.2, Zs + 1.6), (0, 0, 0), Frame, "Shell", Sides=12, Bevel=0.01)
        C.Cylinder("JambBeacon%d" % Side, 0.1, 0.16, (X, Y0 - 0.2, Zs + 1.68), (0, 0, 0), Amber, "Lamps", Sides=12, Radius2=0.07)
    Top = Zs + Ro + 0.45
    Hc = (0.0, Y0 - 0.55, Top + 0.32)
    C.Box("FloodHousing", (1.1, 0.5, 0.3), Hc, (-18, 0, 0), Frame, "Shell", Bevel=0.03)
    C.Box("FloodLens", (0.96, 0.4, 0.02), (0.0, Hc[1] - 0.049, Hc[2] - 0.152), (-18, 0, 0), Lamp, "Lamps", Bevel=0.0)
    C.Box("FloodArm", (0.14, 0.5, 0.25), (0, Y0 - 0.3, Top + 0.08), (0, 0, 0), Frame, "Shell", Bevel=0.01)
    C.TextDecal("Decal_Hangar", "HANGAR 1", C.STENCIL_BLACK, (0.0, Y0 - 0.42, Zs + 5.47), (0, -1, 0), 0.32, Depth=0.1)
    A = math.radians(140)
    C.TextDecal("Decal_Clear", "CLEARANCE 5.0 M", C.STENCIL_BLACK, (5.52 * math.cos(A), Y0 - 0.42, Zs + 5.52 * math.sin(A)), (0, -1, 0),
                0.15, Up=(math.cos(A), 0, math.sin(A)), Depth=0.1)

    # ---- Back wall with a personnel door
    Outline = [(-Ro - 0.07, 0.0), (Ro + 0.07, 0.0)]
    for k in range(0, 41):
        A = math.pi * k / 40
        Outline.append(((Ro + 0.07) * math.cos(A), Zs + (Ro + 0.07) * math.sin(A)))
    C.Extrude("BackWall", Outline, 0.12, (0, Y1 + 0.12, 0), (90, 0, 0), Trim, "Shell", Bevel=0.02)
    Inner = [(-Ri, 0.0), (Ri, 0.0)]
    for k in range(0, 41):
        A = math.pi * k / 40
        Inner.append((Ri * math.cos(A), Zs + Ri * math.sin(A)))
    C.Extrude("BackLining", Inner, 0.12, (0, Y1, 0), (90, 0, 0), Lining, "Interior", Bevel=0.0)
    for k, (Y, Facing, Mat) in enumerate(((Y1 + 0.12, 1, Trim), (Y1 - 0.12, -1, Frame))):
        C.Frame("DoorFrame%d" % k, 1.2, 2.2, 0.12, 0.12, (-2.6, Y + Facing * 0.03, 1.1 + 0.05), (0, 0, 180 if Facing > 0 else 0),
                Orange, "Shell" if Facing > 0 else "Interior", Corner=0.15)
        C.Box("Door%d" % k, (0.96, 0.06, 1.96), (-2.6, Y + Facing * 0.01, 1.15), (0, 0, 0), Equipment, "Shell" if Facing > 0 else "Interior",
              Bevel=0.02)
        C.Box("DoorPort%d" % k, (0.22, 0.02, 0.3), (-2.6, Y + Facing * 0.045, 1.6), (0, 0, 0), Warm, "Lamps", Bevel=0.0)
        C.Box("DoorLamp%d" % k, (0.36, 0.18, 0.1), (-2.6, Y + Facing * 0.1, 2.45), (0, 0, 0), Frame, "Shell" if Facing > 0 else "Interior",
              Bevel=0.01)
        C.Box("DoorLampLens%d" % k, (0.3, 0.12, 0.02), (-2.6, Y + Facing * 0.11, 2.395), (0, 0, 0), Lamp, "Lamps", Bevel=0.0)
    C.Box("ExitSign", (0.5, 0.04, 0.18), (-2.6, Y1 - 0.15, 2.75), (0, 0, 0), Sign, "Lamps", Bevel=0.0)
    C.TextDecal("Decal_Airlock", "CREW ACCESS", C.STENCIL_BLACK, (-2.6, Y1 + 0.12, 2.9), (0, 1, 0), 0.16, Depth=0.08)
    C.TextDecal("Decal_BackNo", "HANGAR 1", C.STENCIL_BLACK, (1.6, Y1 + 0.12, 3.6), (0, 1, 0), 0.4, Depth=0.08)

    # ---- Interior: inner ribs, ceiling lamps, floor
    for i, Y in enumerate((-3.5, 0.0, 3.5)):
        C.Lathe("InnerRib%d" % i, [(Ri - 0.22, Y - 0.1), (Ri + 0.01, Y - 0.1), (Ri + 0.01, Y + 0.1), (Ri - 0.22, Y + 0.1)], (0, 0, Zs), Rot,
                Frame, "Interior", Sides=40, Arc=180, Start=180, Pieces=4)
    for i, Y in enumerate((-5.25, -1.75, 1.75, 5.25)):
        for Side in (-1, 1):
            X = Side * 2.0
            Z = Zs + math.sqrt(Ri ** 2 - X ** 2) - 0.12
            Tilt = math.degrees(math.asin(X / Ri))
            C.Box("LampHousing%d%d" % (i, Side), (0.36, 2.2, 0.14), (X, Y, Z), (0, Tilt, 0), Frame, "Interior", Bevel=0.015)
            B = math.radians(Tilt)
            C.Box("LampLens%d%d" % (i, Side), (0.28, 2.05, 0.02), (X - 0.072 * math.sin(B), Y, Z - 0.072 * math.cos(B)), (0, Tilt, 0), Lamp,
                  "Lamps", Bevel=0.0)
    C.Box("Floor", (2 * Ri, Y1 - Y0, 0.12), (0, 0, 0.06), (0, 0, 0), Floor, "Floor", Bevel=0.0, DeleteBottom=True)
    C.Extrude("Apron", [(Y0 - 1.6, -0.02), (Y0, -0.02), (Y0, 0.12), (Y0 - 1.1, 0.12)], 2 * Ri + 0.4, (-Ri - 0.2, 0, 0), (90, 0, 90),
              Floor, "Floor")

    # Floor markings: the rover bay, tire wear, entrance chevrons and stencils
    Px = 100.0
    W, H = int(2 * Ri * Px), int((Y1 - Y0 + 1.6) * Px)
    Canvas = C.NewCanvas(W, H)
    White = (0.55, 0.55, 0.52)
    Yellow = (0.75, 0.48, 0.05)
    Oy = 1.6 * Px

    def P(x, y):
        return (W / 2 + x * Px, Oy + (y - Y0) * Px)

    Rng = np.random.default_rng(3)
    # Tire wear: two darker, dusty bands where the rover drives in and out
    Yg, Xg = np.mgrid[0:H, 0:W].astype(np.float32)
    for Track in (-1.25, 1.25):
        Cx = W / 2 + Track * Px
        Wear = np.clip(1.0 - np.abs(Xg - Cx) / (0.42 * Px), 0, 1) ** 0.6
        Wear *= np.clip((Yg - 0.0) / (2.0 * Px), 0, 1) * np.clip(((7.0 - Y0) * Px + Oy - Yg) / (3.0 * Px), 0, 1)
        Noise = Rng.random((H // 8 + 1, W // 8 + 1)).repeat(8, 0).repeat(8, 1)[:H, :W]
        A = (Wear * (0.25 + 0.2 * Noise)).astype(np.float32)
        Canvas[..., :3] = Canvas[..., :3] * (1 - A[..., None]) + np.array((0.09, 0.085, 0.08)) * A[..., None]
        Canvas[..., 3] = np.maximum(Canvas[..., 3], A)
    # Bay outline
    Bx, By0, By1 = 2.3, -5.6, 4.6
    Lw = 0.1 * Px
    for A, B in (((-Bx, By0), (-Bx, By1)), ((Bx, By0), (Bx, By1)), ((-Bx, By1), (Bx, By1))):
        C.PaintLines(Canvas, [(P(*A), P(*B))], White, Lw)
    for k in range(9):
        Y = By0 + 0.4 + k * 1.1
        C.PaintLines(Canvas, [(P(0, Y), P(0, Y + 0.55))], White, 0.06 * Px)
    # Wheel stops
    for X in (-1.25, 1.25):
        C.PaintRect(Canvas, *P(X - 0.35, By1 - 0.55), *P(X + 0.35, By1 - 0.35), Yellow)
    # Entrance chevrons
    for k in range(5):
        X = -3.6 + k * 1.8
        C.PaintLines(Canvas, [(P(X - 0.5, Y0 - 0.2), P(X, Y0 + 0.45)), (P(X, Y0 + 0.45), P(X + 0.5, Y0 - 0.2))], Yellow, 0.16 * Px)
    C.PaintText(Canvas, "ROVER BAY 1", *P(0, -5.2), 0.45 * Px, White, 0.17, Center=True)
    C.PaintText(Canvas, "KEEP CLEAR", *P(-3.9, 5.6), 0.22 * Px, Yellow, 0.18, Center=True)
    C.PaintText(Canvas, "CHARGE", *P(-4.2, -1.3), 0.2 * Px, White, 0.18, Center=True)
    C.PaintRect(Canvas, *P(-4.9, -2.2), *P(-3.5, -2.12), Yellow)
    C.PaintRect(Canvas, *P(-4.9, -0.5), *P(-3.5, -0.42), Yellow)
    C.ImageDecal("Decal_Floor", Canvas, (0, (Y1 + Y0 - 1.6) / 2, 0.12), (0, 0, 1), (2 * Ri, Y1 - Y0 + 1.6), Up=(0, 1, 0), Depth=0.08)

    # ---- Interior props: workbench, parts rack, charging post
    Bx0 = Ri - 0.55
    C.Box("BenchTop", (0.8, 2.6, 0.06), (Bx0 - 0.05, 2.2, 0.95), (0, 0, 0), Equipment, "Interior", Bevel=0.01)
    for Yy in (1.0, 3.4):
        C.Box("BenchLegs%d" % int(Yy), (0.7, 0.06, 0.92), (Bx0 - 0.05, Yy, 0.46 + 0.12), (0, 0, 0), Frame, "Interior", Bevel=0.008)
    C.Box("BenchDrawers", (0.7, 0.8, 0.7), (Bx0 - 0.05, 1.5, 0.47 + 0.12), (0, 0, 0), Orange, "Interior", Bevel=0.012)
    for k in range(3):
        C.Box("DrawerLine%d" % k, (0.02, 0.7, 0.015), (Bx0 - 0.41, 1.5, 0.35 + k * 0.22), (0, 0, 0), Frame, "Interior", Bevel=0.0)
    C.Box("BenchBoard", (0.05, 2.6, 1.1), (Ri - 0.3, 2.2, 1.6), (0, 0, 0), Equipment, "Interior", Bevel=0.01)
    C.Box("BenchLamp", (0.2, 2.2, 0.06), (Bx0 - 0.1, 2.2, 2.2), (0, 0, 0), Frame, "Interior", Bevel=0.01)
    C.Box("BenchLampLens", (0.14, 2.0, 0.02), (Bx0 - 0.1, 2.2, 2.165), (0, 0, 0), Warm, "Lamps", Bevel=0.0)
    C.Box("Toolbox", (0.35, 0.5, 0.22), (Bx0 - 0.1, 2.9, 1.09), (0, 0, 0), Orange, "Interior", Bevel=0.015)
    # Parts rack with containers
    Rx = Ri - 0.75
    for Yy in (-1.0, -3.6):
        for Xx in (Rx - 0.45, Rx + 0.45):
            C.Box("RackPost%d%d" % (int(Yy), int(Xx * 10)), (0.06, 0.06, 2.4), (Xx, Yy, 1.32), (0, 0, 0), Frame, "Interior", Bevel=0.0)
    for k, Z in enumerate((0.45, 1.25, 2.05)):
        C.Box("RackShelf%d" % k, (1.0, 2.7, 0.04), (Rx, -2.3, Z), (0, 0, 0), Frame, "Interior", Bevel=0.005)
        for j in range(3):
            if (k + j) % 4 == 3:
                continue
            Wb = 0.7 if (k + j) % 2 == 0 else 0.55
            C.Box("RackBin%d%d" % (k, j), (Wb, 0.7, 0.42 if k < 2 else 0.32), (Rx, -3.1 + j * 0.85, Z + 0.23 - (0.05 if k == 2 else 0)),
                  (0, 0, (k * 7 + j * 5) % 9 - 4), Equipment if (k + j) % 2 else Trim, "Interior", Bevel=0.02)
    # Charging post on the other wall
    Cxp = -Ri + 0.5
    C.Box("Charger", (0.5, 0.7, 1.5), (Cxp, -1.3, 0.87), (0, 0, 0), Equipment, "Interior", Bevel=0.03, Segments=2)
    C.Box("ChargerFace", (0.02, 0.4, 0.3), (Cxp + 0.255, -1.3, 1.25), (0, 0, 0), Frame, "Interior", Bevel=0.0)
    C.Box("ChargerLight", (0.02, 0.12, 0.05), (Cxp + 0.262, -1.3, 1.34), (0, 0, 0), Sign, "Lamps", Bevel=0.0)
    C.Tube("ChargeCable", [(Cxp + 0.2, -1.05, 0.95), (Cxp + 0.5, -0.9, 0.7), (Cxp + 0.75, -0.8, 0.2), (Cxp + 1.1, -0.5, 0.15),
                           (Cxp + 1.2, -0.1, 0.16), (Cxp + 0.9, 0.2, 0.15)], 0.04, Rubber, "Interior", 8)
    C.TextDecal("Decal_Charger", "1 CHARGE", C.STENCIL_BLACK, (Cxp + 0.25, -1.3, 1.5), (1, 0, 0), 0.07, Depth=0.05)

    # ---- Outside: berms, a cable run and an electrical box
    Berms = [Berm("Berm%d" % Side, Side, BermMat, "Berms") for Side in (-1, 1)]
    C.Box("PowerBox", (0.6, 0.35, 0.8), (Ri + 0.5, Y0 - 0.9, 0.5), (0, 0, 0), Equipment, "Shell", Bevel=0.02)
    C.Box("PowerBoxStand", (0.1, 0.1, 0.5), (Ri + 0.5, Y0 - 0.9, 0.25), (0, 0, 0), Frame, "Shell", Bevel=0.0)
    C.Box("PowerBoxLight", (0.1, 0.02, 0.05), (Ri + 0.62, Y0 - 1.08, 0.8), (0, 0, 0), Sign, "Lamps", Bevel=0.0)

    # ---- Lamps: one wide downlight for each row of ceiling strips, and the flood over the door
    for i, Y in enumerate((-5.25, -1.75, 1.75, 5.25)):
        C.Lamp("CeilingLamp%d" % i, (0.0, Y, Zs + Ri - 0.4), (0, 0, -1), Candela=3200.0, Color=(0.92, 0.96, 1.0), Cone=130.0, Blend=0.6)
    Down = (0.0, -math.sin(math.radians(18)), -math.cos(math.radians(18)))
    C.Lamp("DoorFlood", (0.0, Hc[1] - 0.1, Hc[2] - 0.2), Down, Candela=8000.0, Color=(0.92, 0.96, 1.0), Cone=100.0, Blend=0.5)

    # ---- Collision: the arch in ten slabs, the walls under it, the floor, the back wall, the apron,
    # the jambs and berms beside the door, and the props inside along the walls
    Slabs = 10
    Inner, Outer = Ri, Ro + 0.1
    for k in range(Slabs):
        Mid = math.pi * (k + 0.5) / Slabs
        R = (Inner + Outer) * 0.5
        Width = 2.0 * Outer * math.tan(math.pi / (2 * Slabs)) + 0.05
        C.CollisionBox("Arch%d" % k, (Width, Y1 - Y0 + 0.4, Outer - Inner), (R * math.cos(Mid), 0.0, Zs + R * math.sin(Mid)),
                       (0, 90.0 - math.degrees(Mid), 0))
    for Side in (-1, 1):
        C.CollisionBox("StemWall%d" % Side, (0.55, Y1 - Y0 + 0.3, Zs + 0.08), (Side * (Ri + 0.22), 0.0, (Zs + 0.08) / 2 - 0.04))
        C.CollisionBox("Jamb%d" % Side, (0.84, 0.46, Zs + 1.6), (Side * (Ri + 0.27), Y0 - 0.2, (Zs + 1.6) / 2))
    C.CollisionBox("Floor", (2 * Ri, Y1 - Y0, 0.12), (0.0, 0.0, 0.06))
    C.CollisionHull("BackWall", [(P[0], Y, P[1]) for P in Outline for Y in (Y1 - 0.02, Y1 + 0.24)])
    C.CollisionHull("Apron", [(X, Y, Z) for (Y, Z) in ((Y0 - 1.6, -0.02), (Y0, -0.02), (Y0, 0.12), (Y0 - 1.1, 0.12)) for X in (-Ri - 0.2, Ri + 0.2)])
    for B in Berms:
        C.CollisionHull(B.name, [tuple(V.co) for V in B.data.vertices])
    C.CollisionBox("Bench", (0.8, 2.6, 1.0), (Bx0 - 0.05, 2.2, 0.5))
    C.CollisionBox("Rack", (1.0, 2.75, 2.5), (Rx, -2.3, 1.25))
    C.CollisionBox("Charger", (0.5, 0.7, 1.6), (Cxp, -1.3, 0.8))
    C.CollisionBox("PowerBox", (0.6, 0.35, 0.9), (Ri + 0.5, Y0 - 0.9, 0.45))
    C.TextDecal("Decal_Power", "PWR 2", C.STENCIL_BLACK, (Ri + 0.45, Y0 - 1.075, 0.62), (0, -1, 0), 0.1, Depth=0.05)
    C.Tube("PowerCable", [(Ri + 0.5, Y0 - 0.9, 0.1), (Ri + 0.5, Y0 - 1.4, 0.04), (Ri + 1.6, Y0 - 2.6, 0.04), (Ri + 4.0, Y0 - 3.0, 0.04)],
           0.035, Rubber, "Shell", 6)


if __name__ == "__main__":
    C.Main(Build, Name, FigureAt=(3.6, -8.8, 0.0), CameraDirection=(-0.55, -0.78, 0.32), SunDirection=(-0.85, -0.42, 0.3),
           Views=({"CameraDirection": (0.15, -0.98, 0.12), "Target": (0, -2, 2.2), "Distance": 0.55},
                  {"CameraDirection": (0.6, 0.72, 0.4)}))
