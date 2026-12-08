# Sandbox content

| Folder or file | What it holds |
| --- | --- |
| `Scenes/<Feature>/<Scene>/` | The test bench's scenes, one folder per feature; the scene menu and `-Open=Feature/Scene` find them by this layout |
| `Meshes/` | Original meshes, made for the test bench with Blender scripts (`MakeLightReference.py` makes the light reference set) |
| `Terrain/` | `Heights.png` and `Tint.png`, written by `MakeTerrain.py` |
| `Sounds/` | `Hit.wav` and `Thrust.wav`, original sounds synthesized for Moon Miner |
| `Input/` | The input contexts, actions and bindings |

Every asset has a `.meta` file next to it with its asset id. Keep the two files together when you move or rename one.
