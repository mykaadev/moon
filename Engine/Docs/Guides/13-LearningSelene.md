# 13. Learning Selene

**Guide 13 of 13** · Previous: [12. Driving the Editor from a Script](12-DrivingTheEditorFromAScript.md)

You will learn how Moon picks, culls and draws meshes, by doing small experiments yourself. Selene, Moon's virtual geometry, is built on these parts, so each part here is one you will meet again inside it.

You need: the engine and the Sandbox built in Development (guide 4), and Insights (guide 10).

This workbook grows with Selene. Part 0 works on today's renderer. Each step of [the plan](../Technical/Planning/Selene.md) adds a part when it lands. Each exercise has a goal, what to do, what to look for, and a question. The answers are at the end of each part: try first, then check.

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

## Part S.0: the ground work

S.0 draws nothing new. It fixes the visibility word that 0.6 found, brings in the library that will cut meshes into clusters, and adds the setting that marks a mesh for Selene. [Inside Selene](../Technical/Selene.md) describes all three.

### S0.1 See the word at work

**Goal:** see the visibility word keep the first pass full.

1. Open **CullingAndLod/OcclusionWall**. In the console, run `camera Edge Camera`, then `show occlusion`. The field shows beside the wall.
2. Stand still. Everything is blue: each copy was seen last frame, so the first pass drew it.
3. Run the golden-image test that guards this picture, from the repository's root:
   ```sh
   ctest --test-dir Projects/Sandbox/Intermediate/Development -R OcclusionWallSeen
   ```
4. Open `Projects/Sandbox/Tests/Golden/OcclusionWallSeen.png` and its `.toml` beside it. The `Exec` line is what you typed in step 1.

**Question:** this picture was the same before S.0 and after. Why does the fix change nothing in today's scenes?

### S0.2 Read the fix

**Goal:** predict what the GPU writes, from the code.

1. In `Engine/Source/Engine/Rendering/Shaders/Cull.slang`, read `IsNewlySeen`. Find the one line that writes `Occlusion.Seen`.
2. In `Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanCulling.cpp`, read `PrepareOcclusion`. Find the two `vkCmdFillBuffer` calls: one fills `Last` with 1, one fills `This` with 0.
3. Imagine each section had its own sphere, as clusters will in S.1. Take one crate with three sections. In the second pass, section 1 is hidden, section 2 is out of view, section 3 is in the open.

**Questions:**
- What is the crate's `Seen` word after the second pass? Does the order of the three threads matter?
- Next frame, does the first pass draw the crate?
- When is `Last` filled with 1, and why 1 and not 0?

### S0.3 Break it on purpose

**Goal:** make a change to the shader, see what it breaks, and undo it.

1. In `IsNewlySeen`, put `//` in front of this line:
   ```slang
   InterlockedOr(Occlusion.Seen[Section.Primitive], 1u);
   ```
2. Predict the colors of `show occlusion` before you look.
3. Build: `Engine/Build.sh Development --project Projects/Sandbox`. Then, from `Projects/Sandbox`:
   ```sh
   SDL_VIDEO_DRIVER=offscreen ./Binaries/Development/Sandbox -Open=CullingAndLod/OcclusionWall \
       -Exec="camera Edge Camera; show occlusion" -ExitAfterFrames=30 -Screenshot=NoSeen.png
   ```
4. Open `NoSeen.png`. Run the test of S0.1 again: it fails.
5. Undo with `git checkout -- Engine/Source/Engine/Rendering/Shaders/Cull.slang`, build again, and run the test: it passes.

**Question:** the picture has the same shapes as before. Only the colors changed. What did the frame lose, then?

### S0.4 Measure against your baseline

**Goal:** check that the fix costs nothing you can measure.

1. Run the command of 0.8 again, on the same scene:
   ```sh
   ./Binaries/Development/Sandbox -Open=CullingAndLod/CrateField -Benchmark=20 -Offscreen
   ```
2. Compare `AverageFps`, `OnePercentLowFps` and the `Median` of `[Milliseconds.Render]` with your notes from 0.8.
3. Run it again with `-BenchmarkReport=CrateField.toml` and open that file. Its `[Traced]` table holds the medians of the GPU zones and counters: compare `GPU.Culling`, `GPU.Meshes.Occlusion` and `Render.Occluded`.
4. Run it once more. How much do two runs of the same code differ?

**Question:** S.0 added a buffer fill to every frame. Why is it too small to see, and what is the smallest change you could trust from these runs?

### S0.5 Mark a mesh for Selene

**Goal:** see where the setting lives and what it changes.

1. Open `Projects/Sandbox/Content/Meshes/MaterialSpheres.glb.meta` in a text editor. It has an `[Asset]` table only. MaterialSpheres is dense and never moves, the kind of mesh Selene is for.
2. Open the Sandbox's editor (`./Binaries/Development/SandboxEditor`) and double-click **MaterialSpheres** in the Content Browser, under **Meshes**. The Asset Viewer opens. Find **Triangles** under **Geometry**, then, below **Used By**, the **Import** section and its **Selene** box.
3. Tick **Selene**. Look at the `.meta` file again: it has `[Import]` and `bSelene = true`.
4. Untick it. The `[Import]` table is gone. Run `git status`: the file is as it was.
5. In `Engine/Source/Engine/Assets/Private/Assets/Library/FCookedFile.cpp`, read `GetKey`.

