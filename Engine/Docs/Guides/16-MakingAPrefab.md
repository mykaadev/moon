# 16. Making a Prefab

**Guide 16 of 16** · Previous: [15. Making a Scene](15-MakingAScene.md) · [All guides](../README.md#guides)

A prefab is a group of entities you build once and place many times, like a rock with its crystal. In this guide you make a prefab from an entity in the editor, place a few instances, change one, and send the change to all of them. Then you place the prefab from game code, as Moon Miner does.

## 1. Make the prefab

Open your project in the editor. Make an entity with a sprite, or use one you have: in the Outliner, right-click it and choose **Prefab → Make Prefab from This**. The same thing from the command palette (**Ctrl K**) or the console:

```text
prefab.create --entity=Rock
```

The editor writes `Content/Prefabs/Rock/`, a folder like a scene's, with `Rock.prefab`, its `.meta` file and an `Objects` folder holding one file per entity. Your entity is now the prefab's first **instance**: the Outliner shows its type as **Prefab**, with the prefab icon, and Details shows a **PREFAB** bar with the prefab's name.

## 2. Place more instances

Double-click the prefab in the Content tab of the drawer: an instance appears in the middle of the view. Or right-click in the viewport: **Place Here → Prefab → Prefabs/Rock** places one where you clicked. Each instance is a copy, with new ids, that still points at the prefab.

## 3. Change one instance

Select one instance and change a value in Details, such as the sprite's **Tint**. A dot appears before the label, and the component's header says "1 changed": Details compares an instance with its prefab, not with the defaults. The arrow at the end of the row takes the value back to the prefab's. The root's **Transform** compares with the defaults instead, because each instance keeps its own place.

## 4. Apply it to every instance

Press **Apply** in the PREFAB bar. The instance's values go into the prefab's files, and every other instance takes them at once, except values it changed itself. **Revert** does the opposite for the selected entity, and **Unpack** cuts an instance loose: its entities become plain entities.

## 5. Look at the files

Save the scene (**Ctrl S**) and open the object file of an instance. Its header names the prefab and the prefab's object it came from, and its tables hold only what differs:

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

That is why a change to the prefab reaches the instances: what an instance does not change, it does not save.

## 6. Place a prefab from code

A game places prefabs while it runs with the application's prefab library. Moon Miner puts a crystal on every rock this way, and a flame on the ship:

```cpp
const TResult<FEntity> Crystal = Application.GetPrefabs().Instantiate(World, Art.CrystalPrefab, RockEntity);
```

The prefab's id comes from the game's data file, `Content/GameData.toml`, as its sprites' ids do:

```toml
[Prefabs]
Crystal = "f7acd7a7-f227-4015-a80a-fb5d4ff520e6"
```

## Next

This is the last guide. [Prefabs](../Reference/Prefabs.md) describes the files, the commands and every call; the [Engine Guide](../Design/EngineGuide.md#14-roadmap) shows what comes next.
