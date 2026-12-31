# Prefabs

A **prefab** is a thing that you make once and use many times, such as a lantern, an enemy or a door. When you change the prefab, all of them change.

![Four lanterns in a scene, and the panel Prefab Instances. One of them has a tint of its own](Images/Prefabs-Instances.png)

Each one that you place is an **instance**. It follows the prefab, but you can give it values of its own. Such a value is an **override**.

## Make one

1. Build it in a scene: an entity with its components and its children.
2. Right-click its row in the **Outliner** and select **Make Prefab**. The file goes into `Content/Prefabs`.
3. Drag it from the **Content Browser** into the viewport for each one that you need.

What you built is now the first instance.

## Change all of them

1. Double-click the prefab in the **Content Browser**. It opens in a tab.
2. Change it, and press `Ctrl S`.

All instances in all scenes have the change. Only the values that an instance has of its own stay.

## Change only one

Select the instance in the scene and change a value in **Details**. It has an override now, and a round arrow beside it. The name of the prefab at the top of **Details** opens a menu:

| To | Do this |
| --- | --- |
| Take the value of the prefab again | Click the round arrow, or select **Revert to Prefab** for all values |
| Give your values to the prefab, so that all have them | Select **Apply to Prefab** |
| Make it a thing of its own | Select **Unpack Prefab** |

## See who follows

1. Select an instance.
2. Search **Prefab Instances** in the top bar and press `Enter`.

The panel lists every instance in every scene, and how many values each one has of its own. Click a row to see these values, and to revert or apply one of them.

## Prefabs in prefabs

Drag one prefab into another, such as a lantern onto a table. When the lantern changes, the lantern on the table changes too.

For a second kind of the same thing, such as a blue lantern, make a **variant**: place an instance, change it, rename it, and select **Make Prefab** again. The variant follows the first prefab, with your changes.

## When something is wrong

| You see | Do this |
| --- | --- |
| An instance does not follow a change | It has an override. Look in **Prefab Instances** |
| You cannot delete a part of an instance | Turn off **Active** of that part, or delete it in the prefab |
| An instance shows nothing, and the log has a warning | The prefab is missing. When it is back, open the scene again. The overrides are not lost |

## More

- [Guide 8](../Guides/08-MakingAPrefab.md) makes a coin and places many of them.
- [Scenes and Prefabs](../Technical/ScenesAndPrefabs.md) explains how code makes instances while the game runs.
