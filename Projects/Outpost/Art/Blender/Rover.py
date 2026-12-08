"""Rover: a six-wheeled open rover for two, with mesh wheels on swing arms, a roll hoop,
a driving console with a camera mast, a gold-foil avionics box under a radiator, a cargo
bed, a high-gain dish and a whip antenna.

Exports two files:
- RoverWheel.glb: one wheel, its origin at the wheel's center, the axle along X, the hub
  cap facing +X (the rover's left side, as it faces -Y). Right wheels are the same mesh
  turned half a turn about Z.
- Rover.glb: the rover without its wheels.

Run: blender -b --factory-startup --python Art/Blender/Rover.py
"""

import math
import os
import sys

import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import VehiclesCommon as V  # noqa: E402

# Wheel layout, meters, Blender axes; the front is -Y
WHEEL_R = 0.40
WHEEL_W = 0.28
TRACK_X = 1.31
WHEEL_Y = (-1.45, 0.0, 1.45)
WHEEL_CENTERS = [(sx * TRACK_X, y, WHEEL_R) for y in WHEEL_Y for sx in (-1, 1)]

WHEEL_KINDS = {
    "tire": V.kind((0.62, 0.63, 0.64), metallic=1.0, roughness=0.5, vary=0.08, vary_scale=6.0, pattern="weave",
                   pattern_args=dict(scale=26.0, depth=0.8, gap=(0.03, 0.03, 0.03)), dust=0.0, dust_low=0.0, dust_all=0.35,
                   ao=0.8, ao_distance=0.15, label="WheelMesh"),
    "chevron": V.kind((0.72, 0.70, 0.66), metallic=1.0, roughness=0.32, vary=0.08, dust=0.0, dust_low=0.0, dust_all=0.2,
                      ao=0.6, ao_distance=0.08, label="WheelChevron"),
    "hub": V.kind((0.10, 0.10, 0.11), roughness=0.55, vary=0.08, wear=0.3, wear_color=(0.5, 0.5, 0.5), dust=0.0, dust_low=0.0,
                  dust_all=0.3, ao=0.8, ao_distance=0.1, label="WheelHub"),
    "hubcap": V.kind((0.85, 0.85, 0.83), roughness=0.45, wear=0.3, wear_color=(0.5, 0.5, 0.5), dust=0.0, dust_low=0.0,
                     dust_all=0.3, ao=0.7, ao_distance=0.08, label="WheelCap"),
}

BODY_KINDS = {
    "paint": V.kind((0.83, 0.83, 0.81), roughness=0.5, vary=0.05, wear=0.35, wear_color=(0.5, 0.51, 0.52), dust=0.5, dust_low=0.45, ao_distance=0.35, label="PaintWhite"),
    "paint_gray": V.kind((0.42, 0.43, 0.45), roughness=0.55, vary=0.06, wear=0.3, wear_color=(0.6, 0.6, 0.6), dust=0.5, dust_low=0.55, ao_distance=0.35, label="PaintGray"),
    "radiator": V.kind((0.86, 0.87, 0.89), roughness=0.3, vary=0.03, pattern="solar", pattern_args=dict(cell=0.075, line=(0.5, 0.52, 0.55)), dust=0.45, label="Radiator"),
    "orange": V.kind((0.93, 0.38, 0.06), roughness=0.45, wear=0.45, wear_color=(0.55, 0.55, 0.55), dust=0.4, dust_low=0.4, label="SafetyOrange"),
    "dark": V.kind((0.07, 0.07, 0.075), roughness=0.6, vary=0.08, wear=0.25, wear_color=(0.35, 0.35, 0.35), dust=0.55, dust_low=0.5, label="DarkComposite"),
    "metal": V.kind((0.74, 0.75, 0.76), metallic=1.0, roughness=0.38, vary=0.07, vary_scale=10.0, dust=0.35, dust_low=0.3, label="BareAluminum"),
    "fabric": V.kind((0.20, 0.22, 0.26), roughness=0.9, vary=0.1, pattern="weave", pattern_args=dict(scale=70.0, depth=0.35, gap=(0.08, 0.08, 0.09)),
                     dust=0.45, edge_dark=0.3, ao_distance=0.2, label="SeatWebbing"),
    "foil": V.kind((0.86, 0.60, 0.24), metallic=1.0, roughness=0.3, vary=0.05, pattern="foil", pattern_args=dict(scale=7.0, facet=0.4, tint=(0.9, 0.75, 0.45)),
                   dust=0.25, ao=0.6, label="FoilGold"),
    "screen": V.kind((0.05, 0.12, 0.14), roughness=0.15, vary=0.0, dust=0.1, ao=0.3, emission=((0.35, 0.85, 0.9), 2.0), label="ScreenGlow"),
    "lamp": V.kind((0.95, 0.93, 0.88), roughness=0.2, vary=0.0, dust=0.1, ao=0.2, emission=((1.0, 0.93, 0.82), 12.0), label="LampWarm"),
    "tail": V.kind((0.6, 0.06, 0.04), roughness=0.25, vary=0.0, dust=0.1, ao=0.2, emission=((1.0, 0.12, 0.05), 6.0), label="LampRed"),
    "lens": V.kind((0.02, 0.02, 0.025), metallic=0.0, roughness=0.08, vary=0.0, dust=0.1, ao=0.2, label="Lens"),
}

