# Prefabs

A prefab is a hierarchy of entities to place many times: a rock with its crystal, a turret with its parts. You make it once, place instances of it in scenes, and a change to the prefab reaches every instance, except where an instance changed that value itself. Prefabs are made of entities, not C++ classes, so the same reflection, files and commands as [scenes](Scenes.md) work on them.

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

An instance is a copy of the prefab's entities, each with a new id. Each one carries an `FPrefabLinkComponent`: the prefab's asset id, and the id of the prefab's object it came from. The instance's **root** is the farthest parent linked to the same prefab.

A scene saves an instance's entity with `Prefab` and `Source` in its header, and only the values that differ from the prefab's object; a component that differs in nothing has no table:

```toml
[Object]
Id = "a8d0f6c2-5b1e-4c7a-9d33-0e4f8b2a6c91"
Name = "Rock 2"
Format = 1
Prefab = "4f1c9a7e-2d3b-4e8f-a6c0-9b5d7e1f3a24"
Source = "2f6c1d0e-8a43-4b5f-9a21-7c0d3e9b5a14"

[Components.Transform]
Local.Location = [300.0, 0.0, 0.0]
```

Reading it, the entity starts as a copy of the prefab's object, then takes its own values. That is how a change to the prefab reaches the instances: what they did not change, they do not save, so they take the prefab's value. An instance keeps the components its prefab gives it; removing one fails, and says to unpack the instance first. Entities added under an instance are its own; children added to the prefab later reach new instances, not the ones already placed.

## In code

`MPrefabLibrary` (`World/Prefab.h`, in the World module) reads each prefab once, into a world of its own. The application owns one: `Application.GetPrefabs()`.

| Call | Does |
| --- | --- |
| `Prefabs.Instantiate(World, PrefabId, Parent)` | makes an instance in a world and returns its root; a game places prefabs this way at run time |
| `Prefabs.FindSource(PrefabId, SourceId)` | the prefab's entity that an instance's entity came from, in the library's world |
| `Prefabs.GetObjects(PrefabId)`, `Prefabs.GetFile(PrefabId)` | the prefab's object texts and its file |
| `Prefabs.Forget(PrefabId)` | reads the prefab's files again at the next use |
| `MPrefabLibrary::FindInstanceRoot(Entity)`, `GetInstanceEntities(Root)` | an instance's root, and every entity of the instance |

`FScene::WriteObject`, `ReadObjects` and `Load` take the library as their last argument: with it, an instance writes and reads only its differences. `Application.LoadScene` and the editor pass it.

## Commands

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `prefab.create` | Make Prefab | `entity` (required), `name`, `folder` | makes `Content/Prefabs/<name>` from an entity and the entities under it; they become its first instance. Fails for entities that are part of an instance already |
| `prefab.place` | Place Prefab | `prefab` (required), `location`, `parent` | places an instance, such as `--prefab=Prefabs/Rock --location=[300, 0, 0]` |
| `prefab.apply` | Apply Overrides to Prefab | `entity` (required) | writes an instance's values into its prefab's files; the other instances in the open scene follow them at once where they did not change a value |
| `prefab.revert` | Revert to Prefab | `entity` (required), `path` | takes an entity of an instance back to the prefab's values, or one property such as `--path=Sprite.Tint` |
| `prefab.unpack` | Unpack Prefab | `entity` (required) | makes an instance's entities plain entities |

An instance's root keeps its own place: its `Transform` is never applied to the prefab nor reverted. Making and applying a prefab write files, which undo does not take back; placing, reverting, unpacking, and the links that making adds, can be undone. A prefab is named by its id, its file's path in `Content`, or its folder, such as `Prefabs/Rock`; the [asset commands](Commands.md#the-asset-commands) rename, move, duplicate and delete prefabs as they do scenes, with their folders.

## Not yet

Nested prefabs (an instance inside a prefab), the prefab editor of the PrefabEditor board, and children of a prefab that reach the instances already placed.
