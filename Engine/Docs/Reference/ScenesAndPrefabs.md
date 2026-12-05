# Scenes and prefabs

A **scene** is a saved world: the entities of one place in the game, such as a level or a menu, with their components and behaviors. A **prefab** is a group of entities set up once and placed many times: a rock with its crystal, a ship with its look. Both are folders of plain text files, and the editor opens both.

![The LargeRock prefab open in a tab: its Crystal child is an instance of the Crystal prefab](../Images/Reference-ScenesAndPrefabs.png)

## Files

A scene is a folder with the scene file and one file per entity, named by the entity's id. A prefab is the same, with a `.prefab` file:

```
Content/Scenes/Moon/
├─ Moon.scene                 the asset that names the scene
└─ Objects/
   ├─ 4a6bb735-….toml         Camera
   └─ f0a2d511-….toml         World Settings
```

An object file holds the entity's id, name, parent and Outliner folder, then each component and behavior with only the values that differ from their defaults:

```toml
[Object]
Id = "4a6bb735-2429-4601-bfd7-f4d40dcae323"
Name = "Camera"
Format = 1
Folder = "Setup"

[Components.Transform]

[Components.Camera]
ViewSize = 1500.0
```

A type is named without its prefix and the word Component: `FSpriteComponent` is `Sprite`, `MShipController` is `ShipController`. One file per entity keeps merges small when two people work on the same scene.

## World Settings

Each scene has one **World Settings** entity, edited in the editor's World Settings tab. It holds the scene's plane (top-down or side), background color and sprite sort, the physics' gravity, and the settings that your game registers with `RegisterSceneSettings` ([World](World.md#a-subsystem)).

The project's `StartupScene` is the scene the game opens first. Set it in Project Settings, or with `scene.setStartup`. Code opens another with `Application.LoadScene(SceneId)`. Settings for the whole game, rather than one scene, go in the project's [game settings](Assets.md#game-settings) file.

A scene file that names a field its type does not have, such as a misspelled `Wieght`, still loads: the value is skipped, with a warning that names the entity and the field. Entities a subsystem generates, such as scattered rocks, are never written to a scene file.

## How an instance follows its prefab

An instance stores only what it changed. The prefab gives every other value:

```
prefab Rock:        Sprite.Tint = grey     Sprite.Size = 64     Rock.BaseOre = 6
instance Rock 2:    Sprite.Tint = orange
──────────────────────────────────────────────────────────────────────────────
Rock 2 in play:     Sprite.Tint = orange   Sprite.Size = 64     Rock.BaseOre = 6
```

Change the prefab's size and every instance grows. Change its tint and Rock 2 stays orange.

| Gives | Costs |
| --- | --- |
| one change to the prefab reaches every copy | a change to the prefab can change places you did not look at |
| small scene files: an untouched instance is one header | an instance cannot delete what its prefab gives; switch it off, or unpack the instance |

In Details, an instance shows a **PREFAB** bar with **Revert** (back to the prefab's values), **Apply** (write this instance's changes into the prefab) and **Unpack** (make plain entities). The Instances panel lists every value an instance changed.

## Nesting

- A prefab can hold instances of other prefabs. Moon Miner's `LargeRock` holds a `Crystal`, and `Ship` holds `ShipLook`.
- A prefab whose root is an instance of another prefab is a **variant** of it.
- A scene can be placed in another scene, as an instance under a root named after it. Its World Settings stay behind.

## Editing a prefab

Double-click a prefab in the Content Browser, or run `prefab.edit --prefab=Prefabs/Ship`. It opens in a tab of its own. **Simulate** in that tab runs its behaviors, physics and flipbooks; Stop puts it back. Save writes it, and the open scene's instances follow at once.

To make a prefab, select an entity and run **Make Prefab** (`prefab.create`). To place one, drag it from the Content Browser into the viewport, or run `prefab.place --prefab=Prefabs/Rocks/LargeRock --location=[300, 0, 0]`.

## Placing from code

```cpp
TResult<MEntity> Rock = Application.GetPrefabs().Instantiate(World, Settings.LargeRock);
if (Rock.IsError()) { FLog::Error(LogGame, "{}", Rock.GetError().Message); }
```

A prefab id in a settings struct or behavior is an `FAssetId` with `AssetType("Prefab")`, so Details offers only prefabs.

## Next

[Guide 8](../Guides/08-MakingAPrefab.md) makes a prefab and places it.
