# Playground content

| Folder | Content |
| --- | --- |
| `Scenes/Valley` | The startup scene: the valley with all its places |
| `Prefabs` | The player, the camera, the cart, the rocket, the coins, the crate, the platform, the hint, the rock, and a block to build with |
| `Input` | The input actions and their keys |
| `UI` | The HUD and its style |
| `Settings` | The values that the game class needs |
| `Meshes` | The rock, and the parts of the rocket, one for each color. `MakeMeshes.py` makes them |
| `Materials` | The flame of the rocket. Everything else uses the material `Blockout/Materials/Blockout` with a **Tint** |
| `Terrain` | The heights of the valley, the three ground images, and the image with the place of each |
| `Sounds` | The sounds |
| `Fonts` | JetBrains Mono Bold |

In `Terrain/ValleyLayers.png`, red is grass, green is rock and blue is dirt.

Each asset has a `.meta` file beside it with its id. When you move or rename a file, move or rename its `.meta` file too.

## Credits

| Content | Source | License |
| --- | --- | --- |
| Rock, rocket, terrain | Original, made for `moon` | |
| Sounds | Original, synthesized for `moon` | |
| JetBrains Mono Bold | JetBrains Mono | SIL Open Font License, `Fonts/JetBrainsMono-OFL.txt` |
