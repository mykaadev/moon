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

The project's `StartupScene` is the scene the game opens first. Set it in Project Settings, or with `scene.setStartup`. Code adds another scene's entities to the world with `Application.LoadScene(SceneId)` ([loading a scene](#loading-a-scene)). Settings for the whole game, rather than one scene, go in the project's [game settings](Assets.md#game-settings) file.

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

## How it works inside

### Loading a scene

`FScene::Load(World, Types, SceneFile, Prefabs)` reads every `.toml` file of the scene's `Objects` folder, sorted by file name, so a scene loads in the same order on every machine:

```
for each object file
  [Object]                    plain entity: CreateEntity, then SetId(Id)
                              Prefab = <id>: the whole instance made from the prefab, with this Id for its root
  [Components.<Key>]          the part named Key found or added, its values read over the defaults
  [Overrides.<path>...]       an instance only: the values it changed on its other entities
then the parents              a parent may come in a later file
then the world transforms     once, for every entity read
```

A component starts with its defaults and the file sets only what it lists, which is why saving leaves the defaults out. After its tables, each entity is marked changed and its behaviors' `OnValidate` runs. Some problems stop the load: an object without a valid id, two objects with one id, or a `Format` newer than the engine's (1). Others only warn and go on: a type no one registered, a field its type does not have, a parent that is not in the scene, or an instance whose prefab cannot be made (it keeps only its own values).

`Application.LoadScene` first frees the mesh data nothing holds, then adds the scene's entities to the game world as they are: it does not empty the world. Then it sets the screen's clear color from World Settings' background. `FScene::GetSettings<T>(World)` finds the World Settings entity, the first one with an `FSceneSettingsComponent`, and returns a copy of its `T`, or `T`'s defaults. Each call searches, so read it once, such as in `OnStart`.

### Saving

`FScene::WriteObject` writes one entity as text. First comes the header, then one table per part: components in the order they were registered, then behaviors in their own order. A plain entity writes only the values that differ from each type's defaults, and its name goes in the header. An instance's root is compared with its prefab instead:

```toml
[Object]
Id = "2e5bb463-…"
Name = "Cargo At The Pad"
Prefab = "7635a3fa-…"                         # the prefab asset

[Components.Transform]                         # the root: what differs from the prefab's root
Local.Location = [2121.5, 396.4, 0.0]

[Overrides.<path>]                             # another entity of the instance: name or switch, if changed
[Overrides.<path>.Components.Sprite]           # and its values that differ from the prefab's
```

A part that differs in nothing gets no table, and an untouched instance is its header alone. The other entities of an instance never get a file of their own. Entities that a subsystem generates are never written.

The editor keeps each object's text as it was last saved. **Save** writes every object to text again, writes only the files whose text changed (each one replaced whole, through a temporary file), and deletes the files of removed objects. The same comparison counts what is unsaved, again only after an edit.

| Saved text as the unsaved check | |
| --- | --- |
| What it buys | a save touches only the files of changed objects, so version control shows small changes; no value needs a changed flag |
| The catch | after each edit, the next count writes the whole scene to text again, which grows with the scene |
| How to see it | the blue dot on the Outliner rows of unsaved objects; no Insights counter |

### Instances

The prefab library reads each prefab once, into a world of its own, and makes instances by copying from it:

```
library: Rock's world, read once                 the game world
Rock         path ""        ─── copy ───►        Rock 2       id R                    link {Rock, "",      R}
└─ Crystal   path "c41f…"   ─── copy ───►        └─ Crystal   id Derive(R, "c41f…")   link {Rock, "c41f…", R}
```

Each entity of the prefab has a **path**: empty for the root, else the ids of the prefab's objects down to it, joined by `_`. `Instantiate` gives each copy the id `FEntityId::Derive(RootId, Path)`, made from two 64-bit FNV-1a hashes of the root's id and the path. It copies every part but the name, with `MComponentRegistry::CopyParts`, and adds an `FPrefabLinkComponent` with the prefab, the path and the root's id. Then it sets the parents inside the instance, runs `OnValidate`, and puts the root under the parent it was given. Entity references between entities of the prefab are pointed at their copies, through a map from old id to new.

The ids come out the same each time the scene opens, so two things hold: a reference from outside to the Crystal of Rock 2 still finds it, and an `[Overrides.<path>]` table finds its entity by id.

The library reads a prefab's objects with `FScene::ReadObjects`, passing itself as the library, so a nested instance is made from its own prefab, also read only once. A prefab that holds itself, directly or through others, is found while it is still being read and reported. A scene placed as an instance loses its World Settings entity and gains a new root with a transform, named after the scene file; its top entities move under that root.

`Forget()` drops every prefab read so far. The application calls it when any `.prefab`, `.scene` or `.toml` file changes on disk, and the editor when it saves a prefab or applies an instance to it. The next instance of each prefab reads its files again.

| Prefabs read once, instances copied in memory | |
| --- | --- |
| What it buys | placing the hundredth rock copies values in memory, with no file read and no text to parse; an instance's file holds only what it changed |
| The catch | each prefab read stays in memory, one small world each; any changed prefab or scene file makes the library forget them all; a broken prefab stays broken until then |
| How to see it | the Instances panel lists what each instance changed; there is no counter of prefabs read |

Copy, paste and duplicate use `FScene::CopyObjects`. A copied instance root makes a fresh instance and then takes the source's parts, so a copy keeps the changes of its source. A reference between copied entities points at the copy. Paste first reads the text into a world of its own, then copies from there.

## Next

[Guide 8](../Guides/08-MakingAPrefab.md) makes a prefab and places it.
