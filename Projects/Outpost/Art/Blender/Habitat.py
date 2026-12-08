"""Habitat: a two-story cylindrical habitat module lying on its side on two leg saddles.

A 6.4 m wide, 12.8 m long pressure hull with domed ends, ribs and quilted shielding
blankets on top, two rows of warm windows, an airlock vestibule with a hatch, a landing and
stairs at the front, a berthing port at one end, radiators and an antenna mast on top, and
two pressure tanks slung underneath. Origin at the bottom center; the front faces -Y.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import StructuresCommon as C
from mathutils import Vector

Name = "Habitat"

R = 3.2          # hull radius
Zc = 4.6         # hull axis height
HalfLength = 5.0 # straight part, each side of the center
Dome = 1.4       # dome depth at each end
HatchHinge = (1.5 - 0.52, -4.3, 3.32)  # the hatch's hinge line, upright, at its middle


def HullPoint(X, Phi, Offset=0.0):
    """A point on the hull at X, Phi degrees up from the -Y side, Offset meters out; and its normal."""
    P = math.radians(Phi)
    N = (0.0, -math.cos(P), math.sin(P))
    return (X, -(R + Offset) * math.cos(P), Zc + (R + Offset) * math.sin(P)), N


def Build():
    M = C.Mat
    HullPaint = M("M_HabHullWhite", C.WHITE_PAINT, 0.0, 0.5, Pattern="panels", PanelSize=(1.25, 2.5), LineWidth=0.022,
                  LineDark=0.5, Tone=0.035, Wear=0.45, WearColor=(0.4, 0.4, 0.39), Decals=True, Atlas=0)
    Paint = M("M_HabPanelWhite", C.WHITE_PAINT, 0.0, 0.5, Pattern="panels", PanelSize=(0.9, 0.9), LineWidth=0.012,
              LineDark=0.45, Tone=0.035, Wear=0.5, WearColor=(0.4, 0.4, 0.39), Decals=True, Atlas=1)
    Rib = M("M_HabRib", C.LIGHT_GRAY, 0.15, 0.48, Wear=0.7, Atlas=2, Density=0.45)
    Blanket = M("M_HabBlanket", (0.56, 0.50, 0.38), 0.0, 0.92, Pattern="panels", PanelSize=(0.42, 0.42), LineWidth=0.035,
                LineDark=0.3, Tone=0.07, Dust=1.2, Atlas=2)
    Trim = M("M_HabTrim", C.LIGHT_GRAY, 0.15, 0.48, Pattern="panels", PanelSize=(3.0, 3.0), Tone=0.02, Wear=0.7, Decals=True, Atlas=1)
    Structure = M("M_HabStructure", C.MID_GRAY, 0.35, 0.5, Wear=0.8, WearColor=C.BARE_METAL, Atlas=2, Density=0.6)
    Bare = M("M_HabBareMetal", C.BARE_METAL, 1.0, 0.32, Wear=0.0, Dust=1.3, Atlas=2, Density=0.5)
    Gold = M("M_HabFoilGold", C.GOLD_FOIL, 1.0, 0.28, Pattern="foil", PanelSize=(0.6, 0.6), LineWidth=0.012, LineDark=0.3,
             Tone=0.08, Dust=0.6, Atlas=2, Density=0.8)
    Orange = M("M_HabSafetyOrange", C.SAFETY_ORANGE, 0.0, 0.5, Wear=0.9, WearColor=(0.3, 0.3, 0.3), Atlas=1)
    Hazard = M("M_HabHazard", C.SAFETY_ORANGE, 0.0, 0.55, Pattern="stripes", PanelSize=(0.1, 1.0), Accent=C.STENCIL_BLACK,
               Tone=0.0, LineDark=0.0, Wear=0.9, Atlas=1)
    Grate = M("M_HabGrate", (0.16, 0.16, 0.165), 0.8, 0.55, Pattern="grate", PanelSize=(0.05, 1.0), LineWidth=0.02, Dust=1.4, Atlas=1)
    Rubber = M("M_HabRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.6, Atlas=2, Density=0.6)
    Radiator = M("M_HabRadiator", (0.76, 0.77, 0.78), 0.35, 0.3, Pattern="panels", PanelSize=(0.11, 4.6), LineWidth=0.03,
                 LineDark=0.18, Tone=0.01, Dust=0.7, Atlas=2, Density=0.6)
    Window = M("M_HabWindowGlow", (0.30, 0.22, 0.14), 0.0, 0.08, Emission=C.WARM_GLOW, Strength=6.0, Dust=0.0, Ao=0.0, Atlas=2, Density=0.25)
    Lamp = M("M_HabLampGlow", (0.9, 0.9, 0.9), 0.0, 0.1, Emission=C.COOL_GLOW, Strength=16.0, Dust=0.0, Ao=0.0, Atlas=2, Density=0.25)
    Beacon = M("M_HabBeaconGlow", (0.6, 0.05, 0.03), 0.0, 0.2, Emission=(1.0, 0.08, 0.04), Strength=10.0, Dust=0.0, Ao=0.0, Atlas=2, Density=0.25)

    # ---- Pressure hull: domed cylinder along X
    Profile = []
    for t in range(0, 91, 10):
        a = math.radians(t)
        Profile.append((R * math.sin(a), -HalfLength - Dome * math.cos(a)))
    for t in range(90, -1, -10):
        a = math.radians(t)
        Profile.append((R * math.sin(a), HalfLength + Dome * math.cos(a)))
    C.Lathe("Hull", Profile, (0, 0, Zc), (0, 90, 0), HullPaint, "Hull", Sides=48, Mapping=("cyl", (0, 0, Zc), (1, 0, 0), R, True))

    # Ribs at the dome joints and between the bays
    for i, X in enumerate((-5.0, -2.5, 0.0, 2.5, 5.0)):
        W = 0.13 if abs(X) < 4.9 else 0.16
        C.Lathe("Rib%d" % i, [(R - 0.03, X - W), (R + 0.12, X - W), (R + 0.12, X + W), (R - 0.03, X + W)],
                (0, 0, Zc), (0, 90, 0), Rib, "Hull", Sides=48, Bevel=0.025, BevelAngle=40, Pieces=8)

    # Quilted shielding blankets over the top, one per bay
    for i, (X0, X1) in enumerate(((-4.87, -2.63), (-2.37, -0.13), (0.13, 2.37), (2.63, 4.87))):
        C.Lathe("Blanket%d" % i, [(R - 0.02, X0), (R + 0.07, X0 + 0.04), (R + 0.07, X1 - 0.04), (R - 0.02, X1)],
                (0, 0, Zc), (0, 90, 0), Blanket, "Hull", Sides=26, Arc=118.0, Start=121.0, CapEnds=True)

    # ---- Windows: two decks on the front, the upper deck on the back
    def AddWindow(Tag, X, Phi, Back=False):
        Loc, N = HullPoint(X, Phi, 0.03)
        Rot = (-Phi, 0, 0)
        F = C.Frame("WinFrame" + Tag, 0.92, 0.62, 0.11, 0.17, Loc, Rot, Rubber, "Windows", Bevel=0.012, Corner=0.1)
        Glass, _ = HullPoint(X, Phi, -0.01)
        G = C.Box("WinGlass" + Tag, (0.74, 0.04, 0.44), Glass, Rot, Window, "Windows", Bevel=0.0)
        Hood, _ = HullPoint(X, Phi + 6.4, 0.08)
        H = C.Box("WinHood" + Tag, (1.0, 0.16, 0.05), Hood, Rot, Trim, "Windows", Bevel=0.01)
        if Back:
            for O, Nm in ((F, "WinFrameB"), (G, "WinGlassB"), (H, "WinHoodB")):
                C.Mirror(O, Nm + Tag, "Y")

    for i, X in enumerate((-3.75, -1.25, 1.25, 3.75)):
        AddWindow("U%d" % i, X, 22.0, Back=(i != 1))
    for i, X in enumerate((-3.75, -1.25, 3.75)):
        AddWindow("L%d" % i, X, -16.3, Back=(i == 0))

    # Round portholes on the +X dome, one per deck
    for i, Z in enumerate((5.8, 3.4)):
        H = Z - Zc
        t = math.asin(H / R)
        X = HalfLength + Dome * math.cos(t) - 0.02
        Grad = Vector(((X - HalfLength) / Dome ** 2, 0, H / R ** 2)).normalized()
        Pitch = math.degrees(math.atan2(Grad.x, Grad.z))
        C.Lathe("PortRing%d" % i, [(0.30, 0.0), (0.30, -0.05), (0.44, -0.05), (0.44, 0.10), (0.30, 0.10), (0.30, 0.01)],
                (X, 0, Z), (0, Pitch, 0), Rubber, "Windows", Sides=20, Bevel=0.01)
        C.Cylinder("PortGlass%d" % i, 0.31, 0.04, (X, 0, Z), (0, Pitch, 0), Window, "Windows", Sides=20)

    # ---- Airlock vestibule on the front with its hatch
    Vx0, Vx1, Vz0, Vz1, Vy = 0.25, 2.75, 2.15, 5.05, -4.3
    Outline = [(Vx0, Vz0), (Vx1, Vz0)]
    for k in range(0, 7):
        a = math.radians(90 * k / 6)
        Outline.append((Vx1 - 0.55 + 0.55 * math.cos(a), Vz1 - 0.55 + 0.55 * math.sin(a)))
    for k in range(0, 7):
        a = math.radians(90 + 90 * k / 6)
        Outline.append((Vx0 + 0.55 + 0.55 * math.cos(a), Vz1 - 0.55 + 0.55 * math.sin(a)))
    C.Extrude("Vestibule", Outline, -Vy - 1.5, (0, -1.5, 0), (90, 0, 0), Paint, "Hull", Bevel=0.05, Segments=2)
    C.Extrude("VestibuleCollar", [(x + (0.07 if x > 1.5 else -0.07), z + (0.07 if z > 3 else -0.07)) for x, z in Outline],
              0.22, (0, -2.6, 0), (90, 0, 0), Trim, "Hull", Bevel=0.03)
    Dx, Dz = 1.5, 3.32
    C.Frame("HatchFrame", 1.30, 2.10, 0.14, 0.16, (Dx, Vy, Dz), (0, 0, 0), Orange, "Hull", Bevel=0.015, Corner=0.22)
    # The hatch swings open on its hinges in the game: its own group, turned about the hinge line
    C.Box("Hatch", (1.04, 0.10, 1.84), (Dx, Vy + 0.01, Dz), (0, 0, 0), Trim, "Hatch", Bevel=0.03, Segments=2)
    C.Frame("HatchPortFrame", 0.34, 0.34, 0.06, 0.06, (Dx, Vy - 0.05, Dz + 0.45), (0, 0, 0), Rubber, "Hatch", Corner=0.08)
    C.Box("HatchPort", (0.24, 0.02, 0.24), (Dx, Vy - 0.04, Dz + 0.45), (0, 0, 0), Window, "Hatch", Bevel=0.0)
    C.Tube("HatchHandle", [(Dx + 0.32, Vy - 0.04, Dz - 0.25), (Dx + 0.32, Vy - 0.12, Dz - 0.2),
                            (Dx + 0.32, Vy - 0.12, Dz + 0.15), (Dx + 0.32, Vy - 0.04, Dz + 0.2)], 0.022, Bare, "Hatch", 6)
    for k, Z in enumerate((Dz - 0.65, Dz + 0.65)):
        C.Box("HatchHinge%d" % k, (0.10, 0.12, 0.22), (Dx - 0.55, Vy - 0.04, Z), (0, 0, 0), Structure, "Hull", Bevel=0.012)
    C.Box("HatchLampHousing", (0.56, 0.24, 0.14), (Dx, Vy - 0.12, 4.56), (0, 0, 0), Structure, "Hull", Bevel=0.015)
    C.Box("HatchLamp", (0.46, 0.16, 0.02), (Dx, Vy - 0.15, 4.488), (0, 0, 0), Lamp, "Windows", Bevel=0.0)
    C.Box("HatchPanel", (0.22, 0.06, 0.30), (Dx + 0.88, Vy - 0.02, 3.55), (0, 0, 0), Structure, "Hull", Bevel=0.01)
    C.Box("HatchPanelLight", (0.06, 0.02, 0.04), (Dx + 0.88, Vy - 0.055, 3.64), (0, 0, 0), Beacon, "Windows", Bevel=0.0)

    # ---- Landing and stairs
    Pz = Vz0
    Px0, Px1, Py0, Py1 = 0.0, 3.0, -4.32, -5.6
    C.Box("Landing", (Px1 - Px0, Py0 - Py1, 0.08), ((Px0 + Px1) / 2, (Py0 + Py1) / 2, Pz - 0.04), (0, 0, 0), Grate, "Stairs", Bevel=0.0)
    for k, (A, B) in enumerate((((Px0, Py1, Pz - 0.1), (Px1, Py1, Pz - 0.1)), ((Px1, Py1, Pz - 0.1), (Px1, Py0, Pz - 0.1)),
                                ((Px0, Py0, Pz - 0.1), (Px1, Py0, Pz - 0.1)))):
        C.Beam("LandingEdge%d" % k, A, B, 0.08, 0.16, Structure, "Stairs")
    C.Box("LandingKick", (Px1 - Px0 - 0.6, 0.02, 0.14), ((Px0 + Px1) / 2 + 0.3, Py1 - 0.03, Pz + 0.06), (0, 0, 0), Hazard, "Stairs", Bevel=0.0)
    for k, (X, Y) in enumerate(((Px1 - 0.05, Py1 + 0.05), (Px0 + 0.05, Py1 + 0.05), (Px1 - 0.05, Py0 - 0.25))):
        C.Cylinder("LandingPost%d" % k, 0.065, Pz - 0.18, (X, Y, 0.0), (0, 0, 0), Structure, "Stairs", Sides=10)
        C.Cylinder("LandingFoot%d" % k, 0.16, 0.06, (X, Y, 0.0), (0, 0, 0), Structure, "Stairs", Sides=10, Bevel=0.01)
    C.Strut("LandingBrace0", (Px1 - 0.05, Py1 + 0.05, 0.25), (Px0 + 0.6, Py1 + 0.05, Pz - 0.2), 0.035, Structure, "Stairs")
    C.Strut("LandingBrace1", (Px1 - 0.05, Py0 - 0.25, 0.25), (Px1 - 0.05, Py1 + 0.4, Pz - 0.2), 0.035, Structure, "Stairs")

    Steps = 10
    Rise = Pz / Steps
    Run = 0.26
    Sy0, Sy1 = -4.42, -5.5
    for k in range(Steps - 1):
        Z = Rise * (k + 1)
        X = Px0 - Run * (Steps - 1 - k) + Run * 0.5
        C.Box("Step%d" % k, (Run + 0.03, Sy0 - Sy1, 0.05), (X, (Sy0 + Sy1) / 2, Z - 0.025), (0, 0, 0), Grate, "Stairs", Bevel=0.0)
        C.Box("StepNose%d" % k, (0.04, Sy0 - Sy1, 0.05), (X - Run * 0.5 - 0.0, (Sy0 + Sy1) / 2, Z - 0.025), (0, 0, 0), Orange, "Stairs", Bevel=0.008)
    Bottom = Px0 - Run * Steps
    for k, Y in enumerate((Sy0 + 0.04, Sy1 - 0.04)):
        C.Beam("Stringer%d" % k, (Bottom, Y, 0.06), (Px0 + 0.02, Y, Pz - 0.04), 0.05, 0.22, Structure, "Stairs", Up=(0, 0, 1))
        C.Box("StairFoot%d" % k, (0.36, 0.2, 0.05), (Bottom + 0.12, Y, 0.025), (0, 0, 0), Structure, "Stairs", Bevel=0.01)
        Hz = 0.95
        C.Tube("StairRail%d" % k, [(Bottom + 0.05, Y, 0.0), (Bottom + 0.05, Y, Hz), (Px0, Y, Pz + Hz), (Px0 + 0.02, Y, Pz + Hz)],
               0.025, Orange, "Stairs", 8)
        C.Strut("StairPost%d" % k, (Px0 - Run * 4.5, Y, Rise * 5.0), (Px0 - Run * 4.5, Y, Rise * 5.0 + Hz), 0.022, Orange, "Stairs", 8)
    C.Tube("LandingRail", [(Px0 + 0.02, Py1 + 0.04, Pz + 0.95), (Px1 - 0.04, Py1 + 0.04, Pz + 0.95), (Px1 - 0.04, Py0 - 0.1, Pz + 0.95),
                           (Px1 - 0.04, Py0 - 0.1, Pz)], 0.026, Orange, "Stairs", 8)
    for k, X in enumerate((Px0 + 0.02, (Px0 + Px1) / 2)):
        C.Strut("LandingRailPost%d" % k, (X, Py1 + 0.04, Pz), (X, Py1 + 0.04, Pz + 0.95), 0.024, Orange, "Stairs", 8)
    C.Strut("LandingRailPost2", (Px1 - 0.04, Py1 + 0.04, Pz), (Px1 - 0.04, Py1 + 0.04, Pz + 0.95), 0.024, Orange, "Stairs", 8)
    C.Tube("LandingMidRail", [(Px0 + 0.02, Py1 + 0.04, Pz + 0.5), (Px1 - 0.04, Py1 + 0.04, Pz + 0.5), (Px1 - 0.04, Py0 - 0.1, Pz + 0.5)],
           0.018, Orange, "Stairs", 6)

    # ---- Leg saddles, legs and footpads
    for s, Sx in enumerate((-2.95, 2.95)):
        Arc = []
        for k in range(-6, 7):
            a = math.radians(55 * k / 6)
            Arc.append((R * math.sin(a) * 1.005, Zc - R * math.cos(a) * 1.005))
        Outline = Arc + [(2.85, Arc[-1][1]), (2.85, 2.35), (1.55, 1.0), (-1.55, 1.0), (-2.85, 2.35), (-2.85, Arc[0][1])]
        C.Extrude("Saddle%d" % s, Outline, 0.34, (Sx - 0.17, 0, 0), (90, 0, 90), Structure, "Legs", Bevel=0.03)
        C.Lathe("SaddleBand%d" % s, [(R - 0.02, Sx - 0.22), (R + 0.04, Sx - 0.22), (R + 0.04, Sx + 0.22), (R - 0.02, Sx + 0.22)],
                (0, 0, Zc), (0, 90, 0), Structure, "Legs", Sides=24, Arc=150.0, Start=-75.0, CapEnds=True)
        for Side in (-1, 1):
            Top = Vector((Sx, Side * 2.6, 2.1))
            Foot = Vector((Sx + (0.25 if Sx > 0 else -0.25), Side * 3.55, 0.22))
            Mid = Top.lerp(Foot, 0.52)
            C.Cylinder("LegUpper%d%d" % (s, Side), 0.13, (Mid - Top).length + 0.1, tuple(Top + (Top - Mid).normalized() * 0.05),
                       tuple(_Aim(Mid - Top)), Gold, "Legs", Sides=14)
            C.Cylinder("LegCollar%d%d" % (s, Side), 0.16, 0.16, tuple(Mid - (Foot - Top).normalized() * 0.08),
                       tuple(_Aim(Foot - Top)), Structure, "Legs", Sides=14, Bevel=0.015)
            C.Cylinder("LegLower%d%d" % (s, Side), 0.085, (Foot - Mid).length + 0.05, tuple(Mid), tuple(_Aim(Foot - Mid)), Bare, "Legs", Sides=12)
            C.Lathe("FootPad%d%d" % (s, Side), [(0.0, 0.0), (0.52, 0.0), (0.55, 0.05), (0.45, 0.12), (0.16, 0.2), (0.12, 0.3), (0.0, 0.3)],
                    (Foot.x, Foot.y, 0.0), (0, 0, 0), Structure, "Legs", Sides=18, Bevel=0.0)
            C.Strut("LegBrace%d%d" % (s, Side), (Sx, Side * 1.5, 1.05), tuple(Top.lerp(Foot, 0.35)), 0.05, Structure, "Legs", 8)
    for Side in (-1, 1):
        C.Beam("Keel%d" % Side, (-2.8, Side * 1.35, 1.12), (2.8, Side * 1.35, 1.12), 0.14, 0.2, Structure, "Legs")
    C.Strut("KeelCross0", (-2.8, -1.35, 1.12), (2.8, 1.35, 1.12), 0.045, Structure, "Legs", 8)
    C.Strut("KeelCross1", (-2.8, 1.35, 1.12), (2.8, -1.35, 1.12), 0.045, Structure, "Legs", 8)

    # ---- Pressure tanks slung under the hull
    for k, Y in enumerate((-0.78, 0.78)):
        TankProfile = [(0.0, -1.25)]
        for t in range(10, 91, 16):
            a = math.radians(t)
            TankProfile.append((0.44 * math.sin(a), -1.05 - 0.2 * math.cos(a)))
        TankProfile += [(0.44, 1.05)]
        for t in range(74, 9, -16):
            a = math.radians(t)
            TankProfile.append((0.44 * math.sin(a), 1.05 + 0.2 * math.cos(a)))
        TankProfile.append((0.0, 1.25))
        C.Lathe("Tank%d" % k, TankProfile, (0.0, Y, 1.62), (0, 90, 0), Paint, "Tanks", Sides=20)
        for j, X in enumerate((-0.65, 0.65)):
            C.Lathe("TankStrap%d%d" % (k, j), [(0.43, X - 0.05), (0.465, X - 0.05), (0.465, X + 0.05), (0.43, X + 0.05)],
                    (0.0, Y, 1.62), (0, 90, 0), Structure, "Tanks", Sides=20)
            C.Box("TankHanger%d%d" % (k, j), (0.1, 0.08, 0.5), (X, Y, 2.15), (0, 0, 0), Structure, "Tanks", Bevel=0.01)
        C.Tube("TankPipe%d" % k, [(1.25, Y, 1.62), (1.45, Y, 1.62), (1.6, Y * 0.6, 1.62), (1.6, Y * 0.6, 1.75)], 0.04, Bare, "Tanks", 8)
        C.Box("TankValve%d" % k, (0.16, 0.16, 0.14), (1.38, Y, 1.62), (0, 0, 0), Orange, "Tanks", Bevel=0.012)
    C.TextDecal("Decal_TankO2", "O2 HIGH PRESSURE", C.STENCIL_BLACK, (0.0, -1.22, 1.70), (0, -1, 0), 0.075, Depth=0.25)
    C.TextDecal("Decal_TankN2", "N2", C.STENCIL_BLACK, (-0.5, 1.22, 1.70), (0, 1, 0), 0.16, Depth=0.25)

    # ---- Radiators on top
    Top = Zc + R
    for k, (X0, X1) in enumerate(((-4.6, -0.3), (0.3, 4.6))):
        for Side in (-1, 1):
            Cx = (X0 + X1) / 2
            C.Box("Radiator%d%d" % (k, Side), (X1 - X0, 1.5, 0.05), (Cx, Side * 0.86, Top + 0.62), (Side * 16, 0, 0),
                  Radiator, "Top", Bevel=0.012)
            C.Beam("RadiatorSpar%d%d" % (k, Side), (X0, Side * 0.12, Top + 0.46), (X1, Side * 0.12, Top + 0.46), 0.08, 0.08,
                   Structure, "Top")
            for j, X in enumerate((X0 + 0.4, X1 - 0.4)):
                C.Strut("RadiatorPost%d%d%d" % (k, Side, j), (X, Side * 0.5, Top + 0.05), (X, Side * 0.55, Top + 0.56), 0.04,
                        Structure, "Top", 8)
        C.Tube("RadiatorPipe%d" % k, [((X0 + X1) / 2, 0.0, Top + 0.04), ((X0 + X1) / 2, 0.0, Top + 0.42)], 0.06, Bare, "Top", 8)

    # Antenna mast with a beacon at the +X end
    Ax, Ay = 5.0, 1.1
    Base = HullPoint(Ax, 180 - math.degrees(math.acos(Ay / R)), 0.0)[0]
    C.Cylinder("MastBase", 0.18, 0.25, (Ax, Ay, Base[2] - 0.1), (0, 0, 0), Structure, "Top", Sides=12, Bevel=0.02)
    C.Cylinder("Mast", 0.055, 1.9, (Ax, Ay, Base[2] + 0.1), (0, 0, 0), Trim, "Top", Sides=10)
    C.Lathe("MastDish", [(0.0, 0.0), (0.16, 0.02), (0.3, 0.08), (0.36, 0.14), (0.34, 0.15), (0.0, 0.03)],
            (Ax, Ay - 0.1, Base[2] + 1.45), (75, 0, 0), Paint, "Top", Sides=18)
    C.Strut("MastWhip", (Ax, Ay, Base[2] + 2.0), (Ax, Ay, Base[2] + 3.0), 0.012, Trim, "Top", 6)
    C.Cylinder("MastBeacon", 0.07, 0.1, (Ax, Ay, Base[2] + 2.0), (0, 0, 0), Beacon, "Windows", Sides=10)

    # ---- Berthing port on the -X end
    Ex = -HalfLength - Dome
    C.Cylinder("PortCollar", 0.88, 0.75, (Ex + 0.2, 0, Zc), (0, -90, 0), Gold, "Hull", Sides=28)
    C.Lathe("PortFlange", [(0.6, 0.0), (1.06, 0.0), (1.06, 0.16), (0.6, 0.16)], (Ex - 0.55, 0, Zc), (0, -90, 0), Trim, "Hull",
            Sides=28, Bevel=0.02, Pieces=4)
    C.Cylinder("PortHatch", 0.66, 0.08, (Ex - 0.63, 0, Zc), (0, -90, 0), Trim, "Hull", Sides=28, Bevel=0.015)
    C.Cylinder("PortHatchHub", 0.2, 0.08, (Ex - 0.70, 0, Zc), (0, -90, 0), Structure, "Hull", Sides=16, Bevel=0.012)
    for k in range(3):
        a = math.radians(90 + 120 * k)
        C.Beam("PortHatchSpoke%d" % k, (Ex - 0.74, 0.18 * math.cos(a), Zc + 0.18 * math.sin(a)),
               (Ex - 0.74, 0.5 * math.cos(a), Zc + 0.5 * math.sin(a)), 0.05, 0.05, Structure, "Hull")
    C.TextDecal("Decal_Berth", "BERTH A", C.STENCIL_BLACK, (Ex - 0.71, 0.0, Zc - 0.42), (-1, 0, 0), 0.09, Depth=0.05)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        C.Box("PortPetal%d" % k, (0.06, 0.5, 0.42), (Ex - 0.86, 0.82 * math.cos(a), Zc + 0.82 * math.sin(a)),
              (math.degrees(a) - 90, 0, 0), Orange, "Hull", Bevel=0.012, Taper=(1.0, 0.45))
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        C.Cylinder("PortLatch%d" % k, 0.045, 0.1, (Ex - 0.7, 0.97 * math.cos(a), Zc + 0.97 * math.sin(a)), (0, -90, 0), Bare, "Hull", Sides=8)

    # Cable conduit from the vestibule down the leg to the ground
    C.Tube("Conduit", [(2.9, -2.0, 2.6), (3.3, -2.3, 2.2), (3.4, -2.9, 1.2), (3.55, -3.3, 0.06), (5.5, -3.6, 0.05)], 0.045, Rubber, "Legs", 8)

    # ---- Markings
    Loc, N = HullPoint(-1.25, 2.4, 0.0)
    C.TextDecal("Decal_Hab", "HAB-1", C.STENCIL_BLACK, Loc, N, 0.4, Depth=0.45, Weight=0.17)
    Loc, N = HullPoint(-2.5, -4.6, 0.0)
    Stripe = C.NewCanvas(512, 16)
    C.PaintRect(Stripe, 0, 0, 512, 16, C.SAFETY_ORANGE)
    C.ImageDecal("Decal_HabStripe", Stripe, Loc, N, (4.4, 0.12), Depth=0.45)
    C.TextDecal("Decal_Airlock", "AIRLOCK 1", C.STENCIL_BLACK, (Dx, Vy, 4.84), (0, -1, 0), 0.17, Depth=0.08)
    C.TextDecal("Decal_Pull", "PULL", C.STENCIL_BLACK, (Dx + 0.32, Vy, Dz + 0.42), (0, -1, 0), 0.07, Depth=0.08)
    # The outpost emblem: a ring, a crescent and the name, on the vestibule's side
    Em = C.NewCanvas(512, 512)
    C.PaintRing(Em, 256, 256, 230, 26, C.STENCIL_BLACK)
    C.PaintRing(Em, 256, 256, 196, 8, C.SAFETY_ORANGE)
    import numpy as np
    Y, X = np.mgrid[0:512, 0:512].astype(np.float32)
    Moon = np.clip(110 - np.hypot(X - 236, Y - 290), 0, 1) * (1 - np.clip(96 - np.hypot(X - 286, Y - 320), 0, 1))
    Em[..., :3] = Em[..., :3] * (1 - Moon[..., None]) + np.array(C.STENCIL_BLACK) * Moon[..., None]
    Em[..., 3] = np.maximum(Em[..., 3], Moon)
    C.PaintText(Em, "OUTPOST", 256, 100, 52, C.STENCIL_BLACK, 0.2, Center=True)
    C.ImageDecal("Decal_Emblem", Em, (Vx1, -3.45, 3.65), (1, 0, 0), (1.15, 1.15), Depth=0.1)
    C.TextDecal("Decal_Deck", "DECK 1  O2  PWR", C.STENCIL_BLACK, (Vx1, -3.45, 2.55), (1, 0, 0), 0.08, Depth=0.1)


    # ---- Collision: the hull, the vestibule, the landing and stairs, the legs and what hangs under the hull
    Ring = [(math.cos(math.radians(a)), math.sin(math.radians(a))) for a in range(0, 360, 30)]
    C.CollisionHull("Hull", [(X, Rr * Cy, Zc + Rr * Sz) for Rr, X in Profile for Cy, Sz in Ring])
    C.CollisionBox("Vestibule", (Vx1 - Vx0, -1.5 - Vy + 0.2, Vz1 - Vz0), ((Vx0 + Vx1) / 2, (Vy - 0.2 - 1.5) / 2, (Vz0 + Vz1) / 2))
    C.CollisionBox("Landing", (Px1 - Px0, Py0 - Py1, Pz), ((Px0 + Px1) / 2, (Py0 + Py1) / 2, Pz / 2))
    C.CollisionHull("Stairs", [(X, Y, Z) for X, Z in ((Bottom, 0.0), (Px0, 0.0), (Px0, Pz)) for Y in (Sy0, Sy1)])
    C.CollisionBox("Under", (6.2, 3.0, 1.5), (0.0, 0.0, 1.2))
    for s, Sx in enumerate((-2.95, 2.95)):
        for Side in (-1, 1):
            Top = Vector((Sx, Side * 2.6, 2.1))
            Foot = Vector((Sx + (0.25 if Sx > 0 else -0.25), Side * 3.55, 0.0))
            C.CollisionHull("Leg%d%d" % (s, Side + 1), [tuple(P + Vector((Dx0, Dy0, 0.0))) for P in (Top, Foot) for Dx0 in (-0.2, 0.2) for Dy0 in (-0.2, 0.2)])


def _Aim(Direction):
    """XYZ Euler degrees that turn +Z to Direction."""
    D = Vector(Direction).normalized()
    E = D.to_track_quat("Z", "Y").to_euler("XYZ")
    return (math.degrees(E.x), math.degrees(E.y), math.degrees(E.z))


if __name__ == "__main__":
    C.Main(Build, Name, FigureAt=(-3.4, -6.3, 0.0), Pieces=(("Hatch", "PART_Hatch", HatchHinge, None),),
           Views=({"CameraDirection": (0.25, -0.95, 0.2), "Target": (1.2, -4.3, 3.2), "Distance": 0.3},
                  {"CameraDirection": (-0.6, 0.72, 0.35)},
                  {"CameraDirection": (-0.75, -0.5, 0.15), "Target": (-5.5, -1.0, 3.5), "Distance": 0.45}))
