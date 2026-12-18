# 13. Learning Selene

**Guide 13 of 13** · Previous: [Automating the Editor](12-AutomatingTheEditor.md)

In this workbook, you see how moon draws thousands of meshes and stays fast. A **mesh** is a 3D shape made of triangles.

**Selene** is moon's system for very detailed meshes. Its main part, which cuts a mesh into small pieces, is not in the renderer. The steps around it are, and four experiments show them.

Try to answer each question before you open the answer.

## Before you start

- Finish [guide 1](01-GettingStarted.md).
- Build and start the Sandbox, moon's collection of test scenes. In File Explorer, right-click the `moon` folder, select **Open in Terminal**, and run:

```bat
Engine\Build.bat --project Projects\Sandbox --run
```

These are the keys that you need:

| Key | What it does |
| --- | --- |
| `Tab` | Opens the list of scenes |
| `WASD`, `E` and `Q` | Fly the camera |
| Arrow keys | Turn the camera |
| Backtick, the key below `Escape` | Opens and closes the console, where you type commands. Close it before you use the other keys |

A **view mode** is a special way to draw the scene. The console command `show` turns one on, and `show lit` goes back to the usual picture.

## 1. See what draws together

The graphics card, or **GPU**, works fastest when it gets a few large jobs. One job is a **draw**.

1. Press `Tab` and select *SphereField*. It has 2,500 meshes, and each mesh is ten smooth spheres.
2. Open the console and type `show wireframe`. You see the triangles.
3. Type `show instances`. Each mesh has its own color.
4. Type `show draws`. Each draw has its own color.
5. Close the console and fly above the field.

**Look for:** how many colors each mode shows.

**Question:** there are 2,500 meshes. Why does `show draws` have so few colors?

<details>
<summary>Answer</summary>

All the meshes are copies of one mesh. moon sends the shape one time, with a list of the places, and the GPU draws all the copies together. So one draw can have thousands of meshes.

</details>

## 2. Change the level of detail

A mesh that is far away covers only a few pixels, so you cannot see its small triangles. A mesh can have simpler copies of itself for this. Each copy is a **level of detail**.

1. Stay in *SphereField*.
2. Type `show lod`. A list on the screen tells you which color is which level.
3. Fly toward a mesh, then away from it.
4. Type `r.LodError 8` and look at the whole field.
5. Type `r.LodError 0` and look again.
6. Type `r.LodError 1`, which is the usual value.

**Look for:** the distance where the color changes.

`r.LodError` is the largest mistake that you accept, in pixels. With `1`, moon uses a simpler level only when its shape is wrong by one pixel or less.

**Question:** why is the limit in pixels, and not in meters from the camera?

<details>
<summary>Answer</summary>

Pixels are what you see. The same distance can be fine for a small stone and too near for a house. A limit in pixels works for every size of mesh, every lens and every screen.

</details>

## 3. Freeze the culling

To **cull** is to skip what the camera cannot see. The first type is simple: skip what is outside the picture.

1. Press `Tab` and select *CrateField*. It has 11,000 objects.
2. Type `r.OcclusionCulling false`, so that you see only one type of culling.
3. Type `show culling.freeze`. moon now remembers this view, and it still culls for it when you move.
4. Close the console.
5. Fly up and back, then turn around.

**Look for:** the blue lines. They are the edges of the view that you froze.

6. Type `show culling.freeze` again to stop it.

**Question:** what is outside of the lines, and what does this save?

<details>
<summary>Answer</summary>

Almost nothing is there. moon did not draw the objects outside of the lines, because the frozen camera could not see them. The GPU saves the work for all of them. In a game you cannot notice it, because the culling always follows the camera.

</details>

## 4. Look behind the wall

An object can be in front of the camera and still be hidden. To skip such objects is **occlusion culling**.

moon does this in two steps. First it draws what it saw in the last frame. Then it tests all the other objects against that picture, and draws the ones that are not hidden.

1. Type `r.OcclusionCulling true`.
2. Press `Tab` and select *OcclusionWall*. It is the same field behind a large wall.
3. Type `show occlusion` and close the console.
4. Fly around the end of the wall.

**Look for:** blue and orange. Blue objects were there in the last frame. Orange objects are new in this one, so they are orange only for a moment.

5. Go back in front of the wall.
6. Type `show culling.freeze`, then fly over the wall.

**Look for:** the empty ground. The wall hid the field from the frozen camera, so moon did not draw it.

7. Type `show culling.freeze` and `show lit` to return to the usual picture.

**Question:** why does moon start with what it saw in the last frame?

<details>
<summary>Answer</summary>

moon must have something in the picture before it can know what is hidden. Two frames are almost the same, so the last one is a very good guess. Objects that the guess missed are found in the second step, in the same frame. So nothing is missing on the screen.

</details>

## Result

You saw four ways that moon avoids work. The same commands work in your own games.

This is the end of the course. Read [Selene](../Technical/Selene.md), [Rendering](../Technical/Rendering.md) and [Views](../Technical/Views.md) to learn more. Or open CoinPilot again, and make it into the game that you want to play.
