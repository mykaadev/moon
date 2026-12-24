# Reference Viewer

The Reference Viewer shows which assets belong together: what uses an asset, and what that asset uses. Look here before you delete, move or replace something.

![The Reference Viewer: a material in the middle, the two scenes that use it on the left, its three textures on the right, and its details in the column beside them](Images/References-Window.png)

| Part | What it is for |
| --- | --- |
| **Bar**, at the top | Choose the asset, how far to look and which sides to show |
| **Graph** | See each asset as a box. The line goes from the asset that uses to the asset that is used |
| **Details**, on the right | Read the path of the asset, how many use it, and what a delete breaks |

## Open it

1. Right-click an asset in the **Content Browser**.
2. Select **Show References**.

You can also select **Window > Reference Viewer**, and choose the asset in the field at the top.

## Read the graph

The asset that you look at is in the middle. What uses it is on the left, and what it uses is on the right. The icon and its color tell the type of each asset.

Hold the mouse over a box to see the path of the asset and the values that hold the link:

![The mouse over a texture, with its path and the name of the value that points at it](Images/References-Tooltip.png)

A box can also be something that is no asset: the settings of the project, or a scene that you have not saved yet.

## Go from asset to asset

Click a box, and that asset moves to the middle. The arrow at the left of the bar goes back.

## Look one step further

Set **Levels** to **2** to see the links of the links too, such as the materials of a scene and the textures of those materials:

![A scene with two levels: the materials that it uses, and the textures that one of them uses](Images/References-Levels.png)

To see only one side, turn **Used By** or **Uses** off.

## Move around in a large graph

| To do this | Do this |
| --- | --- |
| Scroll up and down | Turn the wheel |
| Scroll to the sides | Hold `Shift` and turn the wheel |
| Zoom in and out | Hold `Ctrl` and turn the wheel. What is under the mouse stays there |
| Move the graph | Drag it with the left or the middle mouse button |
| See all of it | `F` |
| Go back to the middle | `Home` |

![All 19 scenes and prefabs that use a crate, from far away, with the zoom in the lower left corner](Images/References-Far.png)

## Find a box

1. Press `Ctrl F`.
2. Type a part of its name, its type or its folder.

The view goes to the first box that matches, and all other boxes become faint. `Enter` goes to the next one. The text turns red when no box matches.

![The word "nor" in the find field, and only the normal map stays bright](Images/References-Find.png)

## Do something with a box

Right-click a box to open its asset, show it in the **Content Browser** or copy its name. A module of your project can add entries to this menu, such as **Show Asset Id** in the picture. [Editor](../Technical/Editor.md#add-a-command) shows how.

<img src="Images/References-Menu.png" width="420" alt="The menu of a texture, with Open, Show in Content Browser, Copy Name and an entry that the project added">

## Delete an asset safely

1. Click the asset, so that it is in the middle.
2. Read **If you delete it** on the right.

*Nothing uses it* means that you can delete it. Otherwise the line names what would lose its link.

## Repair a link to a missing asset

A red box with a dashed line is an asset that is gone, while something still points at it:

![A scene with a red box on its right, and the name of the value to repair in the details](Images/References-Missing.png)

1. Click the asset that points at the red box, on its left.
2. Read in red which value points at the asset that is gone.
3. Click **Open**, and pick another asset for that value.

## Ask from a script

`graph.view` lists the same boxes in a terminal, in a script or for an AI program:

```text
> graph.view --kind=References --about=Bricks
```

Each row has a box and the boxes that it links to.

## If something is wrong

| You see | Do this |
| --- | --- |
| A change that you made a moment ago is not there | Click the round arrow in the bar. It reads the links again, with what you have not saved yet |
| *Cannot be read, so links may be left out* | The file of this asset has an error. The text behind it says which one |
| An asset that only your code names does not show its link | The graph knows the links in assets, scenes and settings, but not in code. Search your code for its name too |

## Next

- [Assets](../Technical/Assets.md): how assets keep their links when you move or rename them
- [Editor](../Technical/Editor.md#show-a-graph): show a graph of your own
