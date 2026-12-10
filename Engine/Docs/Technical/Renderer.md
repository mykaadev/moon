# Inside the Renderer

How a frame goes from a world to the screen: the data the renderer keeps, what it does each frame, and why it is built this way. To use it, read [Rendering](Rendering.md) and [Rendering in 3D](Rendering3D.md) first.

## A frame

The game thread builds a frame of plain data, the renderer turns it into one list of GPU commands, and the GPU draws it while the game thread already builds the next:

```text
game thread, frame N                                         GPU
--------------------                                         ---
FRenderFrames::Build(World)  camera, lights, sprites, shapes
WorldRenderer.DrawMeshes     the meshes that changed  ─┐
WorldRenderer.DrawSprites    quads into 2D batches    ─┤ the draw list
WorldRenderer.DrawDebug      lines, points, texts     ─┤ (passes, one per target)
Client.OnDrawUI              the UI                   ─┘
Renderer.EndFrame            records and submits  ───────────►  draws frame N
                                                                while the game
game thread, frame N+1 ...                                      builds N+1
```

`FRenderFrame` is a copy of what drawing needs, blended between the last two fixed steps, so the renderer never reads the world while it draws. The draw list holds a **pass** for each target drawn into (the window, or a render target such as an editor pane), in order. A pass may start a **3D scene** (`MRenderer::StartScene`); its 2D batches draw over the scene, its marks on top go last, and the UI goes over the whole window.

A 3D scene runs these steps, all recorded into the frame's one command buffer. Under each step is its zone in [Insights](Profiling.md):

```text
send changes ─► cull ─────► shadows ─────► meshes ─────► pyramid, cull again ──► meshes ─► exposure ────► bloom
Render.Upload   GPU.Culling GPU.Shadows    GPU.Meshes    GPU.Meshes.Occlusion              GPU.Exposure   GPU.Bloom
                                                         (occlusion culling only)
then, inside the target:  tonemap ─► marks that test depth ─► outline ─► 2D batches ─► marks on top
                          GPU.Tonemap                        GPU.Outline
```

`Render.Upload` is CPU time; the rest is GPU time. The scene's GPU zones up to bloom sit inside `GPU.Scene`, and every pass inside `GPU.Draw`, within `GPU.Frame`; `GPU.UI` draws the UI and `GPU.Copy` copies the frame into the window.

