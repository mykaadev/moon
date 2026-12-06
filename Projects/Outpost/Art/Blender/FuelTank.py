"""FuelTank: a 2 m pressurized methane tank strapped onto a skid, inside a light
protection frame with lifting eyes, a valve manifold, a relief valve and a gauge.

Run: blender -b --factory-startup --python Art/Blender/FuelTank.py
"""

import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import VehiclesCommon as V  # noqa: E402

NAME = "FuelTank"

KINDS = {
    "tank": V.kind((0.84, 0.84, 0.82), roughness=0.42, vary=0.05, wear=0.2, wear_color=(0.55, 0.56, 0.57), dust=0.4, dust_low=0.2, label="TankPaint"),
    "steel": V.kind((0.20, 0.21, 0.22), roughness=0.6, vary=0.1, wear=0.45, wear_color=(0.5, 0.5, 0.5), dust=0.55, dust_low=0.45, label="SkidSteel"),
    "orange": V.kind((0.93, 0.38, 0.06), roughness=0.5, wear=0.5, wear_color=(0.45, 0.45, 0.45), dust=0.45, dust_low=0.3, label="SafetyOrange"),
    "chrome": V.kind((0.80, 0.80, 0.80), metallic=1.0, roughness=0.28, vary=0.06, vary_scale=12.0, dust=0.25, ao=0.7, label="Stainless"),
    "brass": V.kind((0.86, 0.66, 0.38), metallic=1.0, roughness=0.35, vary=0.1, dust=0.25, ao=0.7, label="Brass"),
    "rubber": V.kind((0.06, 0.06, 0.065), roughness=0.85, vary=0.12, dust=0.5, label="Rubber"),
}

AXIS_Z = 0.70      # height of the tank's axis
R = 0.42           # tank radius
HALF = 0.66        # half length of the straight part


GAUGE_X = 0.02
GAUGE_TILT = math.pi / 2 - 0.35


def gauge_frame():
    """The gauge's center, the direction its face looks, and its up."""
    c = (GAUGE_X, -0.02, AXIS_Z + R + 0.1)
    n = (0.0, -math.sin(GAUGE_TILT), math.cos(GAUGE_TILT))
    u = (0.0, math.cos(GAUGE_TILT), math.sin(GAUGE_TILT))
    return c, n, u


def tank():
    # a straight shell with 2:1 elliptical heads and a small boss at each pole
    prof = [(0.0, -HALF - R * 0.5)]
    for i in range(1, 5):
        a = math.pi / 2 * (1 - i / 5.0)
        prof.append((R * math.cos(a), -HALF - R * 0.5 * math.sin(a)))
    prof += [(R, -HALF), (R, HALF)]
    for i in range(4, 0, -1):
        a = math.pi / 2 * (1 - i / 5.0)
        prof.append((R * math.cos(a), HALF + R * 0.5 * math.sin(a)))
    prof += [(0.0, HALF + R * 0.5)]
    return V.lathe("FuelTank_Vessel", prof, segments=24, loc=(0, 0, AXIS_Z), rot=(0, math.pi / 2, 0), kind="tank")


