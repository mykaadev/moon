"""SolarArray: a row of five tilted solar panels on a ground-screwed steel frame.

Each panel is 2.0 by 3.2 m of dark cells in a silver frame with a white backsheet, tilted 35
degrees toward the front. Two rails carry them on six A-frame trestles with braces and
ground-screw feet; a cable tray runs under the rails to a combiner box on a post at one end,
with a conduit into the ground and an array sign. Origin at the bottom center; the cells
face -Y.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import StructuresCommon as C
from mathutils import Matrix, Vector

Name = "SolarArray"

Tilt = 35.0              # degrees from flat, facing -Y
PanelW, PanelL = 2.0, 3.2
Gap = 0.08
Count = 5
Hc = 1.95                # height of the panel centers


def Build():
    M = C.Mat
    Cells = M("M_SolarCells", (0.012, 0.018, 0.045), 0.25, 0.12, Pattern="cells", PanelSize=(0.156, 0.156), Tone=0.06,
              Accent=(0.03, 0.05, 0.11), Dust=0.55, Ao=0.4, Atlas=1)
    Frame = M("M_SolarFrame", C.SILVER, 0.9, 0.3, Wear=0.0, Dust=0.9, Atlas=0, Density=0.6)
    Back = M("M_SolarBacksheet", (0.72, 0.72, 0.7), 0.0, 0.6, Pattern="panels", PanelSize=(0.5, 0.5), LineWidth=0.006, LineDark=0.12,
             Dust=0.3, Decals=True, Atlas=0, Density=0.5)
    Steel = M("M_SolarSteel", (0.42, 0.43, 0.43), 0.8, 0.45, Wear=0.5, WearColor=(0.6, 0.6, 0.6), Dust=1.0, Atlas=0)
    Cabinet = M("M_SolarCabinet", (0.66, 0.66, 0.63), 0.0, 0.5, Pattern="panels", PanelSize=(0.6, 0.6), LineWidth=0.006, LineDark=0.3,
                Wear=0.6, Decals=True, Atlas=0, Density=1.6)
    Orange = M("M_SolarSafetyOrange", C.SAFETY_ORANGE, 0.0, 0.55, Wear=0.6, Atlas=0)
    Rubber = M("M_SolarRubber", C.DARK_GRAY, 0.0, 0.8, Dust=0.3, Atlas=0, Density=0.5)
    Led = M("M_SolarLedGlow", (0.05, 0.4, 0.1), 0.0, 0.2, Emission=(0.15, 1.0, 0.3), Strength=6.0, Dust=0.0, Ao=0.0, Atlas=0, Density=0.2)

    T = math.radians(Tilt)
    Up = Vector((0, -math.sin(T), math.cos(T)))     # panel normal
    Along = Vector((0, math.cos(T), math.sin(T)))   # up the slope
    Center = Vector((0, 0, Hc))
    Pitch = PanelW + Gap
    X0 = -(Count - 1) * Pitch / 2

    def OnPanel(X, S, N):
        """A point at X along the row, S up the slope, N off the panel plane."""
        return Vector((X, 0, 0)) + Center + Along * S + Up * N

    # ---- Panels: cells on top, backsheet under, an aluminum frame around
    for i in range(Count):
        X = X0 + i * Pitch
        C.Box("Cells%d" % i, (PanelW - 0.06, PanelL - 0.06, 0.012), tuple(OnPanel(X, 0, 0.012)), (Tilt, 0, 0), Cells, "Panels",
              Bevel=0.0, Mapping=("local",), PresetUv=True, DeleteBottom=True)
        C.Box("Backsheet%d" % i, (PanelW - 0.04, PanelL - 0.04, 0.012), tuple(OnPanel(X, 0, -0.006)), (Tilt, 0, 0), Back, "Panels",
              Bevel=0.0)
        C.Frame("PanelFrame%d" % i, PanelW, PanelL, 0.035, 0.045, tuple(OnPanel(X, 0, 0.0)), (Tilt - 90, 0, 0), Frame, "Panels",
                Bevel=0.004)
        # Junction box and its leads on the back
        C.Box("JBox%d" % i, (0.22, 0.14, 0.04), tuple(OnPanel(X + 0.5, 1.2, -0.035)), (Tilt, 0, 0), Back, "Panels", Bevel=0.008)
        C.Tube("Lead%d" % i, [tuple(OnPanel(X + 0.5, 1.13, -0.05)), tuple(OnPanel(X + 0.6, 0.9, -0.12)),
                              tuple(OnPanel(X + 1.0, 0.75, -0.22))], 0.008, Rubber, "Frame", 5)
        C.TextDecal("Decal_Panel%d" % i, "A%d" % (i + 1), C.STENCIL_BLACK, tuple(OnPanel(X - 0.6, 0.9, -0.012)), tuple(-Up), 0.18,
                    Up=tuple(Along), Depth=0.02)

    # ---- Two rails along the row under the panels
    Half = (Count * Pitch) / 2 + 0.15
    Rails = []
    for k, S in enumerate((-0.95, 0.95)):
        A = OnPanel(-Half, S, -0.09)
        B = OnPanel(Half, S, -0.09)
        C.Beam("Rail%d" % k, tuple(A), tuple(B), 0.06, 0.1, Steel, "Frame", Up=tuple(Up))
        Rails.append(S)
    C.Beam("CableTray", tuple(OnPanel(-Half, 0.0, -0.17)), tuple(OnPanel(Half, 0.0, -0.17)), 0.16, 0.05, Steel, "Frame", Up=tuple(Up))
    C.Tube("TrayCable", [tuple(OnPanel(-Half + 0.1, 0.0, -0.13)), tuple(OnPanel(Half - 0.05, 0.0, -0.13))], 0.025, Rubber, "Frame", 6)

    # ---- Trestles: front and back posts, a rafter, a brace, ground screws
    Posts = 6
    Span = (Count * Pitch) / (Posts - 1)
    for j in range(Posts):
        X = -(Count * Pitch) / 2 + j * Span
        Front = OnPanel(X, -0.95, -0.14)
        Rear = OnPanel(X, 0.95, -0.14)
        C.Beam("Rafter%d" % j, tuple(OnPanel(X, -1.25, -0.2)), tuple(OnPanel(X, 1.25, -0.2)), 0.07, 0.12, Steel, "Frame", Up=tuple(Up))
        for k, Top in enumerate((Front, Rear)):
            Foot = Vector((X, Top.y + (-0.1 if k == 0 else 0.1), 0.25))
            C.Beam("Post%d%d" % (j, k), tuple(Foot), tuple(Top + Vector((0, 0, -0.04))), 0.09, 0.09, Steel, "Frame", Up=(0, 1, 0))
            C.Cylinder("Screw%d%d" % (j, k), 0.07, 0.32, (Foot.x, Foot.y, -0.04), (0, 0, 0), Steel, "Frame", Sides=10)
            C.Cylinder("ScrewFlange%d%d" % (j, k), 0.16, 0.035, (Foot.x, Foot.y, 0.24), (0, 0, 0), Steel, "Frame", Sides=12, Bevel=0.006)
            C.Box("PostCap%d%d" % (j, k), (0.13, 0.13, 0.03), (Foot.x, Foot.y, 0.275), (0, 0, 0), Orange, "Frame", Bevel=0.005)
        RearFoot = Vector((X, Rear.y + 0.1, 0.32))
        C.Strut("Brace%d" % j, tuple(RearFoot), tuple(OnPanel(X, -0.5, -0.2)), 0.025, Steel, "Frame", 6)
    C.Strut("Diagonal0", tuple(Vector((-(Count * Pitch) / 2, Rear.y + 0.1, 0.4))), tuple(OnPanel(-(Count * Pitch) / 2 + Span, 0.9, -0.2)),
            0.022, Steel, "Frame", 6)
    C.Strut("Diagonal1", tuple(Vector(((Count * Pitch) / 2, Rear.y + 0.1, 0.4))), tuple(OnPanel((Count * Pitch) / 2 - Span, 0.9, -0.2)),
            0.022, Steel, "Frame", 6)

    # ---- Combiner box on a post at the -X end, with a conduit into the ground
    Bx = -(Count * Pitch) / 2 - 0.75
    By = -0.9
    C.Box("CombinerPost", (0.1, 0.1, 1.35), (Bx, By + 0.15, 0.7), (0, 0, 0), Steel, "Frame", Bevel=0.01)
    C.Cylinder("CombinerScrew", 0.07, 0.3, (Bx, By + 0.15, -0.02), (0, 0, 0), Steel, "Frame", Sides=10)
    C.Box("Combiner", (0.56, 0.24, 0.66), (Bx, By, 1.05), (0, 0, 0), Cabinet, "Frame", Bevel=0.02, Segments=2)
    C.Box("CombinerLid", (0.6, 0.04, 0.05), (Bx, By - 0.1, 1.4), (0, 0, 0), Cabinet, "Frame", Bevel=0.008)
    C.Box("CombinerHinge", (0.04, 0.03, 0.5), (Bx - 0.25, By - 0.125, 1.05), (0, 0, 0), Steel, "Frame", Bevel=0.0)
    C.Box("CombinerLed", (0.04, 0.02, 0.025), (Bx + 0.18, By - 0.125, 1.28), (0, 0, 0), Led, "Frame", Bevel=0.0)
    C.Box("CombinerLed2", (0.04, 0.02, 0.025), (Bx + 0.11, By - 0.125, 1.28), (0, 0, 0), Led, "Frame", Bevel=0.0)
    C.TextDecal("Decal_Combiner", "DC COMBINER A", C.STENCIL_BLACK, (Bx - 0.02, By - 0.12, 1.16), (0, -1, 0), 0.045, Depth=0.03)
    Warn = C.NewCanvas(256, 128)
    C.PaintRect(Warn, 0, 0, 256, 128, C.SAFETY_ORANGE)
    C.PaintRect(Warn, 8, 8, 248, 120, (0.75, 0.75, 0.72))
    C.PaintText(Warn, "DANGER", 128, 70, 36, C.STENCIL_BLACK, 0.2, Center=True)
    C.PaintText(Warn, "400 V DC", 128, 22, 30, C.SAFETY_ORANGE, 0.2, Center=True)
    C.ImageDecal("Decal_Warn", Warn, (Bx, By - 0.12, 0.88), (0, -1, 0), (0.34, 0.17), Depth=0.03)
    C.Tube("Conduit", [(Bx + 0.1, By + 0.05, 0.75), (Bx + 0.1, By + 0.05, 0.3), (Bx + 0.25, By + 0.05, 0.05), (Bx + 0.8, By - 0.2, 0.02),
                       (Bx + 1.6, By - 1.4, 0.02)], 0.035, Orange, "Frame", 8)
    C.Tube("ArrayFeed", [tuple(OnPanel(-Half + 0.05, 0.0, -0.17)), (Bx + 0.2, By + 0.12, 1.3), (Bx + 0.12, By + 0.08, 1.15)], 0.03, Rubber,
           "Frame", 6)

    # ---- Array sign on the +X end post
    Sx = (Count * Pitch) / 2 + 0.55
    C.Box("SignPost", (0.07, 0.07, 1.5), (Sx, -1.0, 0.72), (0, 0, 0), Steel, "Frame", Bevel=0.008)
    C.Box("SignPlate", (0.62, 0.03, 0.42), (Sx, -1.04, 1.25), (0, 0, 0), Cabinet, "Frame", Bevel=0.008)
    Sign = C.NewCanvas(384, 256)
    C.PaintRect(Sign, 0, 196, 384, 256, C.SAFETY_ORANGE)
    C.PaintText(Sign, "ARRAY A", 192, 110, 56, C.STENCIL_BLACK, 0.18, Center=True)
    C.PaintText(Sign, "18 KW PEAK", 192, 40, 34, C.STENCIL_BLACK, 0.18, Center=True)
    C.ImageDecal("Decal_Sign", Sign, (Sx, -1.056, 1.25), (0, -1, 0), (0.6, 0.4), Depth=0.02)

    # ---- Collision: the row as one wedge from the panels down to the ground, and the combiner box
    Half = Count * Pitch / 2 + 0.05
    Corners = [OnPanel(X, S, 0.02) for X in (-Half, Half) for S in (-PanelL / 2, PanelL / 2)]
    C.CollisionHull("Row", [tuple(P) for P in Corners] + [(P.x, P.y, 0.0) for P in Corners])
    C.CollisionBox("Combiner", (0.7, 0.5, 1.4), (Bx, By, 0.7))


if __name__ == "__main__":
    C.Main(Build, Name, FigureAt=(-6.9, -2.2, 0.0), CameraDirection=(0.45, -0.82, 0.38), SunDirection=(-0.6, -0.7, 0.32),
           Views=({"CameraDirection": (-0.35, -0.9, 0.25), "Target": (-5.2, -0.6, 1.3), "Distance": 0.28},
                  {"CameraDirection": (0.5, 0.8, 0.35)},
                  {"CameraDirection": (0.15, -0.6, 0.78), "Target": (0.0, 0.0, 1.9), "Distance": 0.3}))
