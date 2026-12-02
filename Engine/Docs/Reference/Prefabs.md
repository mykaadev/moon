# Prefabs

A prefab is a hierarchy of entities to place many times: a rock with its crystal, a turret with its parts. You make it once, place instances of it in scenes, and a change to the prefab reaches every instance, except where an instance changed that value itself. Prefabs are made of entities, not C++ classes, so the same reflection, files and commands as [scenes](Scenes.md) work on them.

## How an instance follows its prefab

An instance's values come in layers. The prefab gives every value; the instance keeps only the values it changed, and those win:

```
prefab Rock:        Sprite.Tint = grey     Sprite.Size = 64     Spin.Speed = 20
instance Rock 2:    Sprite.Tint = orange                         (nothing else)
───────────────────────────────────────────────────────────────────────────
Rock 2 in play:     Sprite.Tint = orange   Sprite.Size = 64     Spin.Speed = 20
```

Change the prefab's size to 80 and every instance grows, because none of them changed its size. Change its tint and Rock 2 stays orange, because it changed that one value. Components and [behaviours](World.md#behaviours-and-tick-groups) layer the same way, value by value.

| Gives | Because |
| --- | --- |
| **One change reaches every copy** | instances hold differences, not copies, so the prefab's values show through wherever an instance did not change them |
| **Small scene files** | an untouched instance is a header naming its prefab, whatever the prefab's size |
| **Clear overrides** | an instance's file lists exactly what it changed, which [Details](#what-an-instance-overrides) marks and can revert |