def build():
    parts = [tank()]
    L = 2.1
    W = 1.0
    sk = 0.16

    # skid: two long beams, cross members, fork pockets
    for y in (-W / 2 + 0.06, W / 2 - 0.06):
        parts.append(V.box("FuelTank_SkidBeam", (L, 0.12, sk), (0, y, sk / 2), kind="steel", bevel=0.01, segments=1))
    for x in (-0.95, -0.42, 0.42, 0.95):
        parts.append(V.box("FuelTank_CrossBeam", (0.1, W - 0.24, sk * 0.8), (x, 0, sk * 0.45), kind="steel"))
    # saddles hugging the tank, and the straps over it
    for x in (-0.48, 0.48):
        pts = [(-0.4, 0.0)]
        for i in range(9):
            a = math.radians(-150 + 120 * i / 8.0)
            pts.append((math.cos(a) * (R + 0.01), math.sin(a) * (R + 0.01) + AXIS_Z - sk))
        pts.append((0.4, 0.0))
        outline = [(p[0], p[1]) for p in pts]
        outline = list(reversed(outline))
        sad = V.prism("FuelTank_Saddle", outline, 0.08, (x, 0, sk), (math.pi / 2, 0, math.pi / 2), kind="steel")
        V.transform(sad)
        parts.append(sad)
        strap = []
        for i in range(9):
            a = math.radians(-30 + 240 * i / 8.0)
            strap.append((x, math.cos(a) * (R + 0.012), AXIS_Z + math.sin(a) * (R + 0.012)))
        parts.append(V.sweep("FuelTank_Strap", strap, 0.012, sides=4, kind="rubber"))
        for s in (-1, 1):
            parts.append(V.box("FuelTank_StrapBolt", (0.05, 0.05, 0.08), (x, s * (R * 0.87 + 0.03), AXIS_Z - R * 0.5 - 0.02), kind="chrome"))

    # protection frame: corner posts, top rails, lifting eyes
    top = 1.32
    px, py = L / 2 - 0.05, W / 2 - 0.05
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(V.box("FuelTank_Post", (0.07, 0.07, top - sk), (sx * px, sy * py, (top + sk) / 2), kind="steel", bevel=0.008, segments=1))
            parts.append(V.box("FuelTank_CornerCap", (0.1, 0.1, 0.06), (sx * px, sy * py, top), kind="orange"))
            eye = V.lathe("FuelTank_LiftEye", [(0.035, -0.012), (0.058, 0.0), (0.035, 0.012), (0.035, -0.012)], 6,
                          (sx * (px - 0.0), sy * (py - 0.0), top + 0.085), (math.pi / 2, 0, 0), kind="orange")
            parts.append(eye)
        parts.append(V.box("FuelTank_EndRail", (0.06, W - 0.1, 0.06), (sx * px, 0, top - 0.02), kind="steel"))
        # diagonal braces on the ends
        parts.append(V.sweep("FuelTank_Brace", [(sx * px, -py, sk + 0.05), (sx * px, py, top - 0.08)], 0.02, sides=4, kind="steel"))
    for sy in (-1, 1):
        parts.append(V.box("FuelTank_TopRail", (L - 0.1, 0.06, 0.06), (0, sy * py, top - 0.02), kind="steel", bevel=0.006, segments=1))

    # valve manifold at the right pole: pipe, two valves, a hand wheel, relief valve, gauge
    pole = HALF + R * 0.5
    pipe = [(pole, 0, AXIS_Z), (pole + 0.08, 0, AXIS_Z), (pole + 0.08, 0, AXIS_Z + 0.32), (0.62, 0, AXIS_Z + 0.32), (0.62, 0, AXIS_Z + R)]
    parts.append(V.sweep("FuelTank_Pipe", pipe, 0.022, sides=6, kind="chrome", fillet=0.06, fillet_steps=2))
    parts.append(V.cylinder("FuelTank_ValveBody", 0.05, 0.12, (pole + 0.08, 0, AXIS_Z + 0.16), kind="brass", segments=8))
    parts.append(V.cylinder("FuelTank_ValveStem", 0.012, 0.12, (pole + 0.08, -0.09, AXIS_Z + 0.16), (math.pi / 2, 0, 0), kind="chrome", segments=6))
    wheel = V.lathe("FuelTank_HandWheel", [(0.06, -0.012), (0.085, -0.012), (0.085, 0.012), (0.06, 0.012), (0.06, -0.012)], 12,
                    (pole + 0.08, -0.15, AXIS_Z + 0.16), (math.pi / 2, 0, 0), kind="orange")
    parts.append(wheel)
    for a in (0, math.pi / 2):
        parts.append(V.box("FuelTank_WheelSpoke", (0.13, 0.01, 0.012), (pole + 0.08, -0.15, AXIS_Z + 0.16), (0, a, 0), kind="orange"))
    parts.append(V.cylinder("FuelTank_ReliefValve", 0.035, 0.14, (0.3, 0, AXIS_Z + R + 0.05), kind="brass", segments=8))
    parts.append(V.cylinder("FuelTank_ReliefCap", 0.045, 0.03, (0.3, 0, AXIS_Z + R + 0.13), kind="orange", segments=8))
    gc, gn, gu = gauge_frame()
    parts.append(V.cylinder("FuelTank_GaugeStem", 0.012, 0.1, (GAUGE_X, 0, AXIS_Z + R + 0.03), kind="chrome", segments=6))
    parts.append(V.cylinder("FuelTank_Gauge", 0.06, 0.035, gc, (GAUGE_TILT, 0, 0), kind="chrome", segments=12))
    # fill coupling on the left pole, with an orange dust cap
    parts.append(V.cylinder("FuelTank_Coupling", 0.045, 0.12, (-pole - 0.06, 0, AXIS_Z), (0, math.pi / 2, 0), kind="chrome", segments=8))
    parts.append(V.cylinder("FuelTank_DustCap", 0.055, 0.05, (-pole - 0.13, 0, AXIS_Z), (0, math.pi / 2, 0), kind="orange", segments=8))
    return parts


