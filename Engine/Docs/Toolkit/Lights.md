# Lights

A level can have many lights. The **Lights** panel shows all of them in one table, so you can compare them and change them without a search through the **Outliner**.

![The Lights panel with the light of the sky and three lamps](Images/Lights-Panel.png)

The picture shows the scene `Lights/Street2D` of the project Sandbox.

## Set the mood of a level

1. Open **Window > Debug > Lights**.
2. Click the switch before a name to turn that light off. You see at once what it does for the picture. Click again to turn it on.
3. Change a value in the table, such as **Intensity** or **Color**. The viewport shows the result while you drag.
4. Double-click a name to look at that light in the viewport.

There is a table for each kind of light: **Sun**, **Sky** and **Lamps**. A lamp is a **Point Light**, which shines in all directions, or a **Spot Light**, which shines in a cone.

| To | Do this |
| --- | --- |
| Find a light | Type a part of its name in **Search lights** |
| See all values of a light | Click its name. **Details** shows them |
| Undo | Press `Ctrl+Z` |

The line beside the search tells how many lights there are, and how many are off.

> [!NOTE]
> A light that you turn off stays off in the game. The switch is the same as **Active** in **Details**.

## Find out why it is dark or slow

- Set the view from **Lit** to **Lighting** at the top right of the viewport. It shows the light alone, without the colors of the surfaces.
- Give a lamp the smallest **Range** that looks right. A lamp costs time only where its range reaches.
- Turn off **Cast Shadows** for small lamps that nothing stands in front of.

## When something is wrong

| You see | Do this |
| --- | --- |
| The panel says "No lights in this scene." | Add a light: **+** in the **Outliner** |
| A lamp of a prefab changes only here | Open the prefab and change it there, or select **Apply to Prefab** in the menu of the prefab |
| A light that your code makes is missing | Lights that another entity makes are left out. Change that entity |

## More

[Light](../Technical/Light.md) explains each kind of light and its values.
