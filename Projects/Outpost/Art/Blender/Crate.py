"""Crate: a 1 m cargo crate with an aluminum frame, orange corner castings, a lid,
draw latches, side handles and runners for a fork. Stencils are in its image.

Run: blender -b --factory-startup --python Art/Blender/Crate.py
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import VehiclesCommon as V  # noqa: E402

NAME = "Crate"

KINDS = {
    "panel": V.kind((0.80, 0.80, 0.77), roughness=0.55, vary=0.05, wear=0.35, wear_color=(0.42, 0.43, 0.44), dust=0.45, dust_low=0.3, label="CratePanel"),
    "frame": V.kind((0.74, 0.75, 0.76), metallic=1.0, roughness=0.36, vary=0.08, vary_scale=9.0, dust=0.35, dust_low=0.25, edge_dark=0.0, label="AluminumFrame"),
    "orange": V.kind((0.93, 0.38, 0.06), roughness=0.5, wear=0.55, wear_color=(0.55, 0.55, 0.55), dust=0.4, label="SafetyOrange"),
    "dark": V.kind((0.075, 0.075, 0.08), roughness=0.75, vary=0.1, wear=0.25, wear_color=(0.3, 0.3, 0.3), dust=0.55, dust_low=0.5, label="DarkRubber"),
}


def build():
    parts = []
    S = 1.0            # outer size
    H0 = 0.07          # runner height; the body sits on the runners
    top = 1.0
    zc = (H0 + top) / 2
    hz = top - H0      # body height
    r = 0.055          # frame rail section
    c = 0.10           # corner casting size

    # body: lower shell and lid, inset from the frame, with a seam between them
    inset = 0.035
    lid_h = 0.2
    seam = 0.012
    lower_h = hz - lid_h - seam
    parts.append(V.box("Crate_Body", (S - 2 * inset, S - 2 * inset, lower_h), (0, 0, H0 + lower_h / 2), kind="panel", bevel=0.012, segments=1, open_faces=("+Z",)))
    parts.append(V.box("Crate_Lid", (S - 2 * inset + 0.012, S - 2 * inset + 0.012, lid_h), (0, 0, top - lid_h / 2), kind="panel", bevel=0.014, segments=1, open_faces=("-Z",)))

    # a dark gasket that fills the seam under the lid
    parts.append(V.box("Crate_Gasket", (S - 2 * inset - 0.012, S - 2 * inset - 0.012, seam + 0.02), (0, 0, H0 + lower_h + seam / 2), kind="dark", open_faces=("+Z", "-Z")))

    # frame rails on the twelve edges, between the corner castings
    L = S - 2 * c + 0.01
    h = S / 2 - r / 2
    zs = (H0 + r / 2, top - r / 2)
    for i, z in enumerate(zs):
        for s in (-1, 1):
            parts.append(V.box("Crate_RailX%d%d" % (i, s > 0), (L, r, r), (0, s * h, z), kind="frame", bevel=0.007, segments=1))
            parts.append(V.box("Crate_RailY%d%d" % (i, s > 0), (r, L, r), (s * h, 0, z), kind="frame", bevel=0.007, segments=1))
    Lz = hz - 2 * c + 0.01
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(V.box("Crate_Post", (r, r, Lz), (sx * h, sy * h, zc), kind="frame", bevel=0.007, segments=1))

    # corner castings, slightly proud of the frame
    for sx in (-1, 1):
        for sy in (-1, 1):
            for z in (H0 + c / 2, top - c / 2):
                parts.append(V.box("Crate_Corner", (c, c, c), (sx * (S / 2 - c / 2 + 0.004), sy * (S / 2 - c / 2 + 0.004), z), kind="orange", bevel=0.012, segments=1))

    # one stiffening rib around the lower shell
    rz = H0 + lower_h * 0.42
    face = S / 2 - inset
    for s in (-1, 1):
        parts.append(V.box("Crate_RibX", (S - 2 * c, 0.022, 0.05), (0, s * (face + 0.011), rz), kind="panel", bevel=0.006, segments=1))
        parts.append(V.box("Crate_RibY", (0.022, S - 2 * c, 0.05), (s * (face + 0.011), 0, rz), kind="panel", bevel=0.006, segments=1))

    # draw latches on the front and back: a plate on the shell, a lever, a keeper on the lid
    for sy in (-1, 1):
        for x in (-0.26, 0.26):
            y = sy * (face + 0.008)
            parts.append(V.box("Crate_LatchPlate", (0.1, 0.016, 0.1), (x, y, top - lid_h - seam - 0.06), kind="frame"))
            parts.append(V.box("Crate_LatchLever", (0.06, 0.03, 0.16), (x, sy * (face + 0.024), top - lid_h - 0.01), kind="dark", bevel=0.008, segments=1, taper=(0.75, 0.8)))
            parts.append(V.box("Crate_LatchKeeper", (0.08, 0.018, 0.04), (x, sy * (face + 0.012), top - lid_h + 0.06), kind="frame"))

    # side handles: a bar on two blocks
    for sx in (-1, 1):
        x0 = sx * (face + 0.012)
        zh = H0 + lower_h * 0.78
        for y in (-0.16, 0.16):
            parts.append(V.box("Crate_HandleBlock", (0.026, 0.05, 0.06), (x0, y, zh), kind="dark", bevel=0.006, segments=1))
        parts.append(V.sweep("Crate_HandleBar", [(x0, -0.16, zh), (x0 + sx * 0.05, -0.12, zh), (x0 + sx * 0.05, 0.12, zh), (x0, 0.16, zh)], 0.013, sides=6, kind="frame", fillet=0.03, fillet_steps=2))

    # runners for a fork, and stacking pads on the lid
    for y in (-0.33, 0.33):
        parts.append(V.box("Crate_Runner", (S - 0.04, 0.14, H0), (0, y, H0 / 2), kind="dark", bevel=0.01, segments=1))
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(V.box("Crate_StackPad", (0.12, 0.12, 0.012), (sx * 0.28, sy * 0.28, top + 0.006), kind="dark"))
    return parts


def decals():
    face = 0.5 - 0.035
    top = 1.0
    black = (0.06, 0.06, 0.06)
    orange = (0.93, 0.38, 0.06)
    # front: the crate's number and mass
    img = V.to_blender_image("D_Crate_Number", V.text_image(["CARGO 04"], black, cell=10, weight=2))
    V.decal(img, (-0.06, -face, 0.62), (0, -1, 0), (0, 0, 1), 0.56, kinds=("panel",))
    img = V.to_blender_image("D_Crate_Mass", V.text_image(["MASS 180 KG", "OUTPOST LOGISTICS"], black, cell=6))
    V.decal(img, (-0.12, -face, 0.22), (0, -1, 0), (0, 0, 1), 0.44, kinds=("panel",))
    img = V.to_blender_image("D_Crate_Emblem", V.emblem_image(256, orange))
    V.decal(img, (0.3, -face, 0.22), (0, -1, 0), (0, 0, 1), 0.16, kinds=("panel",))
    # lid band: hazard stripes along the front and back of the lid
    stripes = V.stripes_image(1024, 128, orange, (0.08, 0.08, 0.08), period=0.06)
    img = V.to_blender_image("D_Crate_Stripes", stripes)
    for sy in (-1, 1):
        V.decal(img, (0, sy * (face + 0.006), top - 0.17), (0, sy, 0), (0, 0, 1), 0.86, 0.05, kinds=("panel",))
    # sides: arrows up, the side's content code
    import numpy as np
    arr = np.zeros((256, 256))
    yy, xx = np.mgrid[0:256, 0:256] / 255.0
    arr[(yy > 0.08) & (yy < 0.5) & (np.abs(xx - 0.5) < (yy - 0.08) * 0.9)] = 1
    arr[(yy >= 0.5) & (yy < 0.95) & (np.abs(xx - 0.5) < 0.14)] = 1
    arrow = V.rgba_from_mask(V._blur(arr, 1), black)
    aimg = V.to_blender_image("D_Crate_Arrow", arrow)
    for sx in (-1, 1):
        for y in (-0.3, 0.3):
            V.decal(aimg, (sx * face, sx * y, 0.6), (sx, 0, 0), (0, 0, 1), 0.12, kinds=("panel",))
        img = V.to_blender_image("D_Crate_Side%d" % (sx > 0), V.text_image(["04", "SPARES" if sx > 0 else "FILTERS"], black, cell=10, weight=2))
        V.decal(img, (sx * face, 0, 0.22), (sx, 0, 0), (0, 0, 1), 0.3, kinds=("panel",))
    # back: a white label plate with a bar code
    rng = np.random.default_rng(4)
    lab = np.ones((160, 320, 4))
    lab[..., :3] = 0.93
    x = 20
    while x < 300:
        w = int(rng.integers(2, 7))
        if rng.random() > 0.45:
            lab[18:110, x:x + w, :3] = 0.05
        x += w + int(rng.integers(1, 4))
    txt = V.text_mask(["OP-0418-04"], cell=3)
    th, tw = txt.shape
    y0, x0 = 118, (320 - tw) // 2
    lab[y0:y0 + th, x0:x0 + tw, :3] *= (1 - txt[..., None] * 0.95)
    lab[:4] = lab[-4:] = 0.55
    img = V.to_blender_image("D_Crate_Label", lab)
    V.decal(img, (0.2, face, 0.22), (0, 1, 0), (0, 0, 1), 0.24, kinds=("panel",))
    img = V.to_blender_image("D_Crate_Back", V.text_image(["CARGO 04"], black, cell=10, weight=2))
    V.decal(img, (-0.18, face, 0.62), (0, 1, 0), (0, 0, 1), 0.44, kinds=("panel",))
    # lid top
    img = V.to_blender_image("D_Crate_Top", V.text_image(["STACK MAX 3", "NO STEP"], black, cell=8))
    V.decal(img, (0, 0, top), (0, 0, 1), (0, 1, 0), 0.4, kinds=("panel",))


def main():
    if "--check-only" not in sys.argv:
        V.reset_scene()
        parts = build()
        decals()
        # one box for the game to collide with: the body, the frame and the handles
        collision = [V.collision_box("Crate", (1.08, 1.01, 1.012), (0, 0, 0.506))]
        V.finish_asset(parts, KINDS, NAME, atlas_size=1024, samples=32, collision=collision)
    V.check(NAME, figure=(-1.05, 0.1, 0), view=(0.9, -1.3, 0.55), margin=0.8)


if __name__ == "__main__":
    main()
