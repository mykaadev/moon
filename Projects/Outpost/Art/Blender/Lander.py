"""Lander: a small crewed lander for two. An octagonal descent stage wrapped in crinkled
gold and silver foil, with two spherical propellant tanks, a descent engine and four
legs with foil footpads; on top a faceted crew cabin with a forward hatch, a porch and
a ladder, two lit windows, four thruster clusters, a docking tunnel and a dish.

Run: blender -b --factory-startup --python Art/Blender/Lander.py
"""

import math
import os
import sys

import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import VehiclesCommon as V  # noqa: E402

NAME = "Lander"

KINDS = {
    "paint": V.kind((0.86, 0.86, 0.84), roughness=0.5, vary=0.05, wear=0.25, wear_color=(0.55, 0.56, 0.57), dust=0.3, dust_low=0.1, ao_distance=0.5, label="PaintWhite"),
    "paint_gray": V.kind((0.48, 0.49, 0.51), roughness=0.55, vary=0.06, wear=0.25, wear_color=(0.66, 0.66, 0.66), dust=0.35, dust_low=0.2, ao_distance=0.5, label="PaintGray"),
    "radiator": V.kind((0.86, 0.87, 0.89), roughness=0.3, vary=0.03, pattern="solar", pattern_args=dict(cell=0.1, line=(0.5, 0.52, 0.55), axes=("X", "Z")), dust=0.2, label="Radiator"),
    "foil": V.kind((0.92, 0.66, 0.26), metallic=1.0, roughness=0.38, vary=0.06, pattern="foil", pattern_args=dict(scale=4.0, facet=0.4, tint=(1.0, 0.86, 0.55)),
                   dust=0.2, dust_low=0.55, ao=0.6, ao_distance=0.4, label="FoilGold"),
    "foil_silver": V.kind((0.82, 0.83, 0.85), metallic=1.0, roughness=0.38, vary=0.05, pattern="foil", pattern_args=dict(scale=4.0, facet=0.3, tint=(0.97, 0.97, 0.98)),
                          dust=0.2, dust_low=0.3, ao=0.6, ao_distance=0.4, label="FoilSilver"),
    "dark": V.kind((0.06, 0.06, 0.065), roughness=0.65, vary=0.1, wear=0.2, wear_color=(0.3, 0.3, 0.3), dust=0.4, dust_low=0.4, label="DarkComposite"),
    "metal": V.kind((0.78, 0.78, 0.79), metallic=1.0, roughness=0.35, vary=0.07, vary_scale=8.0, dust=0.3, dust_low=0.6, label="BareMetal"),
    "orange": V.kind((0.93, 0.38, 0.06), roughness=0.45, wear=0.4, wear_color=(0.55, 0.55, 0.55), dust=0.3, dust_low=0.3, label="SafetyOrange"),
    "nozzle": V.kind((0.22, 0.2, 0.19), metallic=1.0, roughness=0.45, vary=0.15, vary_scale=3.0, dust=0.1, dust_low=0.3, ao=0.7, label="EngineNiobium"),
    "window": V.kind((0.03, 0.035, 0.04), roughness=0.08, vary=0.0, dust=0.1, ao=0.2, emission=((1.0, 0.72, 0.45), 2.0), label="WindowWarm"),
    "lamp": V.kind((0.95, 0.93, 0.88), roughness=0.2, vary=0.0, dust=0.0, ao=0.2, emission=((1.0, 0.93, 0.82), 14.0), label="LampWarm"),
    "nav_red": V.kind((0.6, 0.06, 0.04), roughness=0.25, vary=0.0, dust=0.0, ao=0.2, emission=((1.0, 0.1, 0.05), 8.0), label="NavRed"),
    "nav_green": V.kind((0.05, 0.5, 0.15), roughness=0.25, vary=0.0, dust=0.0, ao=0.2, emission=((0.15, 1.0, 0.3), 8.0), label="NavGreen"),
}

GROUPS = {
    "Cabin": ("paint", "paint_gray", "radiator"),
    "Descent": ("foil", "foil_silver", "dark"),
    "Detail": ("metal", "orange", "nozzle", "window", "lamp", "nav_red", "nav_green"),
}