GROUPS = {
    "Body": ("paint", "paint_gray", "radiator"),
    "Frame": ("orange", "dark", "metal"),
    "Detail": ("fabric", "foil", "screen", "lamp", "tail", "lens"),
}


# ---------------------------------------------------------------------------
# Wheel
# ---------------------------------------------------------------------------

def build_wheel():
    parts = []
    R, W = WHEEL_R, WHEEL_W
    # woven tire band, a closed ring section with hoops at both edges
    prof = [(R - 0.03, -W / 2), (R - 0.012, -W / 2 - 0.004), (R - 0.004, -W / 2 + 0.02), (R, -W / 2 + 0.07), (R, W / 2 - 0.07),
            (R - 0.004, W / 2 - 0.02), (R - 0.012, W / 2 + 0.004), (R - 0.03, W / 2), (R - 0.03, -W / 2)]
    tire = V.lathe("RoverWheel_Mesh", prof, 32, rot=(0, math.pi / 2, 0), kind="tire")
    parts.append(tire)

    # chevron treads riveted onto the mesh
    outline = [(-0.035, -0.118), (-0.008, -0.118), (0.05, 0.0), (-0.008, 0.118), (-0.035, 0.118), (0.022, 0.0)]
    chevrons = []
    n = 18
    for i in range(n):
        phi = 2 * math.pi * i / n
        radial = Vector((0, math.cos(phi), math.sin(phi)))
        tangent = Vector((0, -math.sin(phi), math.cos(phi)))
        axle = Vector((1, 0, 0))
        c = V.prism("RoverWheel_Chevron", outline, 0.012, kind="chevron")
        m = Matrix.Identity(4)
        m.col[0] = (*tangent, 0)
        m.col[1] = (*axle, 0)
        m.col[2] = (*radial, 0)
        m.col[3] = (*(radial * (R + 0.004)), 1)
        c.data.transform(m)
        chevrons.append(c)
    parts.append(V.join(chevrons, "RoverWheel_Chevrons"))

    # hub drum, curved spokes, an outer cap
    hub = V.lathe("RoverWheel_Hub", [(0.0, -0.1), (0.1, -0.1), (0.12, -0.085), (0.12, 0.05), (0.105, 0.065), (0.0, 0.065)], 16,
                  rot=(0, math.pi / 2, 0), kind="hub")
    parts.append(hub)
    spokes = []
    for i in range(6):
        a0 = 2 * math.pi * i / 6
        pts = []
        for t, r in ((0.0, 0.1), (0.5, 0.24), (1.0, R - 0.035)):
            a = a0 + t * math.radians(18)
            x = 0.035 - 0.05 * t
            pts.append((x, r * math.cos(a), r * math.sin(a)))
        spokes.append(V.sweep("RoverWheel_Spoke", pts, 0.017, sides=4, kind="hub"))
    parts.append(V.join(spokes, "RoverWheel_Spokes"))
    cap = V.lathe("RoverWheel_Cap", [(0.0, 0.11), (0.05, 0.105), (0.085, 0.092), (0.098, 0.075), (0.098, 0.06)], 16,
                  rot=(0, math.pi / 2, 0), kind="hubcap")
    parts.append(cap)
    return parts


def wheel_decals():
    import numpy as np
    s = 256
    yy, xx = (np.mgrid[0:s, 0:s] + 0.5) / s * 2 - 1
    r = np.hypot(xx, yy)
    m = ((r > 0.62) & (r < 0.78)).astype(float)
    img = V.rgba_from_mask(V._blur(m, 1), (0.93, 0.38, 0.06))
    bolts = np.zeros((s, s))
    for i in range(6):
        a = 2 * math.pi * i / 6
        bolts = np.maximum(bolts, (np.hypot(xx - 0.45 * math.cos(a), yy - 0.45 * math.sin(a)) < 0.07).astype(float))
    img = V.compose(img, V.rgba_from_mask(V._blur(bolts, 1), (0.25, 0.25, 0.26)))
    im = V.to_blender_image("D_Wheel_Cap", img)
    V.decal(im, (0.11, 0, 0), (1, 0, 0), (0, 0, 1), 0.2, kinds=("hubcap",), depth=0.08)


# ---------------------------------------------------------------------------
# Body
# ---------------------------------------------------------------------------

def side(objs):
    """Adds mirrored copies of right-side parts for the left side."""
    out = list(objs)
    for o in objs:
        out.append(V.mirror_copy(o, 0, o.name.replace("_R", "_L") if "_R" in o.name else o.name + "_L"))
    return out


