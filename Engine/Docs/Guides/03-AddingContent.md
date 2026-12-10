# 3. Adding Content

**Guide 3 of 13** · Previous: [2. Creating a Project](02-CreatingAProject.md) · Next: [4. Building and Running](04-BuildingAndRunning.md)

You will bring a picture and a sound into your project, find them in the Content Browser, and put the picture in the scene.

You need: a project open in its editor (press **Open in Editor** in the Launcher).

## 1. Know what the engine reads

| File | Asset |
| --- | --- |
| `.png` | a picture (texture) |
| `.glb`, `.gltf` | a 3D model (mesh), with its node names giving collision, levels of detail and parts |
| `.wav`, `.ogg` | a sound |
| `.ttf` | a font |
| `.toml` | a data file |
| `.input` | input actions |

Scenes, prefabs, flipbooks, widgets and styles are made in the editor and saved in `Content/` too.

## 2. Bring the files in

Either way works:

- In the **Content Browser**, press **Import…** and pick a picture or a sound. It is copied into the folder you have open.
- Copy the files into the project's `Content/` folder, in any subfolder. The open editor notices new files and adds them at once.

Each new file gets a `.meta` file next to it, holding the asset's **id**: the name the engine knows it by, which stays the same when you rename or move the file. Keep each `.meta` file with its file.

Without the editor, the Launcher imports new files before each build, or on demand:

```sh
Engine/Binaries/Development/Launcher -ImportContent=Projects/MyGame/MyGame.project
```

## 3. Find them in the Content Browser

![Dragging a prefab from the Content Browser into the view](../Images/Guide-DragAsset.png)

- The folder tree is on the left, the assets on the right, with their type under the name.
- **Search assets** filters by name.
- Select an asset to see its path, its id and what uses it.
- **Rename**, **Duplicate**, **Move…** and **Delete** keep the `.meta` file with the asset. Use them instead of the file manager, so references stay right.

## 4. Put the picture in the scene

Drag the picture from the Content Browser into the view. While you drag, the picture follows the mouse in the world, faded, at the spot where it will land. Let go: the editor makes a sprite entity named after the file, selects it, and you can undo it with **Ctrl Z**.

Flipbooks, prefabs and scenes drag in the same way.

## 5. Use the sound

Sounds are not placed. A behavior holds them in a sound property, which you set in **Details** by picking the asset, and plays them from code. [Audio](../Reference/Audio.md) shows how.

## 6. Save

Press **Ctrl S**. The new sprite is saved with the scene.

## Next

[Assets](../Reference/Assets.md) explains ids, `.meta` files and every asset type. For 3D models it lists the [node names](../Reference/Assets.md#meshes), how a model [loads on the workers](../Reference/Assets.md#inside-the-loader), and how `asset.cook` [makes loads faster](../Reference/Assets.md#cooking). A 16-bit grayscale `.png` can be a terrain's heights: [Terrain](../Reference/Terrain.md) turns it into ground with scattered rocks, and [Inside the terrain](../Reference/Terrain.md#inside-the-terrain) shows how. [4. Building and Running](04-BuildingAndRunning.md) covers the build.
