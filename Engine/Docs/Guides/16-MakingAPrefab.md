# 16. Making a Prefab

**Guide 16 of 18** · Previous: [15. Making a Scene](15-MakingAScene.md) · Next: [17. Making Things Collide](17-MakingThingsCollide.md) · [All guides](../README.md#guides)

A prefab is a group of entities you build once and place many times, like a rock with its crystal. In this guide you make a prefab from an entity in the editor, place a few instances, change one, and send the change to all of them. Then you place the prefab from game code, as Moon Miner does.

## 1. Make the prefab

Open your project in the editor. Make an entity with a sprite, or use one you have: in the Outliner, right-click it and choose **Prefab → Make Prefab from This**. The same thing from the command palette (**Ctrl K**) or the console:

```text
prefab.create --entity=Rock
```

The editor writes `Content/Prefabs/Rock/`, a folder like a scene's, with `Rock.prefab`, its `.meta` file and an `Objects` folder holding one file per entity. Your entity is now the prefab's first **instance**: the Outliner shows its type as **Prefab**, with the prefab icon, and Details shows a **PREFAB** bar with the prefab's name.

## 2. Place more instances

Right-click the prefab in the Content Browser, along the bottom, and choose **Place in Scene**, or drag it into the view: an instance appears. Double-clicking it opens the prefab itself, in a tab of its own. Or right-click in the viewport: **Place Here → Prefab → Prefabs/Rock** places one where you clicked. Each instance is a copy, with new ids, that still points at the prefab.

## 3. Change one instance

Select one instance and change a value in Details, such as the sprite's **Tint**. A blue dot appears at the left of the row, and of the component's header: Details compares an instance with its prefab, not with the defaults. The arrow at the end of the row takes the value back to the prefab's. The root's **Transform** compares with the defaults instead, because each instance keeps its own place.

## 4. Apply it to every instance

Press **Apply** in the PREFAB bar. The instance's values go into the prefab's files, and every other instance takes them at once, except values it changed itself. **Revert** does the opposite for the selected entity, and **Unpack** cuts an instance loose: its entities become plain entities.

The entities inside an instance come from the prefab, so you cannot delete one on its own: switch it off with its **Active** switch instead, or delete the whole instance.

## 5. Look at the files

Save the scene (**Ctrl S**) and look in its `Objects` folder. An instance is **one** file, its root's, however many entities it has. Its header names the prefab, and its tables hold only what differs. A change to an entity inside the instance, such as the crystal's name, is in an `Overrides` table named by that entity's path in the prefab:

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
```

That is why a change to the prefab reaches the instances: what an instance does not change, it does not save. Even an entity added to the prefab later shows up in every instance the next time the scene opens.

## 6. Place a prefab from code

A game places prefabs while it runs with the application's prefab library. Moon Miner puts a crystal on every rock this way, and dresses its ship with the `Ship` prefab: the ship's sprite, with the `Flame` prefab nested inside it, which the game finds with `FindChild("Flame")`:

```cpp
const TResult<MEntity> Crystal = Application.GetPrefabs().Instantiate(World, Art.CrystalPrefab, RockEntity);
```

The prefab's id comes from the game's data file, `Content/GameData.toml`, as its sprites' ids do:

```toml
[Prefabs]
Crystal = "f7acd7a7-f227-4015-a80a-fb5d4ff520e6"
```

## 7. Put prefabs inside prefabs, and scenes inside scenes

Prefabs nest. Make an entity named `Cluster`, then place two rocks under it: right-click `Cluster` in the Outliner and choose **Create Child → From Prefab → Prefabs/Rock**, twice. Now make a prefab from `Cluster`. Its instances hold two rocks, and when you apply a change to `Rock`, the rocks inside every cluster follow it.

Making a prefab from an instance's root gives a **variant**: a new prefab that starts as the old one, with your changes on top. A `SmallRock` made from a rock whose size you changed is still a rock: when `Rock` turns blue, `SmallRock` does too.

A whole scene can be placed the same way. Right-click a scene in the Content Browser and choose **Place in Scene**, or run `prefab.place --prefab=Scenes/Arena`. It arrives under a new root named after the scene, without its World Settings, and follows the scene as an instance follows its prefab. To change it, open that scene. **Unpack** goes one level: unpacking a cluster leaves its rocks instances of `Rock`.

## Next

[17. Making Things Collide](17-MakingThingsCollide.md): give entities bodies and colliders, and let the physics move them. [Prefabs](../Reference/Prefabs.md) describes the files, the commands and every call.