def build_body():
    P = []
    deck_lo, deck_hi = 0.66, 0.80
    yf, yr = -1.95, 1.85

    # deck, underbody bay, nose
    P.append(V.box("Rover_Deck", (1.94, yr - yf, deck_hi - deck_lo), (0, (yf + yr) / 2, (deck_lo + deck_hi) / 2), kind="paint", bevel=0.02, segments=2))
    P.append(V.box("Rover_Bay", (1.5, 3.2, 0.2), (0, -0.05, 0.56), kind="paint_gray", bevel=0.02, segments=1, open_faces=("+Z",)))
    P.append(V.box("Rover_Nose", (1.7, 0.22, 0.2), (0, yf - 0.08, 0.68), kind="paint", bevel=0.03, segments=2, taper=(0.92, 0.55)))
    P.append(V.box("Rover_Tail", (1.7, 0.16, 0.18), (0, yr + 0.06, 0.7), kind="paint", bevel=0.03, segments=2, taper=(0.95, 0.7)))

    # bumpers with lamps
    P.append(V.beam("Rover_BumperFront", (-0.88, yf - 0.24, 0.66), (0.88, yf - 0.24, 0.66), 0.11, 0.1, kind="orange", bevel=0.015, segments=2))
    P.append(V.beam("Rover_BumperRear", (-0.88, yr + 0.18, 0.66), (0.88, yr + 0.18, 0.66), 0.1, 0.1, kind="orange", bevel=0.015, segments=2))
    for sx in (-1, 1):
        for x in (0.52, 0.72):
            P.append(V.box("Rover_Headlamp", (0.16, 0.08, 0.1), (sx * x, yf - 0.2, 0.8), kind="dark", bevel=0.01, segments=1))
            P.append(V.box("Rover_HeadlampLens", (0.13, 0.012, 0.075), (sx * x, yf - 0.245, 0.8), kind="lamp"))
        P.append(V.box("Rover_TailLamp", (0.2, 0.06, 0.07), (sx * 0.7, yr + 0.15, 0.78), kind="dark", bevel=0.01, segments=1))
        P.append(V.box("Rover_TailLampLens", (0.17, 0.012, 0.05), (sx * 0.7, yr + 0.182, 0.78), kind="tail"))

    # side rails along the deck edge, and boarding steps
    for sx in (-1, 1):
        P.append(V.beam("Rover_SideRail", (sx * 0.99, yf + 0.05, 0.835), (sx * 0.99, yr - 0.05, 0.835), 0.05, 0.05, kind="metal", bevel=0.008, segments=1))
        P.append(V.box("Rover_Step", (0.22, 0.5, 0.035), (sx * 1.0, -0.72, 0.5), kind="dark", bevel=0.006, segments=1))
        for y in (-0.92, -0.52):
            P.append(V.beam("Rover_StepBracket", (sx * 0.78, y, 0.6), (sx * 1.0, y, 0.5), 0.04, 0.03, kind="dark"))

    # swing arms, hub motors, shocks and fenders, built on the right then mirrored
    right = []
    for i, yw in enumerate(WHEEL_Y):
        yp = {0: -0.95, 1: 0.5, 2: 0.95}[i]
        xw = TRACK_X
        right.append(V.lathe("Rover_HubMotor_R", [(0.0, -0.08), (0.12, -0.08), (0.135, -0.06), (0.135, 0.06), (0.11, 0.08), (0.0, 0.08)], 14,
                             (xw - WHEEL_W / 2 - 0.075, yw, WHEEL_R), (0, math.pi / 2, 0), kind="dark"))
        right.append(V.beam("Rover_Arm_R", (0.78, yp, 0.6), (xw - WHEEL_W / 2 - 0.13, yw, WHEEL_R), 0.09, 0.07, kind="paint_gray", bevel=0.012, segments=1))
        right.append(V.lathe_between("Rover_ArmPivot_R", [(0.05, 0.0), (0.05, 1.0)], (0.74, yp, 0.6), (0.86, yp, 0.6), 10, kind="metal", cap_start=True, cap_end=True))
        # shock: a body, a rod and an orange spring
        top = Vector((1.035, yw + (yp - yw) * 0.22, 1.0))
        bot = Vector((1.035, yw + (yp - yw) * 0.36, 0.5))
        right.append(V.lathe_between("Rover_ShockBody_R", [(0.0, 0.0), (0.03, 0.0), (0.03, 0.55), (0.0, 0.55)], top, bot, 8, kind="dark"))
        right.append(V.lathe_between("Rover_ShockRod_R", [(0.012, 0.5), (0.012, 1.0)], top, bot, 6, kind="metal", cap_end=True))
        coils = []
        for k in range(7):
            t = 0.12 + k * 0.11
            coils += [(0.045, t), (0.055, t + 0.03), (0.045, t + 0.06)]
        right.append(V.lathe_between("Rover_Spring_R", coils, top, bot, 8, kind="orange"))
        right.append(V.box("Rover_ShockMount_R", (0.1, 0.08, 0.05), (top.x, top.y, top.z + 0.02), kind="dark"))
        right.append(V.beam("Rover_ShockBracket_R", (0.93, top.y, deck_hi), (top.x, top.y, top.z), 0.05, 0.04, kind="dark"))
        # fender over the wheel
        arc = []
        a0, a1 = math.radians(18), math.radians(162)
        for k in range(10):
            a = a0 + (a1 - a0) * k / 9
            arc.append((math.cos(a), math.sin(a)))
        ri, ro = WHEEL_R + 0.07, WHEEL_R + 0.095
        outline = [(c * ro, s_ * ro) for c, s_ in arc] + [(c * ri, s_ * ri) for c, s_ in reversed(arc)]
        outline = list(reversed(outline))
        f = V.prism("Rover_Fender_R", outline, WHEEL_W + 0.08, (xw, yw, WHEEL_R), (math.pi / 2, 0, math.pi / 2), kind="paint")
        V.transform(f)
        right.append(f)
        # fender stays to the deck
        for ang in (55, 125):
            a = math.radians(ang)
            fy = yw + math.cos(a) * ri
            fz = WHEEL_R + math.sin(a) * ri
            right.append(V.beam("Rover_FenderStay_R", (0.94, fy, 0.79), (xw - 0.02, fy, fz - 0.01), 0.03, 0.025, kind="dark"))
    P += side(right)

    # driving console on two posts, with a screen and a camera mast
    cy, cz = -1.2, 1.22
    tilt = -0.45
    console = V.box("Rover_Console", (1.2, 0.3, 0.3), (0, cy, cz), (tilt, 0, 0), kind="paint", bevel=0.025, segments=2, taper=(0.96, 0.8))
    P.append(console)
    n = Vector((0, math.cos(tilt), math.sin(tilt)))
    n = Vector((0, 1, 0))
    from mathutils import Euler
    rot = Euler((tilt, 0, 0)).to_matrix()
    back = rot @ Vector((0, 1, 0))
    up = rot @ Vector((0, 0, 1))
    sc = Vector((0, cy, cz)) + back * 0.145
    for x, w in ((-0.27, 0.42), (0.27, 0.42)):
        P.append(V.box("Rover_Screen", (w, 0.012, 0.2), tuple(sc + Vector((x, 0, 0)) + up * 0.02), (tilt, 0, 0), kind="screen"))
    P.append(V.box("Rover_ConsoleHood", (1.24, 0.16, 0.03), tuple(Vector((0, cy, cz)) + up * 0.165 + back * 0.05), (tilt, 0, 0), kind="dark", bevel=0.008, segments=1))
    for sx in (-1, 1):
        P.append(V.beam("Rover_ConsolePost", (sx * 0.42, cy + 0.02, deck_hi), (sx * 0.42, cy, cz - 0.12), 0.06, 0.06, kind="metal", bevel=0.008, segments=1))
    P.append(V.lathe_between("Rover_CamMast", [(0.022, 0.0), (0.022, 1.0)], (0, cy - 0.02, cz + 0.12), (0, cy - 0.02, 1.86), 8, kind="metal"))
    P.append(V.box("Rover_CamHead", (0.26, 0.12, 0.11), (0, cy - 0.04, 1.9), kind="paint", bevel=0.015, segments=1))
    for sx in (-1, 1):
        P.append(V.lathe_between("Rover_CamLens", [(0.032, 0.0), (0.032, 1.0)], (sx * 0.075, cy - 0.08, 1.9), (sx * 0.075, cy - 0.135, 1.9), 10, kind="dark", cap_end=True))
        P.append(V.lathe_between("Rover_CamGlass", [(0.024, 0.0), (0.0, 0.05)], (sx * 0.075, cy - 0.135, 1.9), (sx * 0.075, cy - 0.14, 1.9), 10, kind="lens"))
    P.append(V.box("Rover_CamYoke", (0.3, 0.05, 0.03), (0, cy - 0.02, 1.83), kind="dark"))

    # battery modules on the nose, under radiators, with lifting handles
    for sx in (-1, 1):
        bx = sx * 0.42
        P.append(V.box("Rover_Battery", (0.7, 0.42, 0.22), (bx, -1.62, deck_hi + 0.11), kind="paint_gray", bevel=0.015, segments=1))
        P.append(V.box("Rover_BatteryRadiator", (0.66, 0.38, 0.025), (bx, -1.62, deck_hi + 0.235), kind="radiator"))
        for hx in (-0.22, 0.22):
            P.append(V.sweep("Rover_BatteryHandle", [(bx + hx, -1.62 - 0.215, deck_hi + 0.06), (bx + hx, -1.62 - 0.26, deck_hi + 0.09), (bx + hx, -1.62 - 0.26, deck_hi + 0.15), (bx + hx, -1.62 - 0.215, deck_hi + 0.18)],
                             0.011, sides=5, kind="orange", fillet=0.02, fillet_steps=1))
    # lower frame rails under the deck edge, tying the arm pivots together
    for sx in (-1, 1):
        P.append(V.beam("Rover_LowerRail", (sx * 0.8, yf + 0.15, 0.6), (sx * 0.8, yr - 0.1, 0.6), 0.06, 0.07, kind="dark", bevel=0.008, segments=1))
    # a sample scoop clipped along the left side rail
    P.append(V.lathe_between("Rover_ScoopHandle", [(0.016, 0.0), (0.016, 1.0)], (-1.02, 1.75, 0.88), (-1.02, 0.25, 0.88), 6, kind="metal", cap_start=True, cap_end=True))
    P.append(V.box("Rover_ScoopHead", (0.07, 0.16, 0.12), (-1.02, 0.18, 0.88), kind="dark", bevel=0.01, segments=1, taper=(0.6, 1.0)))
    P.append(V.box("Rover_ScoopGrip", (0.045, 0.18, 0.045), (-1.02, 1.7, 0.88), kind="orange", bevel=0.008, segments=1))
    for y in (0.55, 1.4):
        P.append(V.box("Rover_ScoopClip", (0.05, 0.04, 0.06), (-1.0, y, 0.87), kind="dark"))

    # floor mats in the footwell
    for sx in (-1, 1):
        P.append(V.box("Rover_FloorMat", (0.6, 0.62, 0.012), (sx * 0.45, -0.72, deck_hi + 0.006), kind="dark"))

    # seats: webbing on tube frames
    seats = []
    for sx in (-1, 1):
        x = sx * 0.45
        seats.append(V.box("Rover_SeatPan", (0.52, 0.5, 0.08), (x, -0.35, 1.1), (0.08, 0, 0), kind="fabric", bevel=0.025, segments=2))
        seats.append(V.box("Rover_SeatBack", (0.52, 0.08, 0.66), (x, -0.04, 1.47), (-0.26, 0, 0), kind="fabric", bevel=0.025, segments=2))
        for ox in (-0.27, 0.27):
            seats.append(V.sweep("Rover_SeatFrame", [(x + ox, -0.6, 1.08), (x + ox, -0.1, 1.06), (x + ox, 0.08, 1.8)], 0.017, sides=6, kind="metal", fillet=0.08, fillet_steps=3))
            for y in (-0.52, -0.16):
                seats.append(V.lathe_between("Rover_SeatLeg", [(0.016, 0.0), (0.016, 1.0)], (x + ox * 0.85, y, deck_hi), (x + ox, y, 1.07), 6, kind="metal"))
        seats.append(V.sweep("Rover_SeatTop", [(x - 0.27, 0.08, 1.8), (x + 0.27, 0.08, 1.8)], 0.017, sides=6, kind="metal"))
        # armrest on the outer side
        ax = x + sx * 0.32
        seats.append(V.sweep("Rover_Armrest", [(ax - sx * 0.05, -0.08, 1.06), (ax, -0.08, 1.3), (ax, -0.5, 1.3), (ax - sx * 0.05, -0.55, 1.1)], 0.016, sides=6, kind="metal", fillet=0.05, fillet_steps=2))
    P += seats

    # hand controller between the seats
    P.append(V.box("Rover_ControlPedestal", (0.2, 0.36, 0.3), (0, -0.48, deck_hi + 0.15), kind="paint_gray", bevel=0.02, segments=1, taper=(0.85, 0.8)))
    P.append(V.lathe_between("Rover_ControlStick", [(0.016, 0.0), (0.016, 1.0)], (0, -0.52, 1.1), (0, -0.55, 1.27), 8, kind="metal"))
    P.append(V.beam("Rover_ControlGrip", (-0.07, -0.55, 1.28), (0.07, -0.55, 1.28), 0.035, 0.04, kind="dark", bevel=0.01, segments=1))
    P.append(V.box("Rover_ControlButtons", (0.12, 0.1, 0.02), (0, -0.38, deck_hi + 0.31), kind="orange"))

    # roll hoop with braces and a light bar
    hy = 0.36
    P.append(V.sweep("Rover_RollHoop", [(-0.93, hy, deck_hi - 0.02), (-0.93, hy, 2.02), (0.93, hy, 2.02), (0.93, hy, deck_hi - 0.02)], 0.038, sides=10, kind="orange", fillet=0.22, fillet_steps=5))
    for sx in (-1, 1):
        P.append(V.sweep("Rover_HoopBrace", [(sx * 0.93, hy + 0.02, 1.55), (sx * 0.93, 1.05, deck_hi)], 0.026, sides=8, kind="orange"))
        P.append(V.box("Rover_HoopFoot", (0.12, 0.14, 0.04), (sx * 0.93, hy, deck_hi + 0.02), kind="dark"))
    P.append(V.box("Rover_LightBar", (0.9, 0.1, 0.09), (0, hy - 0.06, 2.02), kind="dark", bevel=0.012, segments=1))
    for x in (-0.3, 0.0, 0.3):
        P.append(V.box("Rover_LightBarLens", (0.2, 0.012, 0.055), (x, hy - 0.112, 2.02), kind="lamp"))

    # avionics box in gold foil under a radiator
    P.append(V.box("Rover_Avionics", (1.3, 0.46, 0.4), (0, 0.72, deck_hi + 0.2), kind="foil", bevel=0.03, segments=2))
    P.append(V.box("Rover_Radiator", (1.36, 0.52, 0.035), (0, 0.72, deck_hi + 0.42), kind="radiator", bevel=0.008, segments=1))
    for sx in (-1, 1):
        for y in (0.5, 0.94):
            P.append(V.box("Rover_RadiatorPost", (0.04, 0.04, 0.44), (sx * 0.66, y, deck_hi + 0.21), kind="metal"))

    # cargo bed: a rail, a tool locker, sample canisters in a rack
    P.append(V.sweep("Rover_BedRail", [(-0.94, 1.0, deck_hi), (-0.94, 1.0, 1.08), (-0.94, yr - 0.04, 1.08), (0.94, yr - 0.04, 1.08), (0.94, 1.0, 1.08), (0.94, 1.0, deck_hi)],
                     0.022, sides=8, kind="metal", fillet=0.07, fillet_steps=3))
    for sx in (-1, 1):
        P.append(V.lathe_between("Rover_BedPost", [(0.018, 0.0), (0.018, 1.0)], (sx * 0.94, 1.45, deck_hi), (sx * 0.94, 1.45, 1.08), 6, kind="metal"))
    P.append(V.box("Rover_Locker", (0.82, 0.66, 0.46), (-0.42, 1.43, deck_hi + 0.23), kind="paint", bevel=0.02, segments=2))
    P.append(V.box("Rover_LockerLid", (0.86, 0.7, 0.05), (-0.42, 1.43, deck_hi + 0.475), kind="paint_gray", bevel=0.012, segments=1))
    for x in (-0.66, -0.18):
        P.append(V.box("Rover_LockerLatch", (0.07, 0.03, 0.09), (x, 1.43 - 0.345, deck_hi + 0.4), kind="dark"))
    P.append(V.box("Rover_Rack", (0.62, 0.42, 0.06), (0.5, 1.47, deck_hi + 0.03), kind="dark", bevel=0.01, segments=1))
    for i, (x, y) in enumerate(((0.36, 1.37), (0.64, 1.37), (0.36, 1.6), (0.64, 1.6))):
        P.append(V.lathe("Rover_Canister", [(0.0, 0.0), (0.09, 0.0), (0.09, 0.3), (0.075, 0.33), (0.0, 0.33)], 12, (x, y, deck_hi + 0.06), kind="paint"))
        P.append(V.cylinder("Rover_CanisterCap", 0.06, 0.05, (x, y, deck_hi + 0.06 + 0.35), kind="orange", segments=10))
    P.append(V.beam("Rover_RackBar", (0.22, 1.25, deck_hi + 0.28), (0.78, 1.25, deck_hi + 0.28), 0.03, 0.03, kind="dark"))
    P.append(V.beam("Rover_RackBar", (0.22, 1.72, deck_hi + 0.28), (0.78, 1.72, deck_hi + 0.28), 0.03, 0.03, kind="dark"))
    for sx in (0.2, 0.8):
        for y in (1.25, 1.72):
            P.append(V.box("Rover_RackPost", (0.03, 0.03, 0.26), (sx, y, deck_hi + 0.15), kind="dark"))

    # high-gain dish on a mast, rear left
    mx, my = -0.78, 1.72
    P.append(V.lathe_between("Rover_Mast", [(0.034, 0.0), (0.028, 1.0)], (mx, my, 1.08), (mx, my, 2.42), 8, kind="metal"))
    P.append(V.lathe_between("Rover_MastClamp", [(0.05, 0.0), (0.05, 1.0)], (mx, my, deck_hi), (mx, my, 1.1), 8, kind="dark", cap_end=True))
    P.append(V.box("Rover_Gimbal", (0.12, 0.12, 0.14), (mx, my, 2.46), kind="dark", bevel=0.012, segments=1))
    dish_axis = Vector((0.25, -0.45, 0.86)).normalized()
    dc = Vector((mx, my, 2.5)) + dish_axis * 0.06
    dish_prof = [(0.0, 0.0), (0.1, 0.006), (0.2, 0.024), (0.3, 0.054), (0.36, 0.078), (0.37, 0.09), (0.36, 0.094), (0.3, 0.07), (0.2, 0.04), (0.08, 0.02), (0.0, 0.015)]
    # front face first so it faces along the axis
    m, _ = V.frame_between(dc, dc + dish_axis)
    dish = V.lathe("Rover_Dish", [(r, z) for r, z in dish_prof], 24, kind="paint")
    dish.data.transform(m)
    P.append(dish)
    focus = dc + dish_axis * 0.3
    P.append(V.lathe_between("Rover_Feed", [(0.03, 0.0), (0.04, 0.6), (0.03, 1.0)], dc + dish_axis * 0.25, focus + dish_axis * 0.05, 8, kind="dark", cap_start=True, cap_end=True))
    ref = dish_axis.cross(Vector((0, 0, 1))).normalized()
    for k in range(3):
        a = 2 * math.pi * k / 3
        side_v = (ref * math.cos(a) + dish_axis.cross(ref) * math.sin(a))
        p0 = dc + side_v * 0.33 + dish_axis * 0.085
        P.append(V.lathe_between("Rover_FeedStrut", [(0.008, 0.0), (0.008, 1.0)], p0, focus, 4, kind="metal"))

    # whip antenna, rear right
    wx, wy = 0.86, 1.78
    P.append(V.lathe_between("Rover_WhipBase", [(0.035, 0.0), (0.035, 0.3), (0.022, 0.4), (0.022, 1.0)], (wx, wy, deck_hi), (wx, wy, 1.02), 8, kind="dark", cap_end=True))
    P.append(V.lathe_between("Rover_Whip", [(0.007, 0.0), (0.004, 1.0)], (wx, wy, 1.02), (wx, wy, 2.62), 5, kind="metal"))
    P.append(V.sphere("Rover_WhipTip", 0.022, (wx, wy, 2.63), kind="orange", segments=8, rings=4))

    # tow hitch
    P.append(V.box("Rover_Hitch", (0.14, 0.18, 0.06), (0, yr + 0.3, 0.62), kind="dark", bevel=0.01, segments=1))
    P.append(V.lathe("Rover_HitchBall", [(0.0, 0.0), (0.03, 0.0), (0.03, 0.04), (0.045, 0.06), (0.03, 0.1), (0.0, 0.1)], 10, (0, yr + 0.34, 0.65), kind="metal"))
    return P


