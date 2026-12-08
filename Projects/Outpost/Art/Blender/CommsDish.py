"""CommsDish: a 3 m dish antenna on a mast, on a concrete base with an equipment cabinet.

A paneled parabolic reflector with a ribbed back, a feed horn on four struts, an elevation
yoke on an azimuth turntable, a 4.4 m tubular mast with a ladder and cable tray, and a
footing with the radio cabinet, its cable and a warning sign. The dish looks up 40 degrees
toward the front. Origin at the bottom center; the front faces -Y.

The mount and the dish move in the game: the mount is the part PART_Mount, which turns about
the mast's axis, and the dish is the part PART_Dish under it, which tilts about the elevation
axle. Base and mast are the body.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import StructuresCommon as C
from mathutils import Matrix, Vector

Name = "CommsDish"

DishRadius = 1.5
Focal = 1.2
Elevation = 40.0
MastTop = 4.6


def Build():
    M = C.Mat
    Dish = M("M_CommsDishWhite", (0.74, 0.74, 0.72), 0.0, 0.55, Pattern="panels", PanelSize=(0.59, 0.55), LineWidth=0.012, LineDark=0.4,
             Tone=0.03, Wear=0.3, Dust=0.9, Decals=True, Atlas=1)
    Paint = M("M_CommsPaint", (0.62, 0.62, 0.6), 0.1, 0.5, Pattern="panels", PanelSize=(1.0, 1.0), LineWidth=0.008, LineDark=0.3,
              Tone=0.02, Wear=0.6, Decals=True, Atlas=0)
    Steel = M("M_CommsSteel", (0.2, 0.205, 0.21), 0.6, 0.45, Wear=0.8, WearColor=C.BARE_METAL, Atlas=0, Density=0.8)
    Concrete = M("M_CommsConcrete", (0.24, 0.23, 0.21), 0.0, 0.9, Pattern="concrete", PanelSize=(5.0, 5.0), LineWidth=0.02, Tone=0.04,
                 Wear=0.4, WearColor=(0.3, 0.29, 0.27), Decals=True, Atlas=0)
    Cabinet = M("M_CommsCabinet", (0.68, 0.68, 0.65), 0.0, 0.5, Pattern="panels", PanelSize=(0.62, 0.62), LineWidth=0.006, LineDark=0.3,
                Wear=0.5, Decals=True, Atlas=0, Density=1.3)
    Orange = M("M_CommsSafetyOrange", C.SAFETY_ORANGE, 0.0, 0.5, Wear=0.8, WearColor=(0.3, 0.3, 0.3), Atlas=0)
    Gold = M("M_CommsFoilGold", C.GOLD_FOIL, 1.0, 0.3, Pattern="foil", PanelSize=(0.3, 0.3), LineWidth=0.006, LineDark=0.3, Tone=0.08,
             Dust=0.4, Atlas=0)
    Bare = M("M_CommsBareMetal", C.BARE_METAL, 1.0, 0.35, Dust=1.0, Atlas=0, Density=0.6)
    Rubber = M("M_CommsRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.3, Atlas=0, Density=0.5)
    Led = M("M_CommsLedGlow", (0.05, 0.4, 0.1), 0.0, 0.2, Emission=(0.15, 1.0, 0.3), Strength=6.0, Dust=0.0, Ao=0.0, Atlas=0, Density=0.2)
    Beacon = M("M_CommsBeaconGlow", (0.6, 0.05, 0.03), 0.0, 0.2, Emission=(1.0, 0.08, 0.04), Strength=12.0, Dust=0.0, Ao=0.0, Atlas=0,
               Density=0.2)

    # ---- Footing
    C.Box("Footing", (2.2, 2.2, 0.3), (0, 0, 0.12), (0, 0, 0), Concrete, "Base", Bevel=0.04, DeleteBottom=True)
    C.Box("Plinth", (0.9, 0.9, 0.2), (0, 0, 0.36), (0, 0, 0), Concrete, "Base", Bevel=0.03)
    C.Cylinder("MastFlange", 0.36, 0.06, (0, 0, 0.46), (0, 0, 0), Steel, "Base", Sides=20, Bevel=0.012)
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        C.Cylinder("FlangeBolt%d" % k, 0.025, 0.07, (0.29 * math.cos(a), 0.29 * math.sin(a), 0.5), (0, 0, 0), Bare, "Base", Sides=6)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        C.Box("Gusset%d" % k, (0.05, 0.3, 0.32), (0.25 * math.cos(a), 0.25 * math.sin(a), 0.66), (0, 0, math.degrees(a) - 90), Steel, "Base",
              Bevel=0.008, Taper=(1.0, 0.2))

    # ---- Mast with a ladder and a cable tray
    C.Cylinder("Mast", 0.17, MastTop - 0.5, (0, 0, 0.5), (0, 0, 0), Paint, "Mast", Sides=20, Radius2=0.13)
    for k, Z in enumerate((1.8, 3.2)):
        C.Lathe("MastBand%d" % k, [(0.14, Z - 0.05), (0.19, Z - 0.05), (0.19, Z + 0.05), (0.14, Z + 0.05)], (0, 0, 0), (0, 0, 0), Steel,
                "Mast", Sides=20)
    Lx = 0.3
    for Side in (-1, 1):
        C.Strut("LadderRail%d" % Side, (Lx, Side * 0.2, 0.48), (Lx - 0.06, Side * 0.2, MastTop - 0.3), 0.022, Orange, "Mast", 6)
    for k in range(13):
        Z = 0.8 + k * 0.3
        X = Lx - 0.06 * (Z - 0.48) / (MastTop - 0.78)
        C.Strut("Rung%d" % k, (X, -0.2, Z), (X, 0.2, Z), 0.016, Bare, "Mast", 6)
        if k % 4 == 1:
            for Side in (-1, 1):
                C.Strut("LadderStay%d%d" % (k, Side), (X, Side * 0.2, Z), (0.12, Side * 0.06, Z), 0.015, Steel, "Mast", 5)
    C.Box("CableTray", (0.08, 0.12, MastTop - 1.0), (-0.21, 0.0, 0.5 + (MastTop - 1.0) / 2), (0, -0.7, 0), Steel, "Mast", Bevel=0.008)
    C.Tube("TrayCable", [(-0.21, 0.0, 0.5), (-0.21, 0.0, MastTop - 0.5)], 0.03, Rubber, "Mast", 6)

    # ---- Turntable, yoke and the elevation axle
    C.Cylinder("Turntable", 0.34, 0.32, (0, 0, MastTop), (0, 0, 0), Steel, "Mount", Sides=24, Bevel=0.02)
    C.Cylinder("TurntableRing", 0.38, 0.06, (0, 0, MastTop + 0.06), (0, 0, 0), Paint, "Mount", Sides=24, Bevel=0.01)
    C.Box("DriveBox", (0.34, 0.26, 0.24), (0.36, 0.1, MastTop + 0.2), (0, 0, 0), Paint, "Mount", Bevel=0.02)
    C.Box("YokeBase", (0.9, 0.36, 0.12), (0, 0, MastTop + 0.38), (0, 0, 0), Steel, "Mount", Bevel=0.015)
    Axle = Vector((0, 0, MastTop + 1.05))
    for Side in (-1, 1):
        C.Box("YokeArm%d" % Side, (0.1, 0.3, 0.75), (Side * 0.4, 0, MastTop + 0.75), (0, 0, 0), Steel, "Mount", Bevel=0.015,
              Taper=(1.0, 0.6))
        C.Cylinder("AxleHub%d" % Side, 0.13, 0.1, (Side * 0.45 - (0.05 if Side > 0 else -0.05), 0, Axle.z), (0, 90, 0), Paint, "Mount",
                   Sides=16, Bevel=0.01)
    C.Cylinder("ElevationMotor", 0.1, 0.22, (0.5, 0, Axle.z), (0, 90, 0), Orange, "Mount", Sides=12, Bevel=0.01)

    # ---- The dish, turned to look up toward the front
    Rot = Matrix.Rotation(math.radians(90 - Elevation), 4, "X")
    Axis = (Rot @ Vector((0, 0, 1))).normalized()
    Vertex = Axle + Axis * 0.3
    Depth = DishRadius ** 2 / (4 * Focal)
    Front = [(0.0, 0.0)]
    for k in range(1, 9):
        r = DishRadius * k / 8
        Front.append((r, r * r / (4 * Focal)))
    Profile = [(0.0, -0.05)] + [(r, z - 0.05 - 0.02 * (r / DishRadius)) for r, z in Front[1:]] + [(DishRadius + 0.04, Depth)] + list(reversed(Front[1:])) + [(0.0, 0.0)]
    Erot = (90 - Elevation, 0, 0)
    C.Lathe("Reflector", Profile, tuple(Vertex), Erot, Dish, "Dish", Sides=32, BevelAngle=50,
            Mapping=("cyl", tuple(Vertex), tuple(Axis), DishRadius, True))
    C.Lathe("Rim", [(DishRadius - 0.01, Depth - 0.03), (DishRadius + 0.05, Depth - 0.03), (DishRadius + 0.05, Depth + 0.02),
                    (DishRadius - 0.01, Depth + 0.02)], tuple(Vertex), Erot, Steel, "Dish", Sides=32, Pieces=4)
    # Back ribs and the hub
    C.Cylinder("Hub", 0.32, 0.22, tuple(Vertex - Axis * 0.25), Erot, Steel, "Dish", Sides=16, Bevel=0.015)
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        Radial = Rot @ Vector((math.cos(a), math.sin(a), 0))
        Pts = []
        for j in range(5):
            r = 0.3 + (DishRadius - 0.35) * j / 4
            Pts.append(Vertex + Axis * (r * r / (4 * Focal) - 0.115 - 0.02 * r / DishRadius) + Radial * r)
        for j in range(4):
            C.Beam("BackRib%d%d" % (k, j), tuple(Pts[j]), tuple(Pts[j + 1] + (Pts[j + 1] - Pts[j]).normalized() * 0.02), 0.05, 0.1,
                   Steel, "Dish", Up=tuple(Axis))
    # Feed on four struts
    Feed = Vertex + Axis * Focal
    for k in range(4):
        a = math.radians(45 + 90 * k)
        Radial = Rot @ Vector((math.cos(a), math.sin(a), 0))
        Rim = Vertex + Axis * (Depth - 0.02) + Radial * (DishRadius - 0.05)
        C.Strut("FeedStrut%d" % k, tuple(Rim), tuple(Feed + Axis * 0.08 + Radial * 0.1), 0.022, Steel, "Dish", 6)
    C.Cylinder("FeedHorn", 0.14, 0.26, tuple(Feed - Axis * 0.22), Erot, Gold, "Dish", Sides=14, Radius2=0.07)
    C.Box("FeedBox", (0.2, 0.2, 0.22), tuple(Feed + Axis * 0.14), Erot, Paint, "Dish", Bevel=0.015)
    C.Cylinder("FeedCap", 0.08, 0.05, tuple(Feed + Axis * 0.25), Erot, Steel, "Dish", Sides=12)
    # Counterweight behind the dish
    C.Box("Counterweight", (0.5, 0.26, 0.26), tuple(Axle - Axis * 0.65), Erot, Steel, "Dish", Bevel=0.02)
    C.Strut("CounterArm", tuple(Vertex - Axis * 0.3), tuple(Axle - Axis * 0.55), 0.05, Steel, "Dish", 8)
    # Beacon on a whip at the top of the yoke
    C.Strut("BeaconStem", (-0.4, 0.0, MastTop + 1.12), (-0.4, 0.0, MastTop + 1.6), 0.018, Steel, "Mount", 6)
    C.Cylinder("Beacon", 0.05, 0.08, (-0.4, 0.0, MastTop + 1.6), (0, 0, 0), Beacon, "Mount", Sides=10)
    # A label on the dish face
    Label = Vertex + Axis * (0.6 ** 2 / (4 * Focal)) + (Rot @ Vector((0, -1, 0))) * 0.62
    C.TextDecal("Decal_Dish", "OUTPOST LINK 1", C.STENCIL_BLACK, tuple(Label), tuple(Axis), 0.1, Up=tuple(Rot @ Vector((0, 1, 0))),
                Depth=0.12)

    # ---- Radio cabinet, its cable and a warning sign
    Cx, Cy, Fy = 0.55, -0.75, -1.0
    C.Box("Cabinet", (1.0, 0.5, 1.25), (Cx, Cy, 0.27 + 0.625), (0, 0, 0), Cabinet, "Base", Bevel=0.025, Segments=2)
    C.Box("CabinetRoof", (1.1, 0.6, 0.05), (Cx, Cy, 0.27 + 1.27), (0, 0, 0), Paint, "Base", Bevel=0.01)
    C.Box("CabinetDoorSeam", (0.015, 0.02, 1.0), (Cx, Fy - 0.005, 0.92), (0, 0, 0), Steel, "Base", Bevel=0.0)
    for k in range(5):
        C.Box("Vent%d" % k, (0.3, 0.02, 0.025), (Cx - 0.25, Fy - 0.005, 1.25 - k * 0.06), (0, 0, 0), Steel, "Base", Bevel=0.0)
    C.Box("CabinetHandle", (0.03, 0.05, 0.18), (Cx + 0.12, Fy - 0.02, 0.95), (0, 0, 0), Bare, "Base", Bevel=0.008)
    for k in range(3):
        C.Box("CabinetLed%d" % k, (0.035, 0.02, 0.025), (Cx + 0.28 + k * 0.05, Fy - 0.005, 1.42), (0, 0, 0), Led, "Base", Bevel=0.0)
    C.TextDecal("Decal_Cabinet", "COMMS 1", C.STENCIL_BLACK, (Cx + 0.27, Fy, 1.28), (0, -1, 0), 0.06, Depth=0.03)
    C.Tube("CabinetCable", [(Cx - 0.3, Cy + 0.1, 1.5), (Cx - 0.45, Cy + 0.25, 1.75), (-0.15, -0.15, 1.5), (-0.2, -0.02, 1.0),
                            (-0.21, 0.0, 0.55)], 0.03, Rubber, "Base", 6)
    Sign = C.NewCanvas(256, 256)
    C.PaintRect(Sign, 0, 0, 256, 256, (0.72, 0.72, 0.7))
    C.PaintLines(Sign, [((128, 228), (24, 48)), ((24, 48), (232, 48)), ((232, 48), (128, 228))], C.SAFETY_ORANGE, 18)
    C.PaintText(Sign, "RF", 128, 84, 48, C.STENCIL_BLACK, 0.22, Center=True)
    C.PaintText(Sign, "HAZARD", 128, 10, 26, C.STENCIL_BLACK, 0.2, Center=True)
    C.Box("SignPlate", (0.32, 0.02, 0.32), (-0.36, -0.12, 1.4), (0, 0, 0), Cabinet, "Mast", Bevel=0.004)
    C.Strut("SignBracket", (-0.36, -0.11, 1.4), (-0.12, -0.06, 1.4), 0.012, Steel, "Mast", 5)
    C.ImageDecal("Decal_RfSign", Sign, (-0.36, -0.13, 1.4), (0, -1, 0), (0.3, 0.3), Depth=0.012)
    C.TextDecal("Decal_Footing", "C1", C.STENCIL_BLACK, (-0.7, -1.1, 0.15), (0, -1, 0), 0.12, Depth=0.05)

    # ---- Collision: the footing, the mast and the cabinet; the turning mount and dish have none
    C.CollisionBox("Footing", (2.2, 2.2, 0.46), (0.0, 0.0, 0.23))
    C.CollisionBox("Mast", (0.42, 0.42, MastTop), (0.0, 0.0, MastTop / 2))
    C.CollisionBox("Cabinet", (1.1, 0.6, 1.3), (Cx, Cy, 0.27 + 0.65))


if __name__ == "__main__":
    C.Main(Build, Name, Pieces=(("Mount", "PART_Mount", (0.0, 0.0, MastTop), None), ("Dish", "PART_Dish", (0.0, 0.0, MastTop + 1.05), "Mount")),
           FigureAt=(-1.6, -1.6, 0.0), CameraDirection=(0.55, -0.78, 0.3), SunDirection=(-0.6, -0.7, 0.3),
           Views=({"CameraDirection": (0.3, -0.9, 0.45), "Target": (0, -0.6, 5.4), "Distance": 0.45},
                  {"CameraDirection": (-0.6, 0.72, 0.4)},
                  {"CameraDirection": (0.4, -0.9, 0.1), "Target": (0.3, -0.6, 0.9), "Distance": 0.35}))