RC = 1.95                         # descent stage corner radius
AP = RC * math.cos(math.pi / 8)   # descent stage face distance
Z0, Z1 = 1.3, 2.85                # descent stage bottom and top
CR = 1.3                          # cabin corner radius
CA = CR * math.cos(math.pi / 8)   # cabin face distance
CZ0, CZ1, CZ2 = 2.91, 4.3, 4.78   # cabin base, shoulder, roof


def polar(r, deg, z):
    a = math.radians(deg)
    return Vector((r * math.cos(a), r * math.sin(a), z))


def descent_stage():
    P = []
    core = V.lathe("Lander_DescentCore", [(0.0, Z0), (RC, Z0), (RC, Z1), (0.0, Z1)], 8, phase=math.pi / 8, kind="dark", smooth=False)
    P.append(core)
    P.append(V.lathe("Lander_DescentDeck", [(0.0, Z1), (RC + 0.04, Z1), (RC + 0.04, Z1 + 0.06), (0.0, Z1 + 0.06)], 8, phase=math.pi / 8, kind="paint_gray", smooth=False))
    P.append(V.lathe("Lander_HeatShield", [(0.0, Z0 - 0.05), (RC + 0.02, Z0 - 0.05), (RC + 0.02, Z0 + 0.02), (0.0, Z0 + 0.02)], 8, phase=math.pi / 8, kind="dark", smooth=False))
    # crinkled foil blankets on all eight faces, gold on the square sides, silver where the legs sit
    for k in range(8):
        deg = 45 * k
        a0, a1 = deg - 22.5, deg + 22.5
        inset = 0.05
        p0 = polar(RC, a0, Z0 + 0.06)
        p1 = polar(RC, a1, Z0 + 0.06)
        side = (p1 - p0).normalized()
        p0 = p0 + side * inset
        p1 = p1 - side * inset
        corners = [p0, p1, p1 + Vector((0, 0, Z1 - Z0 - 0.12)), p0 + Vector((0, 0, Z1 - Z0 - 0.12))]
        kind = "foil" if k % 2 == 0 else "foil_silver"
        P.append(V.crinkle_panel("Lander_Blanket", corners, 8, 7, 0.05, kind=kind, seed=k + 3, offset=0.012))
    # propellant tanks bulging from the sides
    for sx in (-1, 1):
        c = Vector((sx * (AP + 0.12), 0, 2.08))
        P.append(V.sphere("Lander_DescentTank", 0.62, tuple(c), kind="paint", segments=20, rings=10))
        P.append(V.lathe("Lander_TankGirth", [(0.625, -0.04), (0.65, -0.02), (0.65, 0.02), (0.625, 0.04)], 20, tuple(c), kind="metal"))
        for dz in (-0.45, 0.45):
            P.append(V.beam("Lander_TankStrut", c + Vector((-sx * 0.35, 0, dz)), Vector((sx * (AP - 0.02), 0, c.z + dz * 1.4)), 0.05, 0.05, kind="metal"))
    # descent engine and its mount
    P.append(V.lathe("Lander_EngineMount", [(0.0, Z0 - 0.12), (0.38, Z0 - 0.12), (0.38, Z0 - 0.04), (0.0, Z0 - 0.04)], 16, kind="dark"))
    bell = [(0.0, Z0 - 0.1), (0.27, Z0 - 0.1), (0.3, 1.1), (0.4, 0.95), (0.5, 0.79), (0.6, 0.6), (0.66, 0.48), (0.63, 0.47),
            (0.57, 0.6), (0.47, 0.79), (0.37, 0.95), (0.27, 1.08), (0.2, 1.16), (0.0, 1.16)]
    P.append(V.lathe("Lander_EngineBell", bell, 24, kind="nozzle"))
    # equipment on the deck around the cabin: helium spheres at the back, boxes at the front
    for deg in (20, 160):
        c = polar(1.62, deg, Z1 + 0.06 + 0.3)
        P.append(V.sphere("Lander_HeliumTank", 0.24, tuple(c), kind="paint", segments=14, rings=7))
        P.append(V.box("Lander_HeliumSaddle", (0.36, 0.36, 0.1), tuple(c - Vector((0, 0, 0.25))), (0, 0, math.radians(deg)), kind="dark"))
    for deg in (225, 315):
        c = polar(1.6, deg, Z1 + 0.06 + 0.17)
        P.append(V.box("Lander_DeckBox", (0.42, 0.42, 0.34), tuple(c), (0, 0, math.radians(deg)), kind="paint_gray", bevel=0.015, segments=1))
        P.append(V.box("Lander_DeckBoxRadiator", (0.38, 0.38, 0.02), tuple(c + Vector((0, 0, 0.18))), (0, 0, math.radians(deg)), kind="radiator"))
    # cargo pallet strapped to the back
    P.append(V.box("Lander_CargoPallet", (1.3, 0.36, 0.92), (0, AP + 0.2, 2.05), kind="paint", bevel=0.02, segments=2))
    for x in (-0.4, 0.4):
        P.append(V.box("Lander_CargoStrap", (0.07, 0.4, 0.96), (x, AP + 0.21, 2.05), kind="dark"))
    return P


