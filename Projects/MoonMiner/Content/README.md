# Moon Miner content

| Folder or file | What it holds |
| --- | --- |
| `GameData.toml` | The startup data of the game: the asset id of each sprite, prefab and font |
| `Levels/Moon/` | The startup level, made in the editor: the camera and the `Moon Miner View` that frames the run, in the folder `Setup`, and the level's World Settings. Each run makes the base, the ship, the rocks and the debris when it starts |
| `Input/` | The input contexts, actions and bindings |
| `Prefabs/` | `Crystal`, placed on every rock, and `Flame`, placed on the ship, made in the editor with prefab.create |
| `Sprites/` | Original sprites, made for this game |
| `Fonts/` | JetBrains Mono Bold, under the SIL Open Font License (`JetBrainsMono-OFL.txt`) |

Every asset has a `.meta` file next to it with its asset id. Keep the two files together when you move or rename one.