def body_decals():
    black = (0.05, 0.05, 0.05)
    white = (0.9, 0.9, 0.88)
    orange = (0.93, 0.38, 0.06)
    # console front: name and emblem
    from mathutils import Euler
    tilt = -0.45
    rot = Euler((tilt, 0, 0)).to_matrix()
    front = rot @ Vector((0, -1, 0))
    up = rot @ Vector((0, 0, 1))
    c = Vector((0, -1.2, 1.22)) + front * 0.13
    img = V.to_blender_image("D_Rover_Name", V.text_image(["R-02"], black, cell=12, weight=2))
    V.decal(img, tuple(c + Vector((-0.2, 0, 0))), tuple(front), tuple(up), 0.36, kinds=("paint",))
    img = V.to_blender_image("D_Rover_Emblem", V.emblem_image(256, orange))
    V.decal(img, tuple(c + Vector((0.3, 0, 0))), tuple(front), tuple(up), 0.17, kinds=("paint",))
    # bay sides: number, high voltage warning, access panels
    for sx in (-1, 1):
        n = (sx, 0, 0)
        img = V.to_blender_image("D_Rover_BayNum%d" % (sx > 0), V.text_image(["R-02"], white, cell=10, weight=2))
        V.decal(img, (sx * 0.75, -0.72 * sx, 0.56), n, (0, 0, 1), 0.3, kinds=("paint_gray",))
        img = V.to_blender_image("D_Rover_HV%d" % (sx > 0), V.compose(
            V.pad_to(V.stripes_image(330, 24, (0.95, 0.75, 0.1), black, period=0.05), 330, 120),
            V.pad_to(V.text_image(["HIGH VOLTAGE"], (0.95, 0.75, 0.1), cell=4, weight=2), 330, 120)))
        V.decal(img, (sx * 0.75, 0.62 * sx, 0.56), n, (0, 0, 1), 0.42, kinds=("paint_gray",))
        pan = V.to_blender_image("D_Rover_Panel%d" % (sx > 0), V.panel_image(400, 120, line=0.04, rivets=8, rivet_r=0.018, strength=0.6))
        for y in (-1.15, 1.15):
            V.decal(pan, (sx * 0.75, y, 0.56), n, (0, 0, 1), 0.7, 0.16, kinds=("paint_gray",))
    # bumper stripes
    stripes = V.to_blender_image("D_Rover_Stripes", V.stripes_image(512, 64, orange, (0.06, 0.06, 0.06), period=0.05))
    V.decal(stripes, (0, -2.25, 0.66), (0, -1, 0), (0, 0, 1), 1.76, 0.1, kinds=("orange",), depth=0.1)
    V.decal(stripes, (0, 2.08, 0.66), (0, 1, 0), (0, 0, 1), 1.76, 0.1, kinds=("orange",), depth=0.1)
    # locker
    img = V.to_blender_image("D_Rover_Tools", V.text_image(["TOOLS"], black, cell=8, weight=2))
    V.decal(img, (-0.42, 1.43 - 0.33, deck_z(0.2)), (0, -1, 0), (0, 0, 1), 0.3, kinds=("paint",))
    img = V.to_blender_image("D_Rover_LockerBack", V.text_image(["R-02 TOOLS", "MAX 40 KG"], black, cell=6))
    V.decal(img, (-0.42, 1.43 + 0.33, deck_z(0.22)), (0, 1, 0), (0, 0, 1), 0.36, kinds=("paint",))
    # deck: no step marks on the fenders, a walkway outline on the nose
    ns = V.to_blender_image("D_Rover_NoStep", V.text_image(["NO STEP"], black, cell=5, weight=2))
    for x in (-TRACK_X, TRACK_X):
        for y in WHEEL_Y:
            V.decal(ns, (x, y, WHEEL_R + 0.5), (0, 0, 1), (-1, 0, 0) if x > 0 else (1, 0, 0), 0.22, kinds=("paint",), depth=0.2)
    img = V.to_blender_image("D_Rover_Nose", V.text_image(["OUTPOST SURFACE OPS"], black, cell=5, weight=2))
    V.decal(img, (0, -1.92, 0.8), (0, 0, 1), (0, 1, 0), 0.9, kinds=("paint",), depth=0.05)
    for sx in (-1, 1):
        img = V.to_blender_image("D_Rover_Batt%d" % (sx > 0), V.text_image(["BATT " + ("B" if sx > 0 else "A"), "28 KWH"], black, cell=6, weight=2))
        V.decal(img, (sx * 0.42, -1.62 - 0.215, 0.91), (0, -1, 0), (0, 0, 1), 0.26, kinds=("paint_gray",), depth=0.05)
    # canisters numbered
    for i, (x, y) in enumerate(((0.36, 1.37), (0.64, 1.37), (0.36, 1.6), (0.64, 1.6))):
        img = V.to_blender_image("D_Rover_Can%d" % i, V.text_image(["S%d" % (i + 1)], black, cell=6, weight=2))
        V.decal(img, (x, y - 0.09, 0.8 + 0.2), (0, -1, 0), (0, 0, 1), 0.08, kinds=("paint",), depth=0.05)
    # dish back number
    # seat belts: orange straps across the backs and laps
    belt = np.zeros((256, 256, 4))
    yy, xx = (np.mgrid[0:256, 0:256] + 0.5) / 256.0
    # two shoulder straps that meet at a buckle low on the back
    m = np.zeros((256, 256), bool)
    for sx in (-1, 1):
        cx = 0.5 + sx * (0.2 - 0.12 * yy)
        m |= (np.abs(xx - cx) < 0.03) & (yy < 0.86)
    buckle = (np.abs(xx - 0.5) < 0.07) & (np.abs(yy - 0.86) < 0.05)
    belt[..., 0], belt[..., 1], belt[..., 2] = 0.8, 0.34, 0.08
    belt[..., :3][buckle] = (0.7, 0.7, 0.72)
    belt[..., 3] = V._blur((m | buckle).astype(float), 1)
    bimg = V.to_blender_image("D_Rover_Belts", belt)
    for sx in (-1, 1):
        V.decal(bimg, (sx * 0.45, -0.07, 1.47), (0, -0.97, 0.25), (0, 0.25, 0.97), 0.5, 0.64, kinds=("fabric",), depth=0.15)