def decals():
    black = (0.05, 0.05, 0.05)
    orange = (0.93, 0.38, 0.06)
    for sy in (-1, 1):
        n = (0, sy, 0)
        y = sy * R
        img = V.to_blender_image("D_Tank_Name%d" % (sy > 0), V.text_image(["CH4"], black, cell=14, weight=2))
        V.decal(img, (-0.2 * sy, y, AXIS_Z + 0.06), n, (0, 0, 1), 0.36, kinds=("tank",), depth=0.3)
        img = V.to_blender_image("D_Tank_Text%d" % (sy > 0), V.text_image(["METHANE", "FLAMMABLE GAS", "MEOP 24 BAR"], black, cell=6))
        V.decal(img, (0.25 * sy, y, AXIS_Z + 0.04), n, (0, 0, 1), 0.3, kinds=("tank",), depth=0.3)
        # orange band around each end of the shell
    band = V.stripes_image(64, 64, orange, orange)
    bimg = V.to_blender_image("D_Tank_Band", band)
    for x in (-0.5, 0.5):
        for sy in (-1, 1):
            V.decal(bimg, (x, sy * R, AXIS_Z), (0, sy, 0), (0, 0, 1), 0.07, 0.9, kinds=("tank",), depth=0.9)
        V.decal(bimg, (x, 0, AXIS_Z + R), (0, 0, 1), (0, 1, 0), 0.9, 0.07, kinds=("tank",), depth=0.5)
    # a hazard diamond of our own: red, with the class number
    s = 256
    yy, xx = (np.mgrid[0:s, 0:s] + 0.5) / s * 2 - 1
    d = np.abs(xx) + np.abs(yy)
    m = (d < 0.96).astype(float)
    img = np.zeros((s, s, 4))
    img[..., 0] = 0.78
    img[..., 1] = 0.12
    img[..., 2] = 0.08
    img[..., 3] = V._blur(m, 1)
    border = ((d < 0.9) & (d > 0.84)).astype(float)
    img[..., :3] = img[..., :3] * (1 - border[..., None]) + 0.95 * border[..., None]
    txt = V.text_mask(["2.1"], cell=9, weight=2)
    th, tw = txt.shape
    y0, x0 = int(s * 0.6), (s - tw) // 2
    reg = img[y0:y0 + th, x0:x0 + tw, :3]
    img[y0:y0 + th, x0:x0 + tw, :3] = reg * (1 - txt[..., None]) + 0.95 * txt[..., None]
    fl = V.text_mask(["GAS"], cell=8, weight=2)
    th, tw = fl.shape
    y0, x0 = int(s * 0.25), (s - tw) // 2
    reg = img[y0:y0 + th, x0:x0 + tw, :3]
    img[y0:y0 + th, x0:x0 + tw, :3] = reg * (1 - fl[..., None]) + 0.95 * fl[..., None]
    dimg = V.to_blender_image("D_Tank_Diamond", img)
    V.decal(dimg, (-0.68, -R, AXIS_Z + 0.02), (0, -1, 0), (0, 0, 1), 0.2, kinds=("tank",), depth=0.3)
    V.decal(dimg, (0.68, R, AXIS_Z + 0.02), (0, 1, 0), (0, 0, 1), 0.2, kinds=("tank",), depth=0.3)
    # the gauge face
    g = 128
    yy, xx = (np.mgrid[0:g, 0:g] + 0.5) / g * 2 - 1
    r = np.hypot(xx, yy)
    ang = np.arctan2(yy, xx)
    face = np.zeros((g, g, 4))
    face[..., 3] = (r < 1.0).astype(float)
    ticks = ((r > 0.7) & (r < 0.88) & (np.abs(np.sin(ang * 6)) < 0.12) & (yy < 0.3)).astype(float)
    arc = ((r > 0.8) & (r < 0.9) & (ang > -0.6) & (ang < 0.3)).astype(float)
    needle = ((np.abs(xx * math.sin(2.2) - yy * math.cos(2.2)) < 0.04) & (xx * math.cos(2.2) + yy * math.sin(2.2) > -0.1) & (r < 0.75)).astype(float)
    face[..., :3] = 0.92
    face[..., 0] -= 0.0
    face[..., :3] = face[..., :3] * (1 - ticks[..., None]) + 0.05 * ticks[..., None]
    face[..., 0] = face[..., 0] * (1 - arc) + 0.8 * arc
    face[..., 1] = face[..., 1] * (1 - arc) + 0.15 * arc
    face[..., 2] = face[..., 2] * (1 - arc) + 0.1 * arc
    face[..., :3] = face[..., :3] * (1 - needle[..., None]) + 0.05 * needle[..., None]
    gimg = V.to_blender_image("D_Tank_Gauge", face)
    c, n, u = gauge_frame()
    fc = tuple(c[i] + n[i] * 0.0175 for i in range(3))
    V.decal(gimg, fc, n, u, 0.1, kinds=("chrome",), depth=0.01)
    # stencils on the skid
    img = V.to_blender_image("D_Tank_Skid", V.text_image(["FT-07   MAX GROSS 1450 KG"], (0.85, 0.85, 0.82), cell=5))
    V.decal(img, (0, -0.5, 0.08), (0, -1, 0), (0, 0, 1), 0.5, kinds=("steel",), depth=0.05)
    fork = V.to_blender_image("D_Tank_Fork", V.stripes_image(128, 64, orange, (0.08, 0.08, 0.08), period=0.18))
    for x in (-0.42, 0.42):
        for sy in (-1, 1):
            V.decal(fork, (x, sy * 0.5, 0.08), (0, sy, 0), (0, 0, 1), 0.26, 0.14, kinds=("steel",), depth=0.05)
    img = V.to_blender_image("D_Tank_Lift", V.text_image(["LIFT"], black, cell=5, weight=2))
    for sx in (-1, 1):
        V.decal(img, (sx * 1.0, -0.45, 1.34), (0, -1, 0), (0, 0, 1), 0.08, kinds=("orange",), depth=0.08)


def main():
    if "--check-only" not in sys.argv:
        V.reset_scene()
        parts = build()
        decals()
        # one box for the game to collide with: the skid, the frame and the lifting eyes
        collision = [V.collision_box("FuelTank", (2.12, 1.0, 1.46), (0, 0, 0.73))]
        V.finish_asset(parts, KINDS, NAME, atlas_size=1024, samples=32, collision=collision)
    V.check(NAME, figure=(-1.75, -0.2, 0), view=(0.9, -1.3, 0.5), margin=0.78)


if __name__ == "__main__":
    main()