def legs():
    P = []
    for i, phi in enumerate((45, 135, 225, 315)):
        d = polar(1.0, phi, 0.0)
        U = d * (AP + 0.12) + Vector((0, 0, 2.55))
        F = d * 3.55 + Vector((0, 0, 0.3))
        UF = F - U
        P.append(V.box("Lander_LegMount", (0.34, 0.34, 0.36), tuple(d * (AP + 0.1) + Vector((0, 0, 2.55))), (0, 0, math.radians(phi)), kind="dark", bevel=0.02, segments=1))
        P.append(V.lathe_between("Lander_LegOuter", [(0.0, 0.0), (0.1, 0.0), (0.1, 0.95), (0.12, 0.96), (0.12, 1.0), (0.0, 1.0)], U, U + UF * 0.56, 12, kind="metal"))
        P.append(V.lathe_between("Lander_LegInner", [(0.072, 0.0), (0.072, 1.0)], U + UF * 0.5, F, 12, kind="metal", cap_end=True))
        P.append(V.lathe_between("Lander_LegCollar", [(0.0, 0.0), (0.135, 0.0), (0.135, 1.0), (0.0, 1.0)], U + UF * 0.555, U + UF * 0.6, 12, kind="orange"))
        S = U + UF * 0.74
        for side in (-22.5, 22.5):
            B = polar(RC, phi + side, Z0 + 0.08)
            P.append(V.lathe_between("Lander_LegBrace", [(0.045, 0.0), (0.045, 1.0)], S, B, 8, kind="metal", cap_start=True, cap_end=True))
        P.append(V.sphere("Lander_FootJoint", 0.1, tuple(F), kind="dark", segments=10, rings=6))
        pad = [(0.0, 0.0), (0.34, 0.0), (0.44, 0.04), (0.48, 0.11), (0.45, 0.16), (0.3, 0.2), (0.12, 0.22), (0.0, 0.22)]
        P.append(V.lathe("Lander_Footpad", pad, 20, (F.x, F.y, 0.0), kind="foil"))
    return P


