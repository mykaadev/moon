"""LightMast: a self-powered light tower with a strong four-lamp head.

A battery cabinet on a skid with four outrigger jacks and a small tilted solar panel, a
telescoping three-stage mast 6 m tall with a cable spiraling down it, and a lamp bar with
four hooded floodlights that glow at full strength, aimed down toward the front, and a red
beacon on top. Origin at the bottom center; the lamps face -Y.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import StructuresCommon as C
from mathutils import Matrix, Vector

Name = "LightMast"

MastBase = 0.95
Stages = ((0.095, 2.2), (0.075, 2.0), (0.058, 1.9))
LampTilt = 22.0


def Build():
    M = C.Mat
    Body = M("M_MastBody", C.SAFETY_ORANGE, 0.0, 0.5, Pattern="panels", PanelSize=(0.6, 0.7), LineWidth=0.006, LineDark=0.35, Tone=0.03,
             Wear=0.6, WearColor=(0.32, 0.32, 0.32), Decals=True, Density=1.3)
    Paint = M("M_MastPaint", (0.66, 0.66, 0.64), 0.1, 0.45, Wear=0.5, Decals=True)
    Steel = M("M_MastSteel", (0.42, 0.43, 0.43), 0.8, 0.4, Wear=0.4, WearColor=(0.6, 0.6, 0.6), Dust=1.0, Density=0.7)
    Dark = M("M_MastHousing", (0.05, 0.052, 0.056), 0.4, 0.5, Wear=0.6, WearColor=(0.25, 0.25, 0.25), Dust=0.7, Density=0.8)
    Cells = M("M_MastCells", (0.012, 0.018, 0.045), 0.25, 0.12, Pattern="cells", PanelSize=(0.125, 0.125), Tone=0.06, Accent=(0.03, 0.05, 0.11),
              Dust=0.5, Ao=0.4, Density=1.4)
    Rubber = M("M_MastRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.3, Density=0.5)
    Lamp = M("M_MastLampGlow", (0.95, 0.95, 0.95), 0.0, 0.05, Emission=(1.0, 0.97, 0.92), Strength=20.0, Dust=0.0, Ao=0.0, Density=0.4)
    Beacon = M("M_MastBeaconGlow", (0.6, 0.05, 0.03), 0.0, 0.2, Emission=(1.0, 0.08, 0.04), Strength=12.0, Dust=0.0, Ao=0.0, Density=0.3)

    # ---- Skid, outriggers and jacks
    for Side in (-1, 1):
        C.Beam("SkidRail%d" % Side, (-0.95, Side * 0.55, 0.08), (0.95, Side * 0.55, 0.08), 0.1, 0.12, Steel, "Base", Bevel=0.008)
    for k, X in enumerate((-0.8, 0.0, 0.8)):
        C.Beam("SkidCross%d" % k, (X, -0.6, 0.17), (X, 0.6, 0.17), 0.08, 0.06, Steel, "Base", Bevel=0.006)
    for k in range(4):
        Sx = 1 if k in (0, 3) else -1
        Sy = 1 if k < 2 else -1
        Root = Vector((Sx * 0.8, Sy * 0.5, 0.2))
        Tip = Vector((Sx * 1.45, Sy * 1.15, 0.3))
        C.Beam("Outrigger%d" % k, tuple(Root), tuple(Tip), 0.09, 0.09, Body, "Base", Bevel=0.008)
        C.Cylinder("JackTube%d" % k, 0.05, 0.52, (Tip.x, Tip.y, 0.03), (0, 0, 0), Steel, "Base", Sides=10)
        C.Cylinder("JackPad%d" % k, 0.17, 0.04, (Tip.x, Tip.y, 0.0), (0, 0, 0), Steel, "Base", Sides=12, Bevel=0.008)
        C.Cylinder("JackCrank%d" % k, 0.025, 0.12, (Tip.x, Tip.y, 0.54), (0, 0, 0), Dark, "Base", Sides=6)

    # ---- Battery cabinet with vents, a door, a status panel and markings
    C.Box("Cabinet", (1.5, 0.95, 0.72), (0.0, 0.0, 0.2 + 0.36), (0, 0, 0), Body, "Base", Bevel=0.03, Segments=2)
    C.Box("CabinetLid", (1.56, 1.01, 0.05), (0.0, 0.0, 0.945), (0, 0, 0), Paint, "Base", Bevel=0.012)
    for Side in (-1, 1):
        for k in range(4):
            C.Box("Vent%d%d" % (Side, k), (0.02, 0.36, 0.03), (Side * 0.755, 0.1, 0.45 + k * 0.07), (0, 0, 0), Dark, "Base", Bevel=0.0)
    C.Box("DoorSeamA", (0.012, 0.02, 0.52), (-0.1, -0.476, 0.56), (0, 0, 0), Dark, "Base", Bevel=0.0)
    C.Box("Handle", (0.14, 0.04, 0.03), (0.12, -0.49, 0.72), (0, 0, 0), Steel, "Base", Bevel=0.006)
    C.Box("StatusPanel", (0.26, 0.02, 0.16), (-0.45, -0.478, 0.74), (0, 0, 0), Dark, "Base", Bevel=0.0)
    C.Box("StatusLed", (0.05, 0.02, 0.03), (-0.5, -0.488, 0.77), (0, 0, 0), Beacon, "Glow", Bevel=0.0)
    C.Box("StatusLed2", (0.05, 0.02, 0.03), (-0.4, -0.488, 0.77), (0, 0, 0), Lamp, "Glow", Bevel=0.0)
    C.TextDecal("Decal_Id", "LM-3", C.STENCIL_BLACK, (0.32, -0.476, 0.48), (0, -1, 0), 0.13, Depth=0.03)
    C.TextDecal("Decal_Lift", "NO LIFT", C.STENCIL_BLACK, (0.0, 0.476, 0.62), (0, 1, 0), 0.07, Depth=0.03)
    C.TextDecal("Decal_Side", "48 V", C.STENCIL_BLACK, (-0.751, -0.25, 0.42), (-1, 0, 0), 0.07, Depth=0.03)

    # ---- Small solar panel over the cabinet, tilted toward the front
    PanelRot = (25, 0, 0)
    C.Box("SolarCells", (1.3, 0.7, 0.012), (0.0, 0.12, 1.31), PanelRot, Cells, "Base", Bevel=0.0, Mapping=("local",), PresetUv=True,
          DeleteBottom=True)
    C.Frame("SolarFrame", 1.34, 0.74, 0.03, 0.04, (0.0, 0.12, 1.305), (25 - 90, 0, 0), Steel, "Base", Bevel=0.003)
    C.Box("SolarBack", (1.3, 0.7, 0.012), (0.0, 0.12 + 0.005, 1.295), PanelRot, Paint, "Base", Bevel=0.0)
    for Side in (-1, 1):
        C.Strut("SolarLegFront%d" % Side, (Side * 0.55, -0.15, 0.97), (Side * 0.55, -0.15, 1.15), 0.02, Steel, "Base", 6)
        C.Strut("SolarLegBack%d" % Side, (Side * 0.55, 0.38, 0.97), (Side * 0.55, 0.38, 1.43), 0.02, Steel, "Base", 6)

    # ---- Telescoping mast, with a hinge base and collars
    Mx, My = 0.0, 0.2
    C.Box("MastBracket", (0.3, 0.26, 0.3), (Mx, My + 0.42, 0.75), (0, 0, 0), Steel, "Mast", Bevel=0.015)
    C.Cylinder("Hinge", 0.06, 0.34, (Mx - 0.17, My + 0.42, 0.88), (0, 90, 0), Dark, "Mast", Sides=10)
    Z = MastBase
    Mast = []
    for k, (R, L) in enumerate(Stages):
        C.Cylinder("MastStage%d" % k, R, L + 0.15, (Mx, My + 0.42, Z), (0, 0, 0), Paint if k % 2 == 0 else Steel, "Mast", Sides=14)
        C.Cylinder("MastCollar%d" % k, R + 0.022, 0.09, (Mx, My + 0.42, Z + L + 0.06), (0, 0, 0), Dark, "Mast", Sides=14, Bevel=0.008)
        Z += L
    Top = Z + 0.15
    C.TextDecal("Decal_Mast", "MAX 6 M", C.STENCIL_BLACK, (Mx, My + 0.42 - 0.096, 1.6), (0, -1, 0), 0.06, Depth=0.05)
    # Cable spiraling down the mast into the cabinet
    Pts = []
    for k in range(40):
        t = k / 39
        Zk = Top - 0.25 - t * (Top - 1.4)
        a = t * 2 * math.pi * 5
        Rk = 0.13 - 0.03 * (1 - t)
        Pts.append((Mx + Rk * math.cos(a), My + 0.42 + Rk * math.sin(a), Zk))
    Pts += [(Mx + 0.1, My + 0.25, 1.15), (Mx + 0.2, My + 0.12, 0.98)]
    C.Tube("Cable", Pts, 0.018, Rubber, "Mast", 6)

    # ---- Lamp bar with four hooded floods aimed down toward the front
    Hx, Hy, Hz = Mx, My + 0.42, Top + 0.12
    C.Beam("LampBar", (Hx - 0.85, Hy, Hz), (Hx + 0.85, Hy, Hz), 0.1, 0.1, Steel, "Lamps", Bevel=0.008)
    C.Box("LampBarMount", (0.22, 0.22, 0.2), (Hx, Hy, Hz - 0.08), (0, 0, 0), Dark, "Lamps", Bevel=0.012)
    Turn = Matrix.Rotation(math.radians(LampTilt), 4, "X")
    for k, X in enumerate((-0.62, -0.2, 0.2, 0.62)):
        for Row, Dz in enumerate((0.27, -0.2)):
            if Row == 1 and k in (0, 3):
                continue
            Center = Vector((Hx + X, Hy - 0.06, Hz + Dz))
            Rot = (LampTilt, 0, 0)

            def At(Local):
                return tuple(Center + (Turn @ Vector(Local)))

            Tag = "%d%d" % (k, Row)
            C.Box("LampHousing" + Tag, (0.36, 0.2, 0.3), At((0, 0.02, 0)), Rot, Dark, "Lamps", Bevel=0.018, Segments=2)
            C.Box("LampLens" + Tag, (0.3, 0.02, 0.24), At((0, -0.085, 0)), Rot, Lamp, "Glow", Bevel=0.0)
            C.Box("LampHood" + Tag, (0.38, 0.16, 0.025), At((0, -0.15, 0.155)), Rot, Dark, "Lamps", Bevel=0.006)
            for j in range(4):
                C.Box("LampFin%s%d" % (Tag, j), (0.012, 0.07, 0.26), At((-0.12 + j * 0.08, 0.155, 0)), Rot, Dark, "Lamps", Bevel=0.0)
            C.Box("LampYoke" + Tag, (0.04, 0.12, 0.08), At((0, 0.12, -0.16)), Rot, Steel, "Lamps", Bevel=0.005)
    # One spot for the six floods, aimed as they are; the scene's Emissive Scale brightens it with the lenses
    Aim = Turn @ Vector((0.0, -1.0, 0.0))
    C.Lamp("Floods", (Hx, Hy - 0.2, Hz), tuple(Aim), Candela=6000.0, Color=(1.0, 0.97, 0.92), Cone=80.0, Blend=0.5)

    # Collision: the skid with its cabinet, the four jacks, the mast and the lamp head
    C.CollisionBox("Cabinet", (1.9, 1.2, 1.0), (0.0, 0.0, 0.5))
    for k in range(4):
        Sx = 1 if k in (0, 3) else -1
        Sy = 1 if k < 2 else -1
        C.CollisionBox("Jack%d" % k, (0.4, 0.4, 0.62), (Sx * 1.45, Sy * 1.15, 0.31))
    C.CollisionBox("Mast", (0.3, 0.3, Top - 0.95), (Mx, My + 0.42, (Top + 0.95) / 2))
    C.CollisionBox("Head", (1.9, 0.55, 0.85), (Hx, Hy - 0.05, Hz + 0.05))
    C.Strut("BeaconStem", (Hx, Hy, Hz + 0.05), (Hx, Hy, Hz + 0.6), 0.02, Steel, "Lamps", 6)
    C.Cylinder("BeaconBase", 0.06, 0.04, (Hx, Hy, Hz + 0.6), (0, 0, 0), Dark, "Lamps", Sides=10)
    C.Lathe("Beacon", [(0.0, 0.0), (0.05, 0.0), (0.05, 0.05), (0.03, 0.09), (0.0, 0.1)], (Hx, Hy, Hz + 0.64), (0, 0, 0), Beacon, "Glow",
            Sides=10)


if __name__ == "__main__":
    C.Main(Build, Name, FigureAt=(-1.6, -1.2, 0.0), CameraDirection=(0.5, -0.8, 0.3), SunDirection=(-0.6, -0.7, 0.3),
           Views=({"CameraDirection": (0.3, -0.9, 0.2), "Target": (0, 0.6, 6.4), "Distance": 0.3},
                  {"CameraDirection": (0.5, -0.8, 0.3), "Target": (0, 0, 0.8), "Distance": 0.4},
                  {"CameraDirection": (-0.6, 0.7, 0.35)}))