**Questions:**
- Why does the file hold `[Import]` only when a value differs from the default?
- Which of these cook the mesh again: ticking **Selene**; adding a comment line to the `.meta` file; moving the `.glb` and its `.meta` to another folder?

### S0.6 Cut a square

**Goal:** run the library Selene will build on, and check its numbers by hand.

1. Run its test:
   ```sh
   Engine/Binaries/Development/AuthoringTests -tc="meshoptimizer*"
   ```
2. Read `Engine/Source/Engine/Authoring/Tests/MeshoptimizerTests.cpp`. The square has `Cells = 16` quads along each side, two triangles each.

**Questions (on paper):**
- How many triangles and how many corners does the square have?
- At most 128 triangles each: what is the fewest clusters it can cut into?
- The simplify call locks the border. How many corners are on the border? If the inside could vanish entirely, what is the fewest triangles the square could keep?
- Why does Selene lock the border when it simplifies a group of clusters?

### S0.7 What breaks if

**Goal:** reason about the double buffer without running it.

`PrepareOcclusion` keeps two buffers of words. Each frame, one is `Last` (read by the first pass) and one is `This` (written by the second), and they swap.

**Questions:**
- What breaks if `This` is not filled with 0 before the first pass? Which test fails?
- What breaks if, instead, `Last` is filled with 0 every frame?

### Answers to Part S.0

<details>
<summary>S0.1</summary>

Today every section of a copy is tested against the copy's own sphere, so all threads of one copy reach the same answer, and the order of their writes did not matter. The one change: a copy in view with no section shown, between two levels of detail, now becomes unseen instead of keeping last frame's word. The fix matters once clusters each have their own sphere (S.1). The golden image guards the word now, so a later step cannot break it unseen.
</details>

<details>
<summary>S0.2</summary>

- Section 3 sets it with the OR; sections 1 and 2 write nothing. The order does not matter: an OR of 1 gives 1 whatever came before, and nothing writes 0.
- Yes: next frame this word is `Last`, it is 1, so the first pass draws the crate.
- When the view or the scene is new and the old answers mean nothing. 1 counts everything as seen, so the first frame draws all of it in the first pass and builds a full depth pyramid. 0 would draw nothing in the first pass and send every copy through the second.
</details>

<details>
<summary>S0.3</summary>

Everything is orange: nothing is ever marked seen, so the first pass draws nothing, the depth pyramid is empty, and the second pass finds every copy in view and draws it. The frame lost occlusion culling: with an empty pyramid nothing is hidden, so meshes behind the wall draw too. It also loses the frame-to-frame reuse, as every copy waits for the second pass.
</details>

<details>
<summary>S0.4</summary>

The fill writes 4 bytes per copy, about 40 KB for the crate field, in one GPU command: a few microseconds. Measured before and after S.0, `GPU.Culling` stayed 0.012 ms and `GPU.Meshes.Occlusion` 0.026 ms on CrateField, and the GPU frame moved from 0.47 to 0.48 ms, inside the 0.01 ms two runs of the same code differ by. A change smaller than that difference cannot be told apart from noise. That is why the medians, not single frames, are compared.
</details>

<details>
<summary>S0.5</summary>

- A file with only the changed values stays short, reads clearly, and keeps a default that changes later in effect for every mesh that never set it.
- Ticking **Selene** and adding a comment both cook again: the key hashes the whole `.meta` file's bytes, with the model's bytes, the cooked layout, the image quality and the import version. Moving both files does not: the path is not in the key, and the cooked file is found by its key.
</details>

<details>
<summary>S0.6</summary>

- 16 × 16 × 2 = 512 triangles; 17 × 17 = 289 corners.
- 512 / 128 = 4 clusters. The test checks only that there are at least 4 and that they keep all 512. It also cuts the square twice and checks the clusters come out the same, as a cook must.
- 16 × 4 = 64 corners on the border; the test checks that all 64 are still used after simplifying. A polygon with 64 corners needs at least 62 triangles, so the square cannot drop below 62. Half is 256, far above that. The inside rises in a bump, so removing corners there moves the surface: that is the error the test reads, above 0 and at most 0.05.
- Neighbor groups share those edges. If one group moved a shared edge and the other did not, a crack would open between them when they draw at different levels.
</details>

<details>
<summary>S0.7</summary>

- `This` would keep the marks it had two frames ago and gain new ones: a copy, once seen, would stay seen forever. Worse, one of the two buffers starts filled with 1, so within two frames every copy counts as seen. The first pass draws everything, even behind the wall, and nothing is hidden. The golden image of S0.1 still passes, since from the edge everything is seen anyway. `SandboxGame.OcclusionHides` fails: it benchmarks OcclusionWall for a second and needs `Render.Occluded` of at least 10,000; without the fill it is 0.
- The first pass would draw nothing every frame, as in S0.3: an empty pyramid, everything drawn in the second pass, and no copy hidden.
</details>