Each step starts and ends its drawing on any image directly (Vulkan's dynamic rendering), with no render pass objects to set up. A scene with no meshes skips everything up to bloom: it clears its depth and draws its marks over the target's own background (`Render.Scenes.Empty` counts them).

### The selection outline

A tool outlines meshes by entity number through `FRenderFrame::Outline` (the editor: the selection with everything under it, and the entity under the mouse); games leave it empty and pay nothing.

```cpp
Frame.Outline = {.Selected = {Crate.GetNumber()}, .Hovered = {}, .Color = Accent, .Scale = Density};
```

After bloom, `GPU.Outline.Mask` draws the full-detail runs of those meshes into a mask the size of the view (RGBA8), kept with the largest value: one channel says a pixel is covered, the next whether the scene's depth shows it there. Inside the target, after the marks that test depth, one full-screen pass looks a few pixels around each pixel outside the mask and draws the accent where the mask's edge is near: full strength where the mesh is seen, 35 % where something covers it, half strength and thinner for the hovered one. The line lies only outside the mask, so touching meshes share one outline. Cut-out materials outline their whole cards.

### Two frames in flight

There are two of everything a frame writes: constants, draws, visible lists, staging buffers. Frame N uses slot `N % 2`. Before recording, the CPU waits until the GPU has finished the frame that last used the slot (the `Render.WaitForGpu` zone), so the CPU records one frame while the GPU draws the one before. Anything the GPU may still read is released two frames later, not at once.

### Views and their images

Each 3D scene drawn is a **view**, named by its target and its order in that target, so the game and each editor pane are views of their own. What a view must keep lives in its own state; what it uses only while drawing is shared by every view of the same size:

| Kept by | What |
| --- | --- |
| each view | its exposure, its kept far shadow map, what the camera saw last frame and its depth pyramid, and two sets of constants and draws |
| each picture size | the scene's light (16-bit floats a channel), its depth (32-bit float, reversed: 1 near, 0 infinitely far), the bloom chain |
| the renderer | one shadow map of four tiles, two across and two down, that every view draws its cascades into |
| each instance scene | its placed meshes in GPU memory |

A size that no view drew last frame gives its images back at once, so resizing a pane makes new ones each frame of the drag. A view or an instance scene not drawn for 120 frames (two seconds at 60 frames a second) gives its memory back, and is sent whole when drawn again.

### Barriers from the last use

Every image and buffer remembers how the GPU last used it. A pass lists what it is about to do, and gets exactly the barrier between each last use and its own:

```cpp
const FGpuAccess Measured[] = {{.Image = Pass.Images->Light.Get(), .Use = EGpuUse::ShaderRead},
    {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderWrite}};
FVulkanBarriers::Use(Commands, Pass.Frame, Measured);
```

No pass needs to know the one before it, and nothing waits on more than it reads. Passes still run in the order they are recorded.

### Images by number, buffers by address

Shaders reach every texture by its number in one table of 4096, and every buffer by its GPU address, passed in a small block of constants. A pass binds nothing between draws, and a sprite batch can show any number of textures: each vertex names its own.

## 2D

Sprites, the game's own 2D drawing and debug lines become triangles in one vertex list per frame. Each vertex carries its position in pixels, its texture coordinate, its color and its texture's number, so the texture travels with the triangle:

```text
FRenderFrames::Build       sprites sorted: draw order, then height (if the scene asks), then texture
MWorldRenderer::DrawSprites   runs of one texture → two triangles a sprite     Render.Sprites, Render.SpriteBatches
MRenderer::DrawTriangles   appended to the frame's vertex and index lists
GetBatch                   same target, same viewport, indices that follow on → the same batch
GPU                        one indexed draw per batch, the texture read by number
```

A **batch** (`FDrawBatch`) is a run of indices drawn into the same part of the same target. A new texture does not start one, so `Render.SpriteBatches`, the runs of one texture, can be many while the GPU still draws the frame's sprites in one draw per pass. Sorting by texture within a draw order keeps those runs few anyway. A batch ends when the target or viewport changes, or when the view mode switches between adding layers and drawing over.

| Gives | Costs |
| --- | --- |
| thousands of sprites in one draw, whatever their textures | the whole vertex list is written by the CPU each frame; sprites never live on the GPU between frames |

- **See it:** `show draws` gives each batch one color, so sprites drawn together share it; `show complexity` adds each sprite's color, times its texture's coverage, over the last ([Inside the Views](Views.md#the-debug-pipelines)).

## Meshes on the GPU

### Mesh pages

Every loaded mesh lives in a **mesh page**, a set of three large GPU buffers shared by many meshes:

```text
mesh page 0      (room for 1,048,576 vertices and 4,194,304 indices)
  Positions   | rock     | crate        | tree LOD0     LOD1  | . . free . . |   12 bytes a vertex
  Attributes  | rock     | crate        | tree LOD0     LOD1  | . . free . . |   36 bytes: normal, tangent, sign, texture point
  Indices     | rock     | crate        | tree LOD0     LOD1  | . . free . . |   4 bytes an index
```

A mesh asks each page for room for its vertices and indices; the first page with room takes it, and a new page is made when none has. A mesh larger than a page gets a page of its own size. Because one page binds one set of buffers, every mesh in it can be drawn by **one call** (below). Depth passes, such as shadows, bind only the positions.

A mesh's materials sit side by side in one **material buffer** of 16,384 slots, shared by every page; a section of a placed mesh carries its material's slot (`Render.Materials` gives the bytes used).

### The instance scene

The renderer keeps every placed mesh of a world in an **instance scene** (`MInstanceScene`), in the records the GPU reads:

| Record | Size | One for each | Holds |
| --- | --- | --- | --- |
| primitive | 96 bytes | placed mesh | its transform (3 rows, place relative to the world's origin), bounding sphere, tint, emissive scale, id, flags, cell |
| section | 16 bytes | run of its triangles with one material, at one level of detail | its primitive, its batch, its material slot, its level |
| batch | (CPU only) | distinct run of a page, with one way of drawing | page, first index, index count, state (cut-out, two-sided, mirrored), level errors |

Every rock of one kind, wherever it is, has sections pointing at the same batch: a batch is one **indirect draw**, shared by every copy of that run. The batches are sorted by page, then state, then first index, so each page's draws lie side by side.

### Sending only what changed

```text
World ──change list──► MMeshTracker ──Set / Remove (slot)──► MInstanceScene (CPU copy)
                                                                  │  changed records, in order
                                                                  ▼
                                               staging buffer ──copy──► primitives and sections in GPU memory
```

`MWorldRenderer` follows the world's change list of transforms and meshes through `MMeshTracker`, which gives each drawn entity a slot. Only the entities whose transform, mesh, activation or parent changed, and those moving between fixed steps, are set again. The scene lists the changed records; at the start of the frame they are written into a staging buffer and copied to their places, neighbors in one copy. A new copy, or one that had to grow, is made twice the size needed and sent whole. Freed records are given out again but never closed up.

A still scene sends nothing, so its CPU cost does not grow with its meshes. A changed mesh file, a moved world origin or new editor rules (hiding entities) sends everything again.

- **See it:** `show uploaded` colors the meshes sent this frame orange and the kept ones gray; `Render.InstancesUploaded` counts them (0 for a still scene), and the `Render.Upload` zone times the copy.

### Draws written once, filled by the GPU

Each frame the CPU writes, from its own memory in one copy, a **draw record** per batch for each view: the camera, each shadow cascade drawn, and the camera's second pass. A record starts with no instances:

```text
draw record (one per batch, per view)                visible list (per view)
  IndexCount, FirstIndex, VertexOffset   the run        ┌──────── batch 0 ────────┬─── batch 1 ───┬─ ...
  InstanceCount = 0     ◄── culling adds 1 per copy     │ 812  17  3051  ...      │ 40  41  ...   │
  FirstInstance ────────────────────────────────────────┘ section numbers
  RunStart, DrawCount   ◄── culling: how many draws of the run to issue
```

The GPU then culls (below), and the draws read their counts straight from GPU memory: the CPU never reads the culling result back. In the vertex shader, the instance number finds the section in the visible list, the section its primitive, and the primitive its transform.

The mapped memory the records go into is fast for the GPU and very slow to read from the CPU, so they are built in CPU memory first and copied there whole. Reading back from it once made 27,000 meshes run at 24 frames per second instead of 123.

## Culling on the GPU

One compute dispatch culls every view: a thread for each section and view, 64 to a group. For each, in order:

1. A free section, or a primitive whose flags the view does not take (a cascade takes only shadow casters), stops.
2. A caster smaller than about [one texel of the cascade](Shadows.md#casters-under-a-texel-skipped) stops.
3. The bounding sphere is tested against the view's planes: 6 for the camera, up to 12 for a [cascade's slice](Shadows.md#casters-culled-per-cascade). Outside, it stops.
4. A mesh with [levels of detail](#levels-of-detail) keeps only its sections of the level this view allows.
5. With [occlusion culling](#occlusion-culling-in-two-passes), the camera's section passes only when it was seen.
6. The section takes the next place in its draw: one atomic add to the draw's `InstanceCount`, and its number written into the visible list.

The first copy of a draw also raises its run's `DrawCount` to reach it. A **run** is the batches of one page drawn the same way (for shadows, the page alone), at most 65,535; it is issued as one `vkCmdDrawIndexedIndirectCount` call, cut after its last draw that has a copy. A cascade that sees nothing of a page issues no draws for it.

```text
page 3's run, camera view:   draw 0 ███  draw 1 ·  draw 2 ██  draw 3 ·  draw 4 ·
                             DrawCount = 3: draws 0 to 2 issued (draw 1 with no copy), 3 and 4 never
```

| Gives | Costs |
| --- | --- |
| no CPU work per copy: the camera and every cascade in one pass | every section is tested in every view: 100,000 copies are 100,000 tests a view |
| ten thousand rocks of twenty kinds are a draw or two per view | empty draws between busy ones in a run are still issued |

- **See it:** `show culling.freeze` keeps culling where the eye is now and draws that frustum in cyan; fly out with a Free Camera to see what was kept. `show draws` colors each GPU draw, `show instances` each placed mesh. `Render.VisibleInstances` gives the camera's sections kept; with one view, `Render.Meshes` (every section of the scene) minus it is what culling and the level choice left out. The `GPU.Culling` zone times the dispatch.

Culling counts what it keeps with one atomic add for each wave of threads, not each section, into a small counter that is copied out after culling and read two frames later, so the CPU never waits. Shipping builds count nothing.

## Occlusion culling in two passes

A mesh hidden behind a wall still passes the view's planes. The camera tests it against what is in front of it, using last frame's answers to get a depth to test against:

```text
           last frame's answers: Seen[last]
                     │
cull, pass 1 ────────┴─► camera keeps only what it saw last frame ─► draw it ─► depth
                                                                                  │
depth pyramid ◄───────────────────────────────────────────────────────────────────┘
   each level halves the one below, keeping the farthest depth of each 2 × 2
     │
cull, pass 2 ─► every section in view tested against the pyramid
                  hidden:   Seen[this] = 0, not drawn
                  visible:  Seen[this] = 1, drawn now unless pass 1 drew it
                     │
draw pass 2 over pass 1;  Seen[this] becomes next frame's Seen[last]
```

A section is hidden when the box around its sphere, projected on screen, lies behind every pyramid texel it covers. The test picks the pyramid level where the box spans two texels or fewer each way and reads four texels; depth is reversed, so the box is hidden when its nearest depth is below the smallest of the four. A box that reaches behind the near plane is never hidden.

The first pass draws what was likely visible, so the pyramid hides most of what was hidden before; the second catches what came into view. Nothing is read back to the CPU. A new view or a new scene counts everything as seen, so its first frame draws all in the first pass.

The visibility word of each primitive is cleared to 0 before the first pass. The second pass sets it with an atomic OR when a section of the primitive is in view and not hidden; what is out of view stays unseen with no write. Today every section of a primitive tests the same sphere, so the sections agree and the OR draws the same as a plain write; it is there for parts with spheres of their own, which can disagree. `SandboxGame.OcclusionHides` fails when the word is never cleared.

| Gives | Costs |
| --- | --- |
| meshes behind others cost no triangles: behind a wall, 1,505 of 1,512 sections are hidden | a pyramid, a second cull and a second mesh pass every frame, about 0.03 to 0.04 ms at 1280×720 even when nothing is hidden |
| works for anything that draws depth, with no occluders to set up | a thin occluder hides nothing, as the pyramid keeps the farthest depth; a camera cut sends everything through the second pass for a frame |

Only views with perspective use it, and only the camera: shadow cascades are not occlusion culled. `r.OcclusionCulling false` turns it off; `show culling.freeze` keeps the pyramid it froze with.

- **See it:** `show occlusion` draws the meshes the first pass drew in blue and those the second pass found in orange: a still camera is all blue, and turning it shows the new side orange for one frame. `Render.Occluded` counts the sections in view that the pyramid hid, two frames late; the `GPU.Meshes.Occlusion` zone times the pyramid and the second cull.

## Levels of detail

A mesh with simpler levels (`_LOD1` to `_LOD7` nodes, [Assets](Assets.md#meshes), or [terrain](Terrain.md) chunks) keeps every level in its page, and each level's runs are sections and batches of their own. Each level carries its **error**: how far its surface strays from the full mesh at most, in centimeters, measured when the model loads (`FMeshes::EstimateLodErrors`, each level's corners against the full mesh and the full mesh's against it). Each batch also knows the next simpler level's error.

Culling lets each view allow an error at the nearest point of the sphere, and keeps the one level whose error is allowed while the next one's is not:

```text
allowed = (LodBase + LodPerDistance × distance) / mesh's largest scale
keep the section when   its level's error  ≤  allowed  <  the next level's error
```

| View | Allows |
| --- | --- |
| camera, perspective | `r.LodError` pixels (1 by default) at that distance: a 720-pixel-tall view with a 60° field of view shows about 1.6 cm a pixel at 10 m |
| camera, orthographic | `r.LodError` pixels, the same everywhere |
| cascades drawn each frame, moving casters of the kept far cascade | the camera's, so a mesh shadows itself with the shape it shows |
| still casters of the kept far cascade | one texel of that cascade, or the depth bias in texels if smaller, the same everywhere, so their level never changes as the camera moves |

So in that view a level that strays 1.6 cm takes over from the level before it at 10 m, and draws until the next level's error is allowed. `r.LodError 0` draws only full meshes, in every view.

| Gives | Costs |
| --- | --- |
| no CPU work per copy and frame; far copies draw a fraction of their triangles in every view: 5,000 meshes, a quarter of them 23,000-triangle spheres with two simpler levels, went from 11.9 to 6.9 ms a frame | levels pop, with no blend; every level's indices stay in video memory (a third more for a halving chain); each level is a section culled and skipped in every view |
| a terrain's far chunks draw at their coarse levels | a whole chunk is held to its worst error, so flat ground near the camera stays at its full level |

- **See it:** `show lod` colors each mesh by its level: red for the full mesh, then orange, yellow, green and on. Use an orthographic camera to see a terrain's whole spread. `Render.Triangles` and `Render.ShadowTriangles` give the triangles drawn, two frames late; compare them with `r.LodError 0`.

## Large worlds

A float has 24 bits of precision, so the farther a location lies from the origin, the coarser its steps: 0.06 cm at 10 km, 1 cm at 100 km, 64 cm at 10,000 km. Three things keep what is near the camera sharp anywhere.

### Reversed infinite depth

```text
depth = Near Clip / distance          1 at the near plane (10 cm by default), 0 infinitely far
                                       at 1 m 0.1, at 1 km 0.0001, at 1,000 km 0.0000001
```

The perspective has no far plane (`FMatrix44::Perspective`). Floats are densest near 0, and depth falls toward 0 with distance, so the two cancel out: every distance keeps about the same relative precision. Depth tests keep the greater depth, and depth clears to 0.

| Gives | Costs |
| --- | --- |
| precise depth from centimeters to planets, with no far plane to choose | depth tests, clears and the occlusion pyramid are the other way round from the usual: the farthest depth is the smallest |

### Drawing relative to the eye

The GPU never sees a world location whole. Each placed copy keeps its place relative to the world's origin, and the shaders take the eye away before anything else:

```text
point = (copy's place − eye) + copy's rotation and scale × mesh point
         └─ two large numbers, subtracted first ─┘   └─ small ─┘
```

The mesh's own points are added after the large numbers cancel, so a mesh's triangles keep full precision relative to each other, and the view projection only ever sees small distances. Lights and shadow cascades are placed relative to the eye too.

| Gives | Costs |
| --- | --- |
| nothing near the camera shakes, and the projection stays precise | the places themselves are single-precision floats around the origin, so far from it they snap to its coarse steps; it relies on the moving origin |

### The moving origin

Each frame, before the world updates, `MWorld::KeepOriginNearCamera` checks the view camera. Past **Origin Shift Distance** (in the **World Settings**; 0, the default, never moves it), the origin moves to the camera, rounded to whole meters, and the world is moved the other way:

```text
camera 120 km out, Origin Shift Distance 10 km
  └► origin += (120 km, 0, 0)   in double precision (World.GetOrigin)
     every top-level entity: location −= offset; every world transform computed again
     each subsystem and behavior: OnOriginShifted(offset)
     renderer: every copy sent to the GPU again, the kept far cascade drawn whole
```

Nothing moved in the universe, so no change list hears of it; each system moves its own copies when told.

| Gives | Costs |
| --- | --- |
| single-precision locations stay precise anywhere | one pass over every entity on each shift, which computes every world transform again and redraws the kept far cascade; caches holding locations must move too |

- **See it:** the step is visible only as one frame with every copy sent: `show uploaded` turns all orange for a frame, and `Render.InstancesUploaded` jumps to every copy.

## Next

[Rendering in 3D](Rendering3D.md) covers the settings: lights, exposure, shadows and views. [Inside Light and Exposure](Light.md) shows how light becomes a picture. [Inside the Shadows](Shadows.md) shows how the shadow cascades are drawn and kept. [Inside the Views](Views.md) shows how the view modes draw. [Performance](Performance.md) lists every technique with its numbers.