def cabin():
    P = []
    ph = math.pi / 8
    body = V.lathe("Lander_Cabin", [(0.0, CZ0 + 0.1), (CR, CZ0 + 0.1), (CR, CZ1), (0.8, CZ2), (0.0, CZ2)], 8, phase=ph, kind="paint", smooth=False)
    body["shade_angle"] = 20
    P.append(body)
    ring = V.lathe("Lander_Interstage", [(0.0, CZ0), (CR + 0.06, CZ0), (CR + 0.06, CZ0 + 0.12), (0.0, CZ0 + 0.12)], 8, phase=ph, kind="dark", smooth=False)
    ring["shade_angle"] = 20
    P.append(ring)
    # forward hatch with an orange frame
    P.append(V.box("Lander_HatchFrame", (0.9, 0.05, 1.04), (0, -CA - 0.012, 3.56), kind="orange", bevel=0.012, segments=1))
    P.append(V.box("Lander_Hatch", (0.76, 0.06, 0.9), (0, -CA - 0.03, 3.56), kind="paint_gray", bevel=0.015, segments=2))
    P.append(V.box("Lander_HatchHandle", (0.22, 0.05, 0.05), (0.2, -CA - 0.07, 3.5), kind="dark", bevel=0.01, segments=1))
    for z in (3.2, 3.92):
        P.append(V.box("Lander_HatchHinge", (0.06, 0.05, 0.1), (-0.4, -CA - 0.05, z), kind="metal"))
    # two windows flanking the hatch, each of two panes
    for deg in (225, 315):
        out = polar(1.0, deg, 0.0)
        tan = Vector((-out.y, out.x, 0.0))
        rz = math.radians(deg - 270)
        P.append(V.box("Lander_WindowFrame", (0.68, 0.06, 0.46), tuple(out * (CA + 0.01) + Vector((0, 0, 3.98))), (0, 0, rz), kind="dark", bevel=0.015, segments=1))
        for k in (-1, 1):
            P.append(V.box("Lander_Window", (0.27, 0.04, 0.34), tuple(out * (CA + 0.03) + tan * (k * 0.155) + Vector((0, 0, 3.98))), (0, 0, rz), kind="window"))
    # ascent propellant tanks at the back quarters
    for deg in (45, 135):
        c = polar(CA + 0.05, deg, 3.55)
        P.append(V.sphere("Lander_AscentTank", 0.44, tuple(c), kind="paint", segments=16, rings=8))
        P.append(V.lathe("Lander_AscentGirth", [(0.445, -0.03), (0.465, 0.0), (0.445, 0.03)], 16, tuple(c), kind="orange"))
    # radiator on the back
    P.append(V.box("Lander_Radiator", (0.7, 0.05, 1.05), (0, CA + 0.03, 3.6), kind="radiator", bevel=0.01, segments=1))
    # thruster clusters on booms, nav lights at their tips
    for deg in (45, 135, 225, 315):
        d = polar(1.0, deg, 0.0)
        t = Vector((-d.y, d.x, 0))
        base = d * 0.9 + Vector((0, 0, 4.45))
        tip = d * 1.72 + Vector((0, 0, 4.45))
        P.append(V.beam("Lander_RcsBoom", base, tip, 0.09, 0.09, kind="paint_gray", bevel=0.01, segments=1))
        P.append(V.box("Lander_RcsBlock", (0.2, 0.2, 0.24), tuple(tip + d * 0.08), (0, 0, math.radians(deg)), kind="metal", bevel=0.015, segments=1))
        c = tip + d * 0.08
        for v in (Vector((0, 0, 1)), Vector((0, 0, -1)), t, -t):
            a = c + v * (0.12 if v.z != 0 else 0.1)
            P.append(V.lathe_between("Lander_RcsNozzle", [(0.022, 0.0), (0.035, 0.5), (0.055, 1.0)], a, a + v * 0.12, 8, kind="nozzle"))
        nav = "nav_green" if d.x > 0 else "nav_red"
        P.append(V.box("Lander_NavLight", (0.05, 0.05, 0.05), tuple(c + d * 0.13), kind=nav))
    # docking tunnel and ring on the roof
    P.append(V.lathe("Lander_Tunnel", [(0.0, CZ2 - 0.02), (0.46, CZ2 - 0.02), (0.46, 5.08), (0.0, 5.08)], 20, kind="paint_gray"))
    P.append(V.lathe("Lander_DockRing", [(0.38, 5.08), (0.58, 5.08), (0.6, 5.12), (0.58, 5.18), (0.5, 5.2), (0.38, 5.2), (0.38, 5.08)], 20, kind="metal"))
    P.append(V.lathe("Lander_TopHatch", [(0.0, 5.13), (0.38, 5.13)], 20, kind="dark", cap_start=True))
    P.append(V.box("Lander_DockLight", (0.08, 0.08, 0.06), (0.0, -0.66, 5.17), kind="lamp"))
    # dish on a boom, and two whip antennas
    P.append(V.lathe_between("Lander_DishBoom", [(0.035, 0.0), (0.03, 1.0)], (0.55, 0.5, CZ2 - 0.05), (0.95, 0.95, 5.45), 8, kind="metal"))
    P.append(V.box("Lander_DishGimbal", (0.14, 0.14, 0.14), (0.95, 0.95, 5.48), kind="dark", bevel=0.012, segments=1))
    axis = Vector((0.15, -0.55, 0.82)).normalized()
    dc = Vector((0.95, 0.95, 5.52))
    P.append(V.dish("Lander_Dish", dc, axis, 0.42, 0.1, 24, kind="paint"))
    focus = dc + axis * 0.4
    ref = axis.cross(Vector((0, 0, 1))).normalized()
    for k in range(3):
        a = 2 * math.pi * k / 3
        sv = ref * math.cos(a) + axis.cross(ref) * math.sin(a)
        P.append(V.lathe_between("Lander_FeedStrut", [(0.008, 0.0), (0.008, 1.0)], dc + sv * 0.4 + axis * 0.1, focus, 4, kind="metal"))
    P.append(V.lathe_between("Lander_Feed", [(0.035, 0.0), (0.045, 0.6), (0.03, 1.0)], focus - axis * 0.05, focus + axis * 0.06, 8, kind="dark", cap_start=True, cap_end=True))
    for x, y in ((-0.62, 0.42), (-0.2, 0.7)):
        P.append(V.lathe_between("Lander_Whip", [(0.012, 0.0), (0.006, 1.0)], (x, y, CZ2 - 0.02 + 0.03), (x, y, CZ2 + 0.95), 5, kind="metal"))
        P.append(V.cylinder("Lander_WhipBase", 0.035, 0.08, (x, y, CZ2 + 0.02), kind="dark", segments=8))
    return P