def deck_z(dz):
    return 0.80 + dz


def check():
    """Re-imports the exported files and renders the previews."""
    V.check("RoverWheel", out=os.path.join(V.PREVIEWS, "RoverWheel.png"), view=(1.0, -0.7, 0.3), loc=(0, 0, WHEEL_R))
    extra = [("RoverWheel", c, 0.0 if c[0] > 0 else math.pi) for c in WHEEL_CENTERS]
    V.check("Rover", extra=extra, figure=(1.1, -2.9, 0), view=(-1.0, -1.05, 0.38), margin=0.66)
    for c in WHEEL_CENTERS:
        print("WHEEL_CENTER %+.3f %+.3f %+.3f" % c)


def main():
    if "--check-only" not in sys.argv:
        V.reset_scene()

        # the wheel on its own, baked without the body around it
        wheel = build_wheel()
        wheel_decals()
        wheel = V.finish_asset(wheel, WHEEL_KINDS, "RoverWheel", atlas_size=1024, samples=32)
        V.clear_decals()

        # wheels in place shade the body during its bake, then go away
        shadows = []
        for i, c in enumerate(WHEEL_CENTERS):
            for w in wheel:
                shadows.append(V.duplicate(w, "Shadow_%d_%s" % (i, w.name), loc=c, rot=(0, 0, 0 if c[0] > 0 else math.pi)))
        for w in wheel:
            V.bpy.data.objects.remove(w, do_unlink=True)
        body = build_body()
        body_decals()
        # the chassis box the game drives on; the wheels carry their own shapes
        chassis = [V.collision_box("Chassis", (2.3, 4.4, 0.6), (0, 0, 0.9))]
        V.finish_groups(body, BODY_KINDS, "Rover", GROUPS, atlas_size=1024, samples=32, ground=True, collision=chassis)
        for o in shadows:
            V.bpy.data.objects.remove(o, do_unlink=True)
    check()


if __name__ == "__main__":
    main()
