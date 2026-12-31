# Performance

This page lists how `moon` makes a game fast, and what each method costs. The last section tells you how to make your own game faster.

The engine uses most methods automatically. Know them anyway: each works only when your content lets it. To measure your game first, see [Profiling](Profiling.md).

The column **See it** gives a [view](Views.md) to type in the console, a counter in Insights, or a [setting](SettingsAndConsole.md) that turns the method off.

## Drawing

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| GPU culling | The GPU skips whole groups of meshes that are out of view, then each part of a mesh. The CPU does not test objects | Does not apply to sprites | `show culling.freeze`, `show groups` |
| Occlusion culling | Skips meshes that are behind other things | An extra GPU pass. Perspective cameras only | `show occlusion`, `r.OcclusionCulling` |
| [Selene](Selene.md) clusters | Skips the parts of a mesh that are out of view, face away or are hidden, and uses fewer triangles for its far parts. For every mesh | Little gain when most of the mesh shows from close by | `show clustercull`, `show clusterlevels`, `show detailerror`, `r.DetailError` |
| Instances | One draw call draws all copies of a mesh | The copies must have the same mesh and material | `show draws`, `show instances` |
| Scene on the GPU | The CPU sends only the meshes that changed | A mesh that moves in each frame is sent in each frame | `show uploaded`, `Render.InstancesUploaded` |
| Sprite batches | One draw call draws many sprites. The CPU prepares sprites with the same texture together | Together only when they follow each other in the draw order | `show draws`, `Render.SpriteBatches` |
| Mip levels | A distant texture uses less memory bandwidth and does not flicker | One third more memory. Not for sprites | `show mips` |
| [Visibility buffer](Renderer.md#how-a-pixel-gets-its-light) | The light of a pixel is worked out once, however many meshes lie on top of each other there | An extra pass that grows with the number of pixels. Slower for thousands of tiny meshes | `GPU.Meshes.Resolve`, `r.VisibilityBuffer` |
| Light grid | A pixel tests only the lamps that reach its part of the view | Many lamps in one place are still slow. At most 4096 in a view, and 256 in one cell | `show lights.cells`, `Render.Lights.Dropped`, `Render.Lights.FullCells` |
| No debug shapes in Shipping | A Shipping frame does not ask the subsystems for debug shapes | Shipping cannot show colliders or other debug shapes | `show colliders` outside Shipping |
| [Smooth edges](AntiAliasing.md) over frames | Each pixel gets the quality of many samples for the price of one | An extra GPU pass that grows with the number of pixels. The first frames after a cut are not smooth | `show history`, `GPU.AntiAliasing`, `r.AntiAliasing` |
| Frames in flight | The CPU prepares a frame while the GPU draws the one before | The picture is one frame late | The GPU row in Insights |

## Shadows

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Shadow pages | Shadows are as sharp as the screen can show, at any distance. Only the parts in view exist | A full map makes all shadows softer | `show shadow.levels` |
| Kept shadows | The engine draws again only the pages that changed or came into view | No benefit while the sun turns quickly | `show shadow.updates`, `r.ShadowCache` |
| Shadow culling | Skips meshes and clusters that touch no page of the frame, and meshes that are too small to see | A very small object can lose its shadow | `Render.ShadowDraws` |
| Simpler shadow meshes | Shadows use fewer triangles for far meshes too | The shape of a shadow can differ from its mesh by about one point of the shadow map | `Render.ShadowTriangles` |

## World

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Compact storage | Components of one type are together in memory, so loops are fast | A pointer to a component does not stay valid | |
| Change lists | Physics, rendering and transforms examine only what changed | `EditComponent` marks a change, also when you change nothing | `show moved`, `World.TransformsChanged` |
| Step limit | A slow frame cannot cause an endless number of fixed steps | The game goes into slow motion | `p.MaxStepsPerFrame` |

## Animation

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Worker threads | The graphs and poses of many characters use many cores | A node or a condition of your own can only read the world | `Animators.Step` |
| Fewer poses far away | A character that looks small gets a new pose in every second to fourth step, with blends between them | It shows a few hundredths of a second later | `Animators.Step` |
| Fewer corners far away | The GPU moves only the corners of a character that its simpler clusters use | A character needs a cooked mesh with clusters, as every imported model has | `Render.PosedCorners` |
| No corners out of view | The GPU leaves out a character when neither the camera nor a shadow in view shows it | | `Render.PosedMeshes` |
| No poses for hidden characters | A mesh with `Visible` off costs only its graph | | `Animators.Step` |

## Loading

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Background loads | Worker threads read and decode files while the game runs | An object can appear late | The worker rows in Insights |
| Cooked models | Models load faster, and their pictures use less memory | Run `asset.cook` again after you change a model | `Assets.CookedHits`, `-assets.ReadCooked=false` |
| Shared assets | Each asset loads one time, for all entities that use it | It stays in memory while the game uses it | `show textures` |

## Physics

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Worker threads | A step with many awake bodies and contacts uses many cores. A small step runs on one, because waiting for the others takes longer | Your code cannot run at that time | `Physics3D.AwakeBodies`, `Physics3D.AwakeContacts` |
| Sleep | Bodies at rest cost almost nothing | A touch wakes a body | `Physics2D.AwakeBodies`, `Physics3D.AwakeBodies` |
| Shared shapes | All copies of a mesh use one collision shape | | `show colliders` |
| Fixed steps | Physics can run less often than the picture. The engine blends between steps | A high step rate costs more in each frame | `p.FixedStepRate` |
| Made on first use | A world makes the 2D physics only when a 2D body or collider is added | An edit world with a 2D collider also makes it, so the collider can draw. It does not step there | `show colliders` |

## Terrain

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Chunks | Each piece of terrain has its own culling and detail | More pieces to draw | `show clusterlevels`, `Terrain.Chunks` |
| Worker threads | Terrain changes do not stop the game | A change appears a little later | The worker rows in Insights |
| Kept chunks | Only the chunks that changed build again | The border of a chunk keeps its corners at every distance | `Terrain.Chunks` |

## Memory

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Compressed textures | Less GPU memory | Only for the pictures in cooked models | `Render.TextureMemory` |
| Release at scene load | Textures, meshes and materials that the new scene does not need leave the memory once it has loaded | An asset that is needed again loads again. To keep one, hold the pointer that `LoadTexture` or `LoadMesh` gives | `show textures` |

## Tools

| Method | Benefit | Cost or limit | See it |
| --- | --- | --- | --- |
| Widget records on request | Widgets record their box, state and code line only while the UI inspector is open. Shipping leaves the inspector out | While the inspector is closed, each widget still makes one small check. In Shipping the check and the code lines compile to nothing | `ui.inspect` |
| Settings structs | Code reads a setting as a plain struct member, with no lookup by name | Every file that includes `MSettingRegistry.h` also compiles the reflection templates | **Edit > Settings** |

## Make your game faster

Do these in order, and measure after each change.

### 1. Find which side is slow

The CPU and the GPU work at the same time, and the slower one sets the frame rate. If `Render.WaitForGpu` is wide in Insights, the GPU is slow. If not, the CPU is slow.

### 2. If the CPU is slow

- Do less in `OnUpdate`. Do not look for a target in each frame: look two times each second, or use an event. A behavior that has no `OnUpdate` costs nothing in a frame.
- Find other entities and subsystems one time, in `OnSetup` or `OnStart`, and keep them.
- Read a component with `GetComponent`. Use `EditComponent` only when you write a new value.
- For thousands of equal things, do not give each one a behavior. Write one subsystem that uses `World.Each`.
- Disable behaviors that have nothing to do.
- Use simple collision shapes, such as boxes. Let bodies sleep: do not set their velocity in each step.
- Move heavy calculations to a [job](Jobs.md).

### 3. If the GPU is slow

- Type `show complexity`. Where many transparent things overlap, use fewer.
- Type `show clusterlevels`. A far mesh that stays red has parts that cannot get simpler, such as many small materials. See [Selene](Selene.md#limits).
- Turn off `bCastShadows` on small objects, and decrease `Shadows.Distance` or `Shadows.Sharpness`. See [Shadows](Shadows.md).
- Type `show lights.cells`. Where it is orange or red, use fewer lamps, or shorter ranges.
- If `GPU.AntiAliasing` is wide on a slow computer, turn off `r.AntiAliasing`. See [Smooth Edges](AntiAliasing.md).
- Use cut-out materials only where necessary. They also make shadows slower.

### 4. If there are too many draw calls

- Use the same few meshes and materials many times.

### 5. If the game stops for a moment

- Use the `Request` functions, which load in the background, and not the `Load` functions. See [Assets](Assets.md).
- Load what a level needs before the player can see it.
- Run `asset.cook` in the editor.
- Create many entities over some frames, and not all in one.

## Source

| Type | Responsibility |
| --- | --- |
| `MWorldRenderer` | Draws a scene |
| `MMeshTracker` | Finds the meshes that changed |
| `MAssetLoader` | Loads models on worker threads |
| `MJobSystem` | Runs work on worker threads |

Drawing is in `Engine/Source/Engine/Rendering`. Each other area is in the module with its name.