def porch_and_ladder():
    P = []
    y0, y1 = -CA - 0.02, -2.1
    zp = Z1 + 0.06
    P.append(V.box("Lander_Porch", (1.06, y0 - y1, 0.06), (0, (y0 + y1) / 2, zp + 0.03), kind="dark", bevel=0.01, segments=1))
    P.append(V.box("Lander_PorchEdge", (1.1, 0.05, 0.1), (0, y1 - 0.02, zp + 0.02), kind="orange", bevel=0.01, segments=1))
    for sx in (-1, 1):
        P.append(V.beam("Lander_PorchStrut", (sx * 0.45, y1 + 0.05, zp), (sx * 0.45, -AP + 0.02, Z1 - 0.55), 0.05, 0.05, kind="metal"))
        P.append(V.sweep("Lander_Handrail", [(sx * 0.53, y0 - 0.05, zp + 0.06), (sx * 0.53, y0 - 0.08, zp + 0.85), (sx * 0.53, y1 + 0.08, zp + 0.85), (sx * 0.53, y1 + 0.05, zp + 0.06)],
                         0.022, sides=8, kind="orange", fillet=0.12, fillet_steps=3))
        P.append(V.box("Lander_PorchLamp", (0.12, 0.1, 0.09), (sx * 0.53, y1 + 0.12, zp + 0.93), kind="dark", bevel=0.01, segments=1))
        P.append(V.box("Lander_PorchLampLens", (0.09, 0.012, 0.06), (sx * 0.53, y1 + 0.065, zp + 0.93), kind="lamp"))
    # ladder from the porch to the ground
    top = Vector((0, y1 - 0.02, zp))
    bot = Vector((0, -2.78, 0.42))
    for sx in (-1, 1):
        P.append(V.lathe_between("Lander_LadderRail", [(0.026, 0.0), (0.026, 1.0)], top + Vector((sx * 0.25, 0, 0)), bot + Vector((sx * 0.25, 0, -0.06)), 8, kind="metal", cap_start=True, cap_end=True))
        for t in (0.3, 0.72):
            p = top.lerp(bot, t) + Vector((sx * 0.25, 0, 0))
            P.append(V.beam("Lander_LadderStandoff", p, Vector((sx * 0.25, -AP + 0.02, p.z)), 0.03, 0.03, kind="metal"))
    for i in range(1, 10):
        p = top.lerp(bot, i / 10.0)
        P.append(V.beam("Lander_LadderRung", p + Vector((-0.25, 0, 0)), p + Vector((0.25, 0, 0)), 0.05, 0.03, kind="metal", up=(0, -1, 0)))
    return P


