"""LandingPad: a 21 m round pad of sintered regolith with markings and edge lights.

A flat disc 0.25 m high with a sloped edge, paved in sintered tiles; painted with an aim
circle, crosshairs, heading numbers, an orange dashed ring, touchdown chevrons and the pad
name, all worn and scorched by exhaust around the center. Sixteen amber edge lights with two
white approach lights at the front, tie-down cleats, a junction box with a conduit, and a
pad sign. Origin at the bottom center; the front (the sign) faces -Y.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import StructuresCommon as C

Name = "LandingPad"

Top = 0.25
Flat = 10.0      # radius of the flat top
Foot = 10.9      # radius where the edge meets the ground


def PadCanvas():
    """The painted markings and the exhaust scorch, seen from above, 1 px per 1.4 cm."""
    Size = 1536
    Span = 2 * Flat
    Px = Size / Span
    Canvas = C.NewCanvas(Size, Size)
    Cx = Cy = Size / 2
    Yg, Xg = np.mgrid[0:Size, 0:Size].astype(np.float32)
    Dx, Dy = (Xg - Cx) / Px, (Yg - Cy) / Px
    Dist = np.hypot(Dx, Dy)
    Ang = np.arctan2(Dy, Dx)
    Rng = np.random.default_rng(5)

    White = (0.62, 0.62, 0.58)
    Orange = C.SAFETY_ORANGE

    def Ring(R, W, Color, Dashes=0, Fill=0.5, Phase=0.0):
        A = np.clip((W * 0.5 - np.abs(Dist - R)) * Px + 0.5, 0, 1)
        if Dashes:
            A = A * ((((Ang + Phase) / (2 * math.pi) * Dashes) % 1.0) < Fill)
        Paint(A, Color)

    def Paint(A, Color):
        Canvas[..., :3] = Canvas[..., :3] * (1 - A[..., None]) + np.array(Color) * A[..., None]
        Canvas[..., 3] = np.maximum(Canvas[..., 3], A)

    Ring(9.3, 0.32, White)
    Ring(8.55, 0.22, Orange, Dashes=36, Fill=0.55)
    Ring(3.0, 0.26, White)
    Ring(0.55, 0.22, White)
    # Crosshairs on the diagonals, between the aim circle and the outer ring
    for k in range(4):
        a = math.pi / 4 + math.pi / 2 * k
        A0 = (Cx + math.cos(a) * 3.5 * Px, Cy + math.sin(a) * 3.5 * Px)
        A1 = (Cx + math.cos(a) * 7.8 * Px, Cy + math.sin(a) * 7.8 * Px)
        C.PaintLines(Canvas, [(A0, A1)], White, 0.2 * Px)
    for k in range(4):
        a = math.pi / 2 * k
        # Heading numbers on the axes, upright for someone at the center
        Label = ("09", "36", "27", "18")[k]
        Lx, Ly = Cx + math.cos(a) * 8.0 * Px, Cy + math.sin(a) * 8.0 * Px
        Text = C.NewCanvas(int(1.6 * Px), int(0.8 * Px))
        C.PaintText(Text, Label, Text.shape[1] / 2, 0.12 * Px, 0.5 * Px, White, 0.17, Center=True)
        Turned = np.rot90(Text, k=(k + 3) % 4)
        H, W = Turned.shape[:2]
        y0, x0 = int(Ly - H / 2), int(Lx - W / 2)
        Region = Canvas[y0:y0 + H, x0:x0 + W]
        Alpha = Turned[..., 3:4]
        Region[..., :3] = Region[..., :3] * (1 - Alpha) + Turned[..., :3] * Alpha
        Region[..., 3] = np.maximum(Region[..., 3], Turned[..., 3])
    # Touchdown chevrons pointing in on the axes
    for k in range(4):
        a = math.pi / 2 * k
        Tip = 3.5
        Pts = []
        for R, Off in ((Tip, 0.0), (Tip + 1.1, 0.7), (Tip + 1.1, -0.7)):
            Pts.append((Cx + (math.cos(a) * R - math.sin(a) * Off) * Px, Cy + (math.sin(a) * R + math.cos(a) * Off) * Px))
        C.PaintLines(Canvas, [(Pts[1], Pts[0]), (Pts[0], Pts[2])], Orange, 0.28 * Px)
    # The pad name, readable from the front
    C.PaintText(Canvas, "LP-1", Cx, Cy - 6.75 * Px, 1.3 * Px, White, 0.16, Center=True)

    # Wear: paint chipped by grit, more near the center
    Grain = Rng.random((Size // 4, Size // 4)).repeat(4, 0).repeat(4, 1)
    Fine = Rng.random((Size, Size))
    Keep = np.clip(1.15 - 0.25 * Grain - 0.25 * Fine - 0.5 * np.exp(-(Dist / 4.0) ** 2), 0, 1)
    Canvas[..., 3] *= Keep

    # Exhaust scorch: dark soot around the center with radial streaks
    Streaks = np.zeros_like(Dist)
    for k in range(7):
        Freq = Rng.integers(9, 40)
        Streaks += np.sin(Ang * Freq + Rng.uniform(0, 6.28)) * Rng.uniform(0.3, 1.0)
    Streaks = Streaks / 7.0
    Soot = np.exp(-(Dist / (4.2 + 1.2 * Streaks)) ** 2) * 0.75
    Soot += np.exp(-(Dist / 1.6) ** 2) * 0.2
    Soot = np.clip(Soot * (0.85 + 0.3 * Grain), 0, 0.92)
    Color = np.array((0.035, 0.032, 0.03))
    Canvas[..., :3] = Canvas[..., :3] * (Canvas[..., 3:4]) * (1 - Soot[..., None]) + Color * Soot[..., None]
    Canvas[..., 3] = Canvas[..., 3] + Soot - Canvas[..., 3] * Soot
    # Colors were weighted by their alpha above; undo that where something is painted
    Canvas[..., :3] = Canvas[..., :3] / np.maximum(Canvas[..., 3:4], 1e-4)
    return Canvas


def Build():
    M = C.Mat
    Surface = M("M_PadSurface", (0.21, 0.20, 0.185), 0.0, 0.88, Pattern="concrete", PanelSize=(1.25, 1.25), LineWidth=0.025, LineDark=0.5,
                Tone=0.08, Dust=0.6, Decals=True, Atlas=0)
    Edge = M("M_PadEdge", (0.26, 0.25, 0.23), 0.0, 0.9, Pattern="concrete", PanelSize=(1.25, 0.6), LineWidth=0.025, LineDark=0.4,
             Tone=0.06, Wear=0.4, WearColor=(0.32, 0.31, 0.29), Dust=0.9, Atlas=1)
    Steel = M("M_PadSteel", (0.3, 0.3, 0.31), 0.7, 0.45, Wear=0.7, WearColor=C.BARE_METAL, Dust=0.8, Atlas=1)
    Yellow = M("M_PadBollard", (0.8, 0.52, 0.04), 0.0, 0.5, Wear=0.8, WearColor=(0.3, 0.3, 0.3), Dust=0.8, Atlas=1)
    Cabinet = M("M_PadCabinet", (0.66, 0.66, 0.63), 0.0, 0.5, Pattern="panels", PanelSize=(0.5, 0.5), LineWidth=0.006, LineDark=0.3,
                Wear=0.5, Decals=True, Atlas=1, Density=1.5)
    Orange = M("M_PadSafetyOrange", C.SAFETY_ORANGE, 0.0, 0.5, Wear=0.6, Atlas=1)
    Rubber = M("M_PadRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.4, Atlas=1, Density=0.5)
    Amber = M("M_PadEdgeLightGlow", (0.6, 0.35, 0.05), 0.0, 0.15, Emission=(1.0, 0.55, 0.08), Strength=12.0, Dust=0.0, Ao=0.0, Atlas=1,
              Density=0.3)
    White = M("M_PadApproachGlow", (0.9, 0.9, 0.9), 0.0, 0.1, Emission=C.COOL_GLOW, Strength=16.0, Dust=0.0, Ao=0.0, Atlas=1, Density=0.3)

    # ---- The pad: a flat top and a sloped edge
    Bm = C.bmesh.new()
    C.bmesh.ops.create_circle(Bm, cap_ends=True, segments=C.DetailSides(72), radius=Flat)
    C.bmesh.ops.translate(Bm, verts=Bm.verts, vec=(0, 0, Top))
    C.MakeObject("PadTop", Bm, [Surface], "Pad", ("box",), Away=(0, 0, -100), PresetUv=True)
    C.Lathe("PadEdge", [(Flat - 0.05, Top), (Flat + 0.25, Top), (Flat + 0.35, Top - 0.04), (Foot, 0.0), (Foot + 0.15, -0.05)], (0, 0, 0),
            (0, 0, 0), Edge, "Pad", Sides=72, Pieces=8, BevelAngle=20, Away=(0, 0, -100))
    C.Decal(C.CanvasImage("Decal_PadMarkings", PadCanvas()), (0, 0, Top), (0, 0, 1), (2 * Flat, 2 * Flat), Up=(0, 1, 0), Depth=0.1)

    # ---- Edge lights on short bollards, approach lights at the front
    Lights = 16
    for k in range(Lights):
        a = 2 * math.pi * (k + 0.5) / Lights
        X, Y = (Flat + 0.12) * math.cos(a), (Flat + 0.12) * math.sin(a)
        C.Cylinder("LightBase%d" % k, 0.15, 0.04, (X, Y, Top), (0, 0, 0), Steel, "Lights", Sides=12, Bevel=0.008)
        C.Cylinder("LightPost%d" % k, 0.075, 0.26, (X, Y, Top + 0.04), (0, 0, 0), Yellow, "Lights", Sides=10)
        C.Lathe("LightDome%d" % k, [(0.0, 0.0), (0.075, 0.0), (0.07, 0.05), (0.045, 0.1), (0.0, 0.115)], (X, Y, Top + 0.3), (0, 0, 0),
                Amber, "Lights", Sides=10)
        C.Cylinder("LightCollar%d" % k, 0.085, 0.03, (X, Y, Top + 0.29), (0, 0, 0), Steel, "Lights", Sides=10)
    for Side in (-1, 1):
        X = Side * 1.6
        Y = -Foot - 1.2
        C.Box("ApproachBase%d" % Side, (0.5, 0.5, 0.12), (X, Y, 0.06), (0, 0, 0), Edge, "Lights", Bevel=0.02)
        C.Box("ApproachHead%d" % Side, (0.38, 0.22, 0.2), (X, Y, 0.3), (-15, 0, 0), Steel, "Lights", Bevel=0.02)
        C.Box("ApproachLens%d" % Side, (0.3, 0.02, 0.13), (X, Y + 0.115, 0.33), (-15, 0, 0), White, "Lights", Bevel=0.0)
        C.Box("ApproachStem%d" % Side, (0.07, 0.07, 0.16), (X, Y, 0.18), (0, 0, 0), Steel, "Lights", Bevel=0.0)

    # ---- Tie-down cleats around the top
    for k in range(8):
        a = 2 * math.pi * k / 8
        X, Y = 7.6 * math.cos(a + 0.2), 7.6 * math.sin(a + 0.2)
        C.Box("CleatPlate%d" % k, (0.36, 0.36, 0.03), (X, Y, Top + 0.012), (0, 0, math.degrees(a)), Steel, "Pad", Bevel=0.006)
        C.Tube("CleatRing%d" % k, [(X - 0.1 * math.sin(a), Y + 0.1 * math.cos(a), Top + 0.02),
                                   (X - 0.08 * math.sin(a), Y + 0.08 * math.cos(a), Top + 0.08),
                                   (X + 0.08 * math.sin(a), Y - 0.08 * math.cos(a), Top + 0.08),
                                   (X + 0.1 * math.sin(a), Y - 0.1 * math.cos(a), Top + 0.02)], 0.016, Steel, "Pad", 6)

    # ---- Junction box with a conduit into the pad edge, and the pad sign
    Jx, Jy = 3.6, -Foot - 0.9
    C.Box("JunctionBox", (0.55, 0.32, 0.6), (Jx, Jy, 0.42), (0, 0, 0), Cabinet, "Sign", Bevel=0.02, Segments=2)
    C.Box("JunctionStand", (0.1, 0.1, 0.14), (Jx, Jy, 0.07), (0, 0, 0), Steel, "Sign", Bevel=0.0)
    C.Box("JunctionLed", (0.04, 0.02, 0.025), (Jx + 0.18, Jy - 0.165, 0.64), (0, 0, 0), Amber, "Lights", Bevel=0.0)
    C.TextDecal("Decal_Junction", "PAD LTG", C.STENCIL_BLACK, (Jx - 0.05, Jy - 0.16, 0.5), (0, -1, 0), 0.06, Depth=0.03)
    C.Tube("JunctionConduit", [(Jx, Jy + 0.05, 0.14), (Jx, Jy + 0.3, 0.04), (Jx - 0.2, Jy + 0.9, 0.04), (Jx - 0.4, -Foot + 0.2, 0.04)],
           0.04, Orange, "Sign", 8)
    Sx, Sy = -3.6, -Foot - 1.0
    for Side in (-1, 1):
        C.Box("SignLeg%d" % Side, (0.07, 0.07, 1.45), (Sx + Side * 0.55, Sy, 0.72), (0, 0, 0), Steel, "Sign", Bevel=0.008)
        C.Box("SignFoot%d" % Side, (0.3, 0.3, 0.06), (Sx + Side * 0.55, Sy, 0.03), (0, 0, 0), Steel, "Sign", Bevel=0.008)
    C.Box("SignBoard", (1.4, 0.04, 0.8), (Sx, Sy - 0.05, 1.1), (0, 0, 0), Cabinet, "Sign", Bevel=0.012)
    Sign = C.NewCanvas(700, 400)
    C.PaintRect(Sign, 0, 300, 700, 400, C.SAFETY_ORANGE)
    C.PaintText(Sign, "LANDING PAD 1", 350, 322, 56, C.STENCIL_BLACK, 0.18, Center=True)
    C.PaintText(Sign, "KEEP CLEAR", 350, 170, 74, C.STENCIL_BLACK, 0.18, Center=True)
    C.PaintText(Sign, "DURING DESCENT", 350, 80, 42, C.STENCIL_BLACK, 0.18, Center=True)
    C.PaintStripes(Sign, 0, 0, 700, 40, C.SAFETY_ORANGE, C.STENCIL_BLACK, 40)
    C.ImageDecal("Decal_Sign", Sign, (Sx, Sy - 0.071, 1.1), (0, -1, 0), (1.4, 0.8), Depth=0.02)

    # ---- Collision: the pad as one low hull with its sloped edge, and the junction box
    Ring = [math.radians(360.0 * k / 32) for k in range(32)]
    C.CollisionHull("Pad", [(Rr * math.cos(A), Rr * math.sin(A), Z) for A in Ring for Rr, Z in ((Flat, Top), (Foot, 0.0))])
    C.CollisionBox("JunctionBox", (0.6, 0.4, 0.75), (Jx, Jy, 0.375))


if __name__ == "__main__":
    C.Main(Build, Name, FigureAt=(-1.2, -Foot - 1.4, 0.0), CameraDirection=(0.4, -0.8, 0.55), SunDirection=(-0.6, -0.7, 0.3), Distance=0.8,
           Views=({"CameraDirection": (0.3, -0.85, 0.35), "Target": (-1.0, -10.6, 0.6), "Distance": 0.3},
                  {"CameraDirection": (0.0, -0.2, 1.0)}))