| Costs | So |
| --- | --- |
| **A scene needs its prefabs** | reading an instance makes it from its prefab first; keep prefabs that scenes use loadable. An instance whose prefab cannot load is read as a plain entity, and saving the scene then writes all its values and none of its overrides |
| **The shape belongs to the prefab** | an instance cannot delete an entity or remove a component that its prefab gives; it switches the entity off, or is [unpacked](#commands) into plain entities first |
| **Changes reach every copy** | a value an instance never changed moves with the prefab, which is the point, and also means a prefab edit can change places you did not look at |

**How to use it:** make a prefab of anything a scene has more than once, or that several scenes share, and place instances of it. Change a value on an instance only where that instance should differ from the rest. When most instances want the same change, change the prefab, or apply the instance's change to it. A prefab of a prefab, with some values changed, is a [variant](#nesting-variants-and-scene-instances).

## Files

A prefab is a folder in `Content`, as a scene is: the prefab file, which is the asset, and one object file per entity.

```text
Content/Prefabs/Rock/
├─ Rock.prefab                                        [Prefab] Format = 1
├─ Rock.prefab.meta                                   its asset id
└─ Objects/
   ├─ 2f6c1d0e-8a43-4b5f-9a21-7c0d3e9b5a14.toml       the root, at the origin
   └─ 91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03.toml       a child
```

The object files have the same form as a scene's. The root has no parent and sits at the origin, so an instance goes where it is placed.

## Instances

An instance is a copy of the prefab's entities in a scene, that follows the prefab. Each of its entities carries an `FPrefabLinkComponent`: the prefab's asset id, the entity's **path** in the prefab, and the id of the instance's **root**. The root's path is empty; any other entity's path is the id of its object in the prefab's files, such as `91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03`.

The ids of an instance's entities derive from its root's id and their path (`FEntityId::Derive`), so they are the same each time the scene opens, and references to them hold.

- **Changing an entity inside an instance** is saved with the instance: its name, its Active switch and its components' values.
- **Deleting one** fails: switch it off, delete the whole instance, or unpack it.
- **Removing a component** that the prefab gives fails too, and says to unpack the instance first.
- **Entities added under an instance's entity** are the scene's own, saved as objects of their own.

## How an instance is saved

A scene saves an instance as **one** object, its root's. The header names the prefab, the root's tables hold only what differs from the prefab's root, and what the instance changed on its other entities is in `Overrides` tables, by path:

```toml
[Object]
Id = "a8d0f6c2-5b1e-4c7a-9d33-0e4f8b2a6c91"
Name = "Rock 2"
Format = 1
Prefab = "4f1c9a7e-2d3b-4e8f-a6c0-9b5d7e1f3a24"

[Components.Transform]
Local.Location = [300.0, 0.0, 0.0]

[Overrides.91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03]
Name = "Big Crystal"
bActive = false

[Overrides.91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03.Components.Sprite]
Tint = "#FF8040FF"
```

Reading it, the scene makes the whole instance from the prefab, then puts the root's values and the overrides on top. A change to the prefab therefore reaches every instance where it did not change that value. An entity added to the prefab later appears in every instance the next time the scene opens. An override for an entity that the prefab no longer has is dropped, with a warning.

## Nesting, variants and scene instances

- **Nested prefabs.** A prefab's objects can be instances of other prefabs: make a prefab from an entity that has instances under it. Their entities' paths go through the nested instance's root, joined by `_`, such as `<rock's id>_<crystal's id>`. A change to the inner prefab reaches every outer prefab and its instances, except where the outer prefab changed that value.
- **Variants.** A prefab whose root is an instance of another prefab is a variant of it. `prefab.create` on an instance's root makes one, and it follows its base wherever it did not change a value.
- **Scenes as instances.** `prefab.place` also takes a scene. The scene's entities arrive under a new root named after the scene, without its World Settings, and follow the scene as instances follow their prefab. Apply does not work on them: open the scene to change it.
- A prefab that holds an instance of itself, directly or through others, gets a warning and a plain entity in the instance's place, never an endless loop.

The editor's **Outliner** marks every entity of an instance with the prefab color. Details shows a **PREFAB** bar, or **SCENE** for a scene instance, on any of them, with "part of" and the root's name on the entities inside.

## In code

`MPrefabLibrary` (`Prefabs/MPrefabLibrary.h`, in the World module) reads each prefab once, with the instances it holds, into a world of its own. The application owns one: `Application.GetPrefabs()`.

| Call | Does |
| --- | --- |
| `Prefabs.Instantiate(World, PrefabId, Parent, RootId)` | makes an instance in a world and returns its root; a game places prefabs this way at run time. `RootId` is left out for a new instance |
| `Prefabs.FindPath(PrefabId, Path)` | the prefab's entity at a path, in the library's world; `""` is the root |
| `Prefabs.GetPaths(PrefabId)`, `GetPathOf(PrefabId, Entity)` | every path of the prefab, sorted, and the path of one of its entities |
| `Prefabs.GetProblem(PrefabId)`, `GetFile(PrefabId)`, `IsScene(PrefabId)` | why the prefab cannot be read, if it cannot; its file; whether it is a scene |
| `Prefabs.Forget()` | reads every prefab's files again at the next use, as after a prefab changed on disk |
| `MPrefabLibrary::FindInstanceRoot(Entity)`, `GetInstanceEntities(Root)` | an instance's root, and every entity of the instance, the root first |
| `MPrefabLibrary::IsSavedAsObject(Entity)`, `GetInstanceId(RootId, Path)` | whether a scene saves the entity as an object of its own; the id of an instance's entity |

`FScene::WriteObject`, `ReadObjects` and `Load` take the library as their last argument. With it, an instance's root writes and reads only its differences and overrides. `FScene::GetObjectEntities(World)` lists the entities a scene saves as objects. `FScene::RenewIds(Texts, Prefabs)` gives copied objects new ids, and their instances' entities the ids that derive from them. `Application.LoadScene` and the editor pass the library.

## Commands

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `prefab.create` | Make Prefab | `entity` (required), `name`, `folder` | makes `Content/Prefabs/<name>` from an entity and the entities under it. An instance of the new prefab takes their place, with the root's id, name and place. Instances among them nest in the prefab, and an instance's root makes a variant. Fails for an entity inside an instance |
| `prefab.place` | Place Prefab | `prefab` (required), `location`, `parent` | places an instance of a prefab or a scene, such as `--prefab=Prefabs/Rock --location=[300, 0, 0]` |
| `prefab.apply` | Apply Overrides to Prefab | `entity` (required), `path` | writes an instance's values into its prefab's files, or one value of an entity with `--path=Sprite.Tint`. Every other instance in the open scene, and those inside other prefabs, follow at once where they did not change a value. Not for scene instances |
| `prefab.revert` | Revert to Prefab | `entity` (required), `path` | takes an entity of an instance back to the prefab's values, or one value such as `--path=Sprite.Tint` |
| `prefab.edit` | Edit Prefab | `prefab` (required), `discard` | opens a prefab, such as `--prefab=Prefabs/Ship`, to change it through the same commands as a scene; `file.saveAll` writes it. The editor opens it in a tab of its own |
| `prefab.unpack` | Unpack Prefab | `entity` (required) | makes an instance's entities plain entities, one level deep: the entities of instances that the prefab held stay part of those instances |

An instance's root keeps its own place: its `Transform` is never applied to the prefab nor reverted. Making and applying a prefab write files, which undo does not take back; placing, reverting, unpacking, and the instance that making puts in place, can be undone. A `path` of `Name` or `Active` reverts or applies the name or the switch of an entity inside the instance. `entity.duplicate`, `edit.copy` and `edit.paste` copy an instance whole, with its overrides, under new ids. A prefab is named by its id, its file's path in `Content`, or its folder, such as `Prefabs/Rock`; the [asset commands](Commands.md#the-asset-commands) rename, move, duplicate and delete prefabs as they do scenes, with their folders.

## Editing a prefab on its own

`prefab.edit --prefab=Prefabs/Ship` opens the prefab as a document, as `scene.open` opens a scene: its entities in a world, changed through the same commands, with undo. `file.saveAll` writes it back as a prefab, and the instances in the open scene take the new values at once, keeping what they override. In the command-line tool the prefab takes the scene's place; the editor opens it in a tab of its own beside the scene ([Prefab tabs](Editor.md#prefab-tabs)).

```sh
MoonMinerCLI "prefab.edit --prefab=Prefabs/Ship" "property.set --entity=Ship --path=Sprite.DrawOrder --value=40" "file.saveAll"
```

## What an instance overrides

`FPrefabCommands::ListOverrides(Root, Types, Prefabs)` lists what an instance holds differently from its prefab: for each entity, each property by its path, such as `Sprite.Tint`, with the prefab's value and the instance's as text, and `Name` and `Active` for entities inside it. A component that the prefab's entity lacks shows with an empty prefab value. The root's place is its own and never listed. References between the instance's entities compare as equal to the prefab's. The editor's [Instances panel](Editor.md#the-instances-panel) shows it.

`FPrefabCommands::FollowPrefabs(World, Types, Prefabs, Change)` runs a function that writes prefab files, so that World's instances take the new values and keep their own: the editor saves its prefab tabs through it.

## Not yet

Removing an entity of a prefab from one instance: switch it off. Simulating physics inside a prefab's tab.
