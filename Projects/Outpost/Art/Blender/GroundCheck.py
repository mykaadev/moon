"""Re-checks the Ground team's exported assets without rebuilding them: imports each .glb into a
fresh scene, prints its triangle count, bounds, materials and images, and renders its preview.

Run all:  blender -b --factory-startup --python Art/Blender/GroundCheck.py
Run some: blender -b --factory-startup --python Art/Blender/GroundCheck.py -- Rock01 Earth
"""

import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import GroundCommon as G  # noqa: E402

ASSETS = ["Terrain", "Rock01", "Rock02", "Rock03", "Rock04", "Rock05", "Rock06", "Boulder01", "Boulder02", "Earth"]


def check(name):
    glb = os.path.join(G.MESHES_DIR, f"{name}.glb")
    preview = os.path.join(G.PREVIEWS_DIR, f"{name}.png")
    if name == "Terrain":
        G.check_asset(glb, preview, view="terrain", extra_views=(
            (os.path.join(G.PREVIEWS_DIR, "TerrainGround.png"), (-10.0, -62.0, 2.2), (150.0, 108.0, -6.0), 28.0),
            (os.path.join(G.PREVIEWS_DIR, "TerrainCloseup.png"), (105.0, -35.0, 1.8), (125.0, -20.0, -0.5), 30.0),
        ))
    elif name == "Earth":
        G.check_asset(glb, preview, view="sphere")
    else:
        G.check_asset(glb, preview, view="object")


for asset in G.script_args() or ASSETS:
    check(asset)