def decals():
    black = (0.05, 0.05, 0.05)
    orange = (0.93, 0.38, 0.06)
    # the lander's name on both sides of the cabin
    for sx in (-1, 1):
        img = V.to_blender_image("D_Lander_Name%d" % (sx > 0), V.text_image(["L-02"], black, cell=14, weight=2))
        V.decal(img, (sx * CA, 0, 3.75), (sx, 0, 0), (0, 0, 1), 0.52, kinds=("paint",), depth=0.2)
        img = V.to_blender_image("D_Lander_Sub%d" % (sx > 0), V.text_image(["OUTPOST", "CREW LANDER"], black, cell=6))
        V.decal(img, (sx * CA, 0, 3.4), (sx, 0, 0), (0, 0, 1), 0.42, kinds=("paint",), depth=0.2)
    img = V.to_blender_image("D_Lander_Emblem", V.emblem_image(256, orange))
    V.decal(img, (0, -CA, 4.2), (0, -1, 0), (0, 0, 1), 0.26, kinds=("paint",), depth=0.12)
    # hatch markings
    img = V.to_blender_image("D_Lander_Hatch", V.text_image(["HATCH", "PULL TO OPEN"], black, cell=5, weight=2))
    V.decal(img, (-0.05, -CA - 0.06, 3.8), (0, -1, 0), (0, 0, 1), 0.36, kinds=("paint_gray",), depth=0.06)
    # descent tanks
    for sx, label in ((1, "LOX"), (-1, "CH4")):
        c = Vector((sx * (AP + 0.12), 0, 2.08))
        img = V.to_blender_image("D_Lander_Tank%s" % label, V.text_image([label], black, cell=12, weight=2))
        V.decal(img, tuple(c + Vector((sx * 0.6, 0, 0.18))), (sx, 0, 0), (0, 0, 1), 0.42, kinds=("paint",), depth=0.3)
        band = V.to_blender_image("D_Lander_Band%d" % (sx > 0), V.stripes_image(64, 64, orange, orange))
        V.decal(band, tuple(c + Vector((sx * 0.6, 0, -0.14))), (sx, 0, 0), (0, 0, 1), 1.4, 0.08, kinds=("paint",), depth=0.5)
    # cargo pallet
    img = V.to_blender_image("D_Lander_Cargo", V.text_image(["CARGO BAY 2", "MAX 300 KG"], black, cell=6, weight=2))
    V.decal(img, (0, AP + 0.38, 2.3), (0, 1, 0), (0, 0, 1), 0.5, kinds=("paint",), depth=0.08)
    # panel seams on the cabin's faces
    pan = V.to_blender_image("D_Lander_Panel", V.panel_image(300, 400, line=0.025, rivets=6, rivet_r=0.012, strength=0.45))
    for k in range(8):
        deg = 45 * k
        if deg in (270,):
            continue
        n = polar(1.0, deg, 0.0)
        V.decal(pan, tuple(n * CA + Vector((0, 0, 3.62))), tuple(n), (0, 0, 1), 0.88, 1.3, kinds=("paint",), depth=0.08)
    # warning band round the bell's rim area on the heat shield edge
    stripes = V.to_blender_image("D_Lander_Stripes", V.stripes_image(512, 64, orange, (0.06, 0.06, 0.06), period=0.05))
    V.decal(stripes, (0, -2.1 - 0.045, Z1 + 0.08), (0, -1, 0), (0, 0, 1), 1.1, 0.1, kinds=("orange",), depth=0.08)


def collision():
    """The shapes the game collides with: the descent stage with its engine bell, the cabin with its tunnel, and
    each leg from its mount down to its footpad."""
    def octagon(r, z):
        return [tuple(polar(r, 22.5 + 45 * k, z)) for k in range(8)]
    shapes = [V.collision_hull("Descent", octagon(RC, Z1) + octagon(RC, Z0) + octagon(0.66, 0.47)),
              V.collision_hull("Cabin", octagon(CR + 0.06, CZ0) + octagon(CR, CZ1) + octagon(0.8, CZ2) + octagon(0.46, 5.08))]
    for phi in (45, 135, 225, 315):
        d = polar(1.0, phi, 0.0)
        side = Vector((-d.y, d.x, 0.0))
        top = d * (AP + 0.1) + Vector((0, 0, 2.55))
        foot = Vector((d.x * 3.55, d.y * 3.55, 0.0))
        points = [tuple(top + side * s * 0.17 + Vector((0, 0, h))) for s in (-1, 1) for h in (-0.18, 0.18)]
        points += [tuple(foot + polar(0.48, 45 * k, h)) for k in range(8) for h in (0.0, 0.22)]
        shapes.append(V.collision_hull("Leg%d" % phi, points))
    return shapes


def main():
    if "--check-only" not in sys.argv:
        V.reset_scene()
        parts = descent_stage() + legs() + cabin() + porch_and_ladder()
        decals()
        V.finish_groups(parts, KINDS, NAME, GROUPS, atlas_size=1024, samples=32, ground=True, collision=collision())
    V.check(NAME, figure=(1.2, -3.0, 0), view=(0.85, -1.3, 0.42), margin=0.76)


if __name__ == "__main__":
    main()
