# Scenes and Prefabs

A scene is a saved group of entities, such as a level or a menu. A prefab is an entity that you set up one time and use many times, such as a crate or an enemy. When you change the prefab, each copy changes also.

## Concepts

| Term | Meaning |
| --- | --- |
| Scene | A `.asset` file and the entities that load with it |
| Prefab | A `.asset` file with one root entity and its children |
| Instance | A copy of a prefab in a scene or a game. It stays connected to the prefab |
| Override | A value that you changed on one instance |

## Make a prefab

1. In the editor, build an entity and its children.
2. Right-click the entity in the **Outliner** and select **Make Prefab**.

The editor saves the prefab in `Content/Prefabs`. Your entity is now its first instance. To place more, drag the prefab from the **Content Browser** into the viewport.

In the **Outliner**, an instance is one folded row. Click its arrow to see its parts.

## Spawn a prefab from code

### 1. Make a property for the prefab

```cpp
#include "Assets/Types/FAssetId.h"
#include "World/Types/FWorldAssetTypes.h"

MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
FAssetId RockPrefab;
```

You can now select the prefab in the editor.

### 2. Make an instance

`SPrefabLibrarySubsystem` makes the instances. It is a session subsystem, and it forgets its prefabs before a frame draws when their files changed. Your game gets it from the application, with `Application.GetSubsystem<SPrefabLibrarySubsystem>()`.

```cpp
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

const TResult<FEntity> Rock = Prefabs.Instantiate(World, RockPrefab);
if (Rock.IsError())
{
    LLogLibrary::Error(LogGame, "{}", Rock.GetError().Message);
    return;
}
Rock->EditComponent<CTransformComponent>().Local.Location = FVector(500.0f, 0.0f, 100.0f);
```

`Instantiate` returns the root of the instance, or an error, for example when the property is empty. Its behaviors start at the next step.

To attach the instance to another entity, give that entity as the third argument.

### Spawn from a behavior

A behavior finds the prefab library through its world:

```cpp
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

SPrefabLibrarySubsystem& Prefabs = *GetWorld().FindSubsystem<SPrefabLibrarySubsystem>();
const TResult<FEntity> Rock = Prefabs.Instantiate(GetWorld(), RockPrefab);
```

[World](World.md) explains subsystems.

## Load a scene

The project file names the scene that opens first. To choose it, open **Edit > Settings > Scenes & Startup** in the editor and select **Startup Scene**.

To go to another scene, empty the world and load the scene into it:

```cpp
Application.ResetWorld();
const TResult<int32> Loaded = Application.LoadScene(NextScene);
```

`NextScene` is an `FAssetId`. To find it by name, call `Application.GetSubsystem<MAssetRegistry>().Resolve("Arena", FWorldAssetTypes::Scene)` and use the `Id` of the result.

**Caution:** do this only in `OnFixedUpdate` or `OnUpdate` of your game class. `ResetWorld` destroys all entities and the subsystems of the world, so a behavior must not call it. After the call, all the entity handles that you kept are invalid, and the game must add its subsystems again.

Without `ResetWorld`, the entities of the new scene join the entities that are already there.

## Common tasks

### Change one instance

Change a value on the instance, in **Details**. This makes an override: the instance keeps this value, and follows the prefab in all other values. You can override:

- the values of components and behaviors
- the name of an entity
- if an entity is on or off.

You can also add components and child entities to an instance.

**Details** shows the name of the prefab at the top. Click the name for the menu of the prefab.

| To | Do this |
| --- | --- |
| Return one value to the value of the prefab | Right-click the property and select **Revert to**, followed by the name of the prefab |
| Return the entity to the prefab | Select **Revert to Prefab** in the menu of the prefab |
| Give all your overrides to the prefab | Select **Apply to Prefab** in the menu of the prefab |
| See all instances and their overrides | Search **Prefab Instances** in the top bar |
| Disconnect an instance from its prefab | Select **Unpack Prefab** in the menu of the prefab |

You cannot delete an entity or a component that comes from the prefab. Turn the entity off instead.

The behaviors that come from the prefab run first, in the order of the prefab. To change that order, use **Move Up** and **Move Down** in the prefab. In an instance, you can move only the behaviors that you added to it.

### Change the prefab

Double-click the prefab in the **Content Browser**. It opens in its own tab. When you save it, each instance takes the new values that it did not override. It also gets the components and entities that you added, and loses those that you removed. If a scene put its own entities below a removed one, they go below the root of the instance and stay at their place.

**Apply to Prefab** on an instance changes the prefab and all its other instances at one time. `Ctrl Z` takes back the prefab and the instances together, and `Ctrl Y` applies the change again. If another program changed the files of the prefab after that, the undo stops with a message and changes nothing.

### Open a scene when a prefab is missing

If a prefab is missing or its files are damaged, each of its instances shows only its root entity, and the log has a warning. You can edit and save the scene: the file keeps all the overrides of the instance, and the entities that the scene put below it. When the prefab is back, open the scene again to see the complete instances.

### Put a prefab in a prefab

Open a prefab and drag a different prefab into it. A ship prefab can contain a flame prefab, for example. When the flame changes, each ship gets the new flame.

A prefab cannot contain itself, directly or through a different prefab. The editor refuses to place or paste such an instance, and a scene follows the same rule.

### Make a variant

Place an instance, change it, and give its root a new name. Search **Make Prefab** in the top bar and press `Enter`. The bar then waits for the entity: type the name of the root, and press `Enter` again. The new prefab has the name of the root. It follows the first one, with your changes.

### Put a scene in a scene

