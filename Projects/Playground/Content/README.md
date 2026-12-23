# Playground content

| Folder | Content |
| --- | --- |
| `Scenes/Valley` | The startup scene: the valley with all its places |
| `Prefabs` | The player, the camera, the cart, the rocket, the coins, the crate, the platform, the hint, the rock, and a block to build with |
| `Input` | The input actions and their keys |
| `UI` | The HUD and its style |
| `Settings` | The values that the game class needs |
| `Meshes` | The rock, the rim of the cellar, and the parts of the rocket, one for each color |
| `Materials` | The flame of the rocket. Everything else uses the materials of the module `Blockout`, some with a **Tint** |
| `Terrain` | The heights of the valley, the three ground images, and the image with the place of each |
| `Sounds` | The sounds |
| `Fonts` | JetBrains Mono Bold |
| `Icons` | The icon of the project |

In `Terrain/ValleyLayers`, red is grass, green is rock and blue is dirt.

Each asset is one `.asset` file that holds its id. A scene or prefab keeps its entities in a folder named by its id. Move and rename assets in the Content Browser.

## Credits

| Content | Source | License |
| --- | --- | --- |
| Rock, rocket, terrain | Original, made for `moon` | |
| Sounds | Original, synthesized for `moon` | |
| JetBrains Mono Bold | JetBrains Mono | SIL Open Font License, `Fonts/JetBrainsMono-OFL.txt` |
