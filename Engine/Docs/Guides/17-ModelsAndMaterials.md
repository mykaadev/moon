# 17. Models and Materials

**Guide 17 of 26** · Previous: [Light and Sky](16-LightAndSky.md) · Next: [Crates, Doors and Lifts](18-CratesDoorsAndLifts.md)

In this guide, you bring a 3D model into Island, and you make two materials: planks for a crate, and glass for a window.

A **model** is the shape of a thing. A **material** is the look of its surface: the color, the shine, the bumps. One material can be on many models, so you change them all in one place.

## Before you start

- Open Island with the scene from [guide 13](13-ANewPlaceIn3D.md). At the least, you need a 3D scene with a ground, a light and a camera.
- The window at the end goes into the house from [guide 15](15-BuildingRooms.md). Without a house, put it anywhere.

## 1. Bring in the files

The files come with this guide: a lantern as a model, and two images of planks. moon reads models in the format **glTF**, a `.glb` or a `.gltf` file. Every 3D program can export it.

1. In the Content Browser, open `Content`, press `Ctrl Shift N` and call the new folder `Things`.
2. Double-click `Things` to open it.
3. Open the folder `Engine\Docs\Guides\Files` in File Explorer.
4. Drag `Lantern.glb`, `Planks.png` and `PlanksNormal.png` onto the Editor.
5. Look at **Size** in the list: the lantern is 60 cm high. A model from the web is often a hundred times too large or too small, and **Scale** corrects that here.
6. Click **Import**.

## 2. Place the lantern

1. Drag `Lantern` from the Content Browser into the Viewport, next to the crate.
2. Press `End`. The lantern goes down to the floor below it.

You did not choose any color. The model has its own materials: red paint, iron, brass, glass and a flame. It also has a lamp inside. In daylight you see only the flame. When the sun is down, as in [guide 16](16-LightAndSky.md), the lantern lights the things around it.

3. Open **More** in **Static Mesh** in Details. Set **Emissive Scale** to `0`. The flame and its light go out. Set it back to `1`.

You need more than one lantern, so make a [prefab](08-MakingAPrefab.md) of it:

4. Right-click the lantern in the Viewport and select **Make Prefab**.
5. Open the folder `Prefabs` in the Content Browser, and drag `Lantern` from there into the Viewport two times.

## 3. Make a material from an image

1. Go back to the folder `Things` in the Content Browser.
2. Right-click the empty ground, select **New > Material**, and call it `Wood`.
3. Double-click it. A ball shows how the material looks, and the values are beside it.
4. Set these values:

| Field | Value | What it does |
| --- | --- | --- |
| **Color Map** | `Planks` | The picture on the surface |
| **Normal Map** | `PlanksNormal` | The bumps. The light falls into the gaps, but the shape stays flat |
| **Roughness** | `0.6` | `0` is a mirror and `1` is chalk |

5. Click **Cube** above the picture to see the planks on a crate.

![The material Wood on a ball, with its values on the right](Images/Guide-MaterialEditor.png)

The Editor saves each change.

6. Click the tab of your scene, and select the crate.
7. Set **Material** in **Static Mesh** to `Wood`.
8. **Tint** multiplies the color of a material. If the crate has a tint from guide 13, click the arrow beside it to go back to white.

A material covers the whole model, in place of the materials that came with it.

## 4. Make a second one from the first

A material can be **based on** another one. It then holds only what is different.

1. Make another material and call it `DarkWood`.
2. Set **Based On** to `Wood`.
3. Set **Color** to a dark brown, such as `#A5806A`. The color multiplies the image.

Give `DarkWood` to the other crate. When you change **Roughness** in `Wood` now, both change.

## 5. Make a window

1. Make a material and call it `WindowGlass`.
2. Set **Kind** to `Glass`.
3. Set **Color** to a light blue, such as `#BFE3F0`, and **Roughness** to `0.05`. The ball almost disappears, because the glass is clear.
4. Drag `Box` from `Blockout/Shapes` into the opening of a wall.
5. Set its **Scale** to `1`, `0.05`, `1`: 1 m wide, 5 cm thick and 1 m high. Move it until it fills the opening. If the wall looks the other way, exchange the first two numbers.
6. Set its **Material** to `WindowGlass`.
7. Save the scene with `Ctrl S`.

You see the room through the glass. **Opacity** sets how much the glass hides, and **Color** tints what is behind it.

## Result

![Two crates of planks in the evening sun, with a red lantern on top, and the house with glass in its window](Images/Guide-Materials.png)

Island has things of its own, and you can give every surface a look. [3D Rendering](../Technical/Rendering3D.md) lists all the values of a material, and [Assets](../Technical/Assets.md#make-a-3d-model) tells you what a model can contain.

## Next

[Guide 18: Crates, Doors and Lifts](18-CratesDoorsAndLifts.md)