Place a scene in the same way as a prefab. Its entities come below a new entity with the name of the scene, and its world settings do not come with it. This is a good way to build a large level from parts. When you save the placed scene, or it changes on disk, the open scenes that hold it follow it, as they follow a prefab.

### Add settings to each scene

Make a struct for values that a scene holds one time, such as the length of a level. Register it in the module of your game:

```cpp
#include "World/Registries/MComponentRegistry.h"

Types.RegisterSceneSettings<FLevelSettings>();
```

The editor shows it with the world settings, in **Details** when you select nothing. Read it in the game:

```cpp
#include "World/Scenes/Libraries/LSceneLibrary.h"

const FLevelSettings Settings = LSceneLibrary::GetSettings<FLevelSettings>(GetWorld());
```

If the scene has no such settings, you get the defaults of the struct.

### Prevent a pause at the first spawn

The library reads the files of a prefab at its first use, together with those of the prefabs in it. When a scene loads, it reads all the prefabs of the scene. To read a prefab before its first use, call `Prefabs.GetProblem(RockPrefab)` when the level starts. It returns the reason when the prefab cannot load.

When the prefab has a Collider 3D with the shape `Mesh`, the 3D physics reads the model and builds its collision at the first spawn. For a model of 200,000 triangles, this takes about 0.14 seconds. To do it when the level starts:

```cpp
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
MWorld* const Rock = Prefabs.GetWorld(RockPrefab);
if (Physics != nullptr && Rock != nullptr)
{
    const TArray<FEntity> Entities = Rock->GetAuthoredEntities();
    Physics->Prepare(Entities);
}
```

The physics keeps the collision until the world ends, so call it again after `ResetWorld`. For many prefabs, put their entities in one array and call `Prepare` once: the models then build side by side.

## Reference

### Files

A scene and a prefab have the same layout: one `.asset` file, and one `.entity` file for each entity in a folder named by the asset's id.

```text
Content/
├── Scenes/
│   └── Arena.asset
└── 3c5f1e2a-7d04-4f9b-9a61-2b8e0c4d7f15/
    └── __Entities__/
        ├── ea3b9f24-4ea5-42b4-83fe-a34c820cba11.entity
        └── 5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0.entity
```

Because each entity has its own file, two people can work on the same scene in version control. A rename or a move changes only the `.asset` file, as the entities follow its id. The **Content Browser** shows the scene, not its id folder.

A prefab with five entities has five `.entity` files. A scene saves a placed prefab as one file: its root, with only the values you changed.

An entity file holds only the values that are different from the defaults:

```toml
[Object]
Id = "ea3b9f24-4ea5-42b4-83fe-a34c820cba11"
Name = "Rock"
Format = 1
Parent = "5c1e02aa-9a1f-4c55-8f7e-0d2b6b1aa9f0"

[Components.Transform]
Local.Location = [0.0, 120.0, 0.0]

[Components.Sprite]
```

The name of a component table is the name of the type without `F`, `M` and `Component`. A second behavior of the same type gets `-2` after its name. The behaviors run in the order of their tables.

| `[Object]` key | Meaning |
| --- | --- |
| `Id` | The id of the entity. References to the entity use it |
| `Name` | The name |
| `Format` | The version of the file format |
| `Parent` | The id of the parent. Not there when it has none |
| `Folder` | The folder in the **Outliner** |
| `bActive` | `false` when the entity is off |
| `Prefab` | For an instance: the id of its prefab |

An instance is one file, with only its overrides. The overrides of its child entities are in `Overrides` tables:

```toml
[Overrides.91b7e2c4-0d6f-4a3b-8e15-6c2a9f7d4b03.Components.Sprite]
Tint = "#FF8040FF"
```

### Functions

| Function | Result |
| --- | --- |
| `SPrefabLibrarySubsystem::Instantiate` | Makes an instance and returns its root |
| `SPrefabLibrarySubsystem::FindInstanceRoot` | The root of the instance that an entity is part of |
| `SPrefabLibrarySubsystem::FindPath` | An entity of the prefab itself. Give an empty path for the root, for example to read a value before you spawn |
| `MApplication::LoadScene` | Adds the entities of a scene to the world |
| `MApplication::ResetWorld` | Replaces the world with an empty one |
| `MApplicationClient::OnWorldReset` | Override it to let go of entities before `ResetWorld` destroys them |
| `LSceneLibrary::GetSettings` | The settings of the scene |

## How it works

1. At the first use of a prefab, the library reads its files into a small world of its own.
2. `Instantiate` copies each entity from there into your world. It gives each one a new id, which it calculates from the id of the root. The ids are thus the same each time that a scene loads.
3. A reference from one entity of the prefab to another becomes a reference in the new instance.
4. When a file changes on disk, the library reads the prefab again at its next use. If it cannot read the files, it keeps the version that it read last, but makes no new instances.

## Limits

- One bad value in an object file, such as text in a number, stops the load of the whole scene. The log names the entity and the value.
- The engine skips a component that no module registers, and the log shows a warning. If you then save that entity in the editor, its values are lost.
- If you remove an entity from a prefab, the overrides of that entity stay in the files of the instances, with no effect. **Unpack Prefab** removes them.
- A prefab must have one root. Two entities without a parent give an error.

## Source

| Type | Responsibility |
| --- | --- |
| `LSceneLibrary` | Reads, writes and copies entities as object files |
| `SPrefabLibrarySubsystem` | Reads prefabs and makes instances. It is a session subsystem |
| `CPrefabLinkComponent` | Connects an entity of an instance to its prefab |

The code is in `Engine/Source/Engine/World`, in `Scenes` and `Prefabs`.
