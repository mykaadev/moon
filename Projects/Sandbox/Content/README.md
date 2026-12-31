# Sandbox content

| Folder | Content |
| --- | --- |
| `Scenes/<Feature>/<Scene>` | The scenes. The scene menu and `-Open=Feature/Scene` find them by this layout |
| `Meshes` | The models. `NsCharacter` has bones and the clips `Idle`, `Walk`, `Run`, `Wave`, `Slash` and `Air` |
| `Materials` | Bricks and their images, glass, the water of the pool, grass and wood |
| `Sprites` | `Banner`, `Hero`, and its animations |
| `Characters` | The animation sets `Scout` and `ScoutAxe`, their sheets and their flipbooks, and the animation graph `ScoutMoves` |
| `Characters` | And for the model `NsCharacter`: the animation set `NsCharacterSet` and the animation graphs `NsCharacterMoves` and `NsCharacterBlends` |
| `Characters/Parts` | The same character with its arms on a layer of their own: the set `ScoutParts` and the graph `ScoutPartsMoves` |
| `Items` | Small data assets |
| `Chunks` | The chunk `Effects`: the scenes with particles, which a shared game can have in a file of their own |
| `UI` | A status screen and its style |
| `Languages` | The name of English, and the French words of the status screen |
| `Terrain` | `Heights` and `Tint` |
| `Prefabs` | A marker prefab |
| `Sounds` | `Bell`, `Drops`, `Hit`, `Thrust` and `Tune` |
| `Input` | The input actions and their keys |
| `Tiles` | The tile set `LevelTiles` and its texture, and `StoneWallTiles` and `DomeTiles`, whose textures have normal maps |

Each asset is one `.asset` file that holds its id. A scene or prefab keeps its entities in a folder named by its id. Move and rename assets in the Content Browser.

## Credits

| Content | Source |
| --- | --- |
| Models | Original, made for the Sandbox |
| `NsCharacter` | From the plugin NsCharacter by mykaa, MIT license. Its bones and clips are made for the Sandbox |
| Characters and tiles | Original, drawn for the Sandbox |
| Sounds | Original, synthesized for `moon` |
