# 13. Learning Selene

**Guide 13 of 13** · Previous: [12. Driving the Editor from a Script](12-DrivingTheEditorFromAScript.md)

You will learn how Moon picks, culls and draws meshes, by doing small experiments yourself. Selene, Moon's virtual geometry, is built on these parts, so each part here is one you will meet again inside it.

You need: the engine and the Sandbox built in Development (guide 4), and Insights (guide 10).

This workbook grows with Selene. Part 0 works on today's renderer. Each step of [the plan](../Planning/Selene.md) adds a part when it lands. Each exercise has a goal, what to do, what to look for, and a question. The answers are at the end of each part: try first, then check.

```sh
cd Projects/Sandbox
./Binaries/Development/Sandbox -Open=CullingAndLod/CrateField
```

Open the console with the **`** key, in the game or in the editor. Fly with the scene's Free Camera; its keys are in `Content/Input/Sandbox.input`.

## Part 0: what Selene builds on

### 0.1 See the levels of detail

**Goal:** see a mesh change level as it shrinks on screen.

1. Open **CullingAndLod/CrateField** and run `show lod`. Red is the full mesh, then orange, yellow, green for simpler levels.
2. Fly slowly toward a far crate. Watch its color change.
3. Run `r.LodError 0`, then `r.LodError 4`, then `r.LodError 16`. Watch the colors each time. End with `r.LodError 1`.

**Question:** what does `r.LodError` count, and why does a higher value make far crates simpler sooner?

### 0.2 Find the rule in the code

**Goal:** read the one function that picks a level.

1. Open `Engine/Source/Engine/Rendering/Shaders/Cull.slang` and find `IsLevelShown`.
2. Read the last four lines. `Allowed` is the error, in centimeters, that one pixel (times `r.LodError`) covers at that distance.
3. Each level of a mesh has `LodError` (its own error) and `NextLodError` (the next simpler level's error).

**Questions:**
- Why does the distance subtract the sphere's radius (`length(Sphere.xyz) - Sphere.w`)?
- Two levels have errors 0.4 cm and 3 cm. At a distance where `Allowed` is 1 cm, which one draws? Can both draw at once?

### 0.3 Change the rule yourself

**Goal:** make a change to a shader, see its effect, and undo it.

1. In `IsLevelShown`, change the `Allowed` line to multiply the result by 8:
   ```slang
   const float Allowed = 8.0 * (View.LodBase + View.LodPerDistance * Distance) / max(LargestScale, 1e-6);
   ```
2. Build (`Engine/Build.sh Development --project Projects/Sandbox`) and open CrateField with `show lod` again.
3. Compare with 0.1. Then undo the change with `git checkout -- Engine/Source/Engine/Rendering/Shaders/Cull.slang` and build again.

**Question:** your change has the same effect as which console command?

### 0.4 See what culling keeps

**Goal:** see the GPU drop the copies the camera cannot see.

1. In CrateField, run `show culling.freeze`. A cyan frustum stays where the eye is.
2. Fly backward and turn around. The crates outside the cyan frustum are gone: the GPU did not draw them.
3. Open Insights (**F1 → Window → Insights**). Find the `Render.VisibleInstances` counter. Run `show culling.freeze` again to let go, and turn the camera from the field to the sky.

**Question:** why is culling done on the GPU, and not on the CPU, one entity at a time?

### 0.5 See occlusion

**Goal:** see the two passes of occlusion culling.

1. Open **CullingAndLod/OcclusionWall** and run `show occlusion`.
2. Stand still: everything drawn is blue (seen last frame, drawn in pass one).
3. Turn the camera quickly. For one frame, the new side is orange: pass two found it against the depth pyramid.
4. In Insights, compare `GPU.Meshes` with `r.OcclusionCulling true` and with `r.OcclusionCulling false`.

**Question:** why can a mesh hidden behind the wall skip drawing, even though it is inside the frustum?

### 0.6 Find a bug before it bites

**Goal:** read GPU code the way the Selene team does: what happens when many threads write the same place?

1. In `Cull.slang`, read `IsNewlySeen`. One thread runs it for each **section** of each copy. A mesh with three parts has three sections that share one `Section.Primitive`.
2. Today every section of a copy is tested against the copy's sphere, so all three threads get the same answer.
3. Selene gives each cluster its own sphere. Imagine a copy with two clusters: one behind the wall, one in the open.

**Questions:**
- What value does `Occlusion.Seen[Section.Primitive]` end with?
- What goes wrong next frame?
- How would you change the write so the answer is right whatever order the threads run in?

### 0.7 Shadows that are kept

**Goal:** see why still shadows cost almost nothing.

1. Open **Shadows/MovingCasters** and run `show shadow.regions`. Green is kept from earlier frames, red is drawn again this frame, blue cascades draw every frame.
2. In Insights, note `GPU.Shadows`. Run `r.ShadowCache false` and note it again. Run `r.ShadowCache true`.

**Question:** Selene's step S.4 culls shadows by cluster. Why must the kept far cascade use a cut that does not depend on the camera?

### 0.8 Make a baseline

**Goal:** have numbers to compare each Selene step against.

```sh
./Binaries/Development/Sandbox -Open=CullingAndLod/CrateField -Benchmark=20 -Offscreen
```

1. Open the report (its path is in the log). Note `AverageFps`, `OnePercentLowFps` and the `[Milliseconds.Render]` table.
2. The log also names a `.mtrace` file: the trace of the last frames. Open it in the standalone Insights (`Engine/Binaries/Debug/Insights`, **Sessions**) and note `GPU.Meshes` and `GPU.Shadows`.
3. Keep both files. When S.1 lands, you will run the same command on **Selene/Clusters** and compare.

**Question:** why does the benchmark move the game by a fixed step each frame?

### 0.9 The cluster rule on paper

**Goal:** check by hand that the rule draws each part of a mesh exactly once.

A mesh has four clusters at level 0 (A, B, C, D), two at level 1 (E covers A and B; F covers C and D), and one root at level 2 (G covers E and F). The errors, already in pixels for this view:

| Cluster | Own error | Parent's error |
| --- | --- | --- |
| A, B | 0 | 0.6 (E) |
| C, D | 0 | 2.5 (F) |
| E | 0.6 | 4 (G) |
| F | 2.5 | 4 (G) |
| G | 4 | ∞ |

The rule: draw a cluster when its own error ≤ the budget < its parent's error.

**Questions:**
- With a budget of 1 pixel, which clusters draw?
- With a budget of 3 pixels?
- Why must a parent's error never be smaller than its child's?

### Answers to Part 0

<details>
<summary>0.1</summary>

`r.LodError` is the error allowed, in pixels. A level may draw while the distance between its surface and the full mesh's is at most that many pixels on screen. A higher value allows bigger errors, so simpler levels are good enough at shorter distances. `r.LodError 0` draws every mesh at full detail.
</details>

<details>
<summary>0.2</summary>

- The nearest point of the mesh is closer than its center. Using the nearest point is the safe choice: no part of the mesh shows more error than allowed.
- The level with 3 cm draws when `Allowed` is at least 3 cm. At 1 cm, the 0.4 cm level draws, because 0.4 ≤ 1 < 3. Both cannot draw: the ranges [0.4, 3) and [3, next) do not overlap.
</details>

<details>
<summary>0.3</summary>

`r.LodError 8`: the console value multiplies the same `Allowed` value.
</details>

<details>
<summary>0.4</summary>

The GPU tests thousands of spheres in parallel, in well under a millisecond, and writes the draw list where the draws read it. The CPU never waits for the result, and the frame costs the same whatever the camera sees.
</details>

<details>
<summary>0.5</summary>

Pass one draws what was seen last frame and builds a depth pyramid from it: the wall is in it. Pass two tests each remaining copy's sphere against the pyramid. A sphere entirely behind the wall's depth is hidden, so it is not drawn.
</details>

<details>
<summary>0.6</summary>

- Whatever the last thread to write it wrote: 0 or 1, by chance.
- If it ends 0, the copy is not drawn in pass one next frame, though half of it is in the open. It pops in late, or flickers.
- Clear `Seen` at the start of the frame and set it with an atomic OR (`InterlockedOr`), so any thread that sees the copy marks it seen, and nothing writes 0. This is step S.0 of the plan.
</details>

<details>
<summary>0.7</summary>

The kept cascade is drawn once and reused while nothing in it moves. If its cut followed the camera, every camera move would change which clusters cast, and every region would draw again each frame. The saving would be gone.
</details>

<details>
<summary>0.8</summary>

So every run plays the same frames on every machine. Two runs then differ only in the code, not in timing luck.
</details>

<details>
<summary>0.9</summary>

- Budget 1: A and B do not draw (1 is not < 0.6). E draws (0.6 ≤ 1 < 4). C and D draw (0 ≤ 1 < 2.5). F does not (2.5 > 1). G does not. So E, C, D: each part once.
- Budget 3: E and F draw (0.6 ≤ 3 < 4 and 2.5 ≤ 3 < 4). Nothing else.
- If a parent were less wrong than its child, a budget between them would draw neither (a hole) or both (overlap). Forcing errors to grow toward the root makes exactly one level true for each part.
</details>
