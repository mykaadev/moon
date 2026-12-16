# Inside the Renderer

The renderer of `moon` uses Vulkan 1.3. This page is for you if you want to change it.
It follows one frame from the world to the screen, then shows how to add a pass of your own.

To only use the renderer, read [3D Rendering](Rendering3D.md).

## Concepts

| Term | Meaning |
|---|---|
| Pass | One step of the GPU work of a frame, such as the shadows or the bloom |
| Target | The image that the final picture goes into |
| Primitive | One placed mesh, as the GPU sees it: its transform, bounds, tint, and flags |
| Section | The triangles of a primitive that use one material |
| Cascade | One of the shadow maps of the sun |
| Barrier | Tells the GPU to finish one use of an image or a buffer before the next use |

## A frame

```text
World              entities and components
  |
FRenderFrame       camera, lights, sprites, shapes
  |
FDrawList          what to draw, in order
  |
3D passes          culling, shadows, meshes, exposure, bloom
  |
Target             tonemap, sprites, debug shapes
  |
UI
  |
Window
```

1. `FRenderFrames` copies what the frame needs out of the world. For meshes, `MMeshTracker` finds only the changes.
2. `MWorldRenderer` and `MRenderer` turn the copy into a list of draws. This step does not call Vulkan.
3. `MVulkanFrames` records the list into a command buffer and sends it to the GPU.

The CPU can prepare one frame while the GPU draws the one before it.

## The 3D passes

`MVulkanScene::RecordLit` runs these passes in order. The zone is the name that you see in [Profiling](Profiling.md).

| Pass | Zone | Result |
|---|---|---|
| Upload | | The meshes that changed go to the GPU |
| Sky tables | `GPU.SkyTables`, `GPU.SkyLight` | The sky around the camera, and its light. Only with a [Sky](Sky.md) |
| Culling | `GPU.Culling` | The list of meshes to draw |
| Shadows | `GPU.Shadows` | The shadow maps |
| Meshes | `GPU.Meshes` | The light of each pixel, and the depth |
| Sky | `GPU.Sky`, `GPU.Stars` | The sky, where no mesh is, and the stars over it |
| Fog | `GPU.Fog`, `GPU.LightShafts` | Haze, fog and beams of sunlight over the picture. See [Fog and haze](Fog.md) |
| Exposure | `GPU.Exposure` | The brightness of the picture |
| Bloom | `GPU.Bloom` | The glow |
| Tonemap | `GPU.Tonemap` | The final colors, in the target |

The grid of the editor, sprites, debug shapes, and the UI draw into the target after the tonemap. The grid is one triangle over the picture. Its shader, `Grid.slang`, works out where each pixel sees the ground and which lines are there, so nothing is made on the CPU. `GridPattern.slang` draws the lines. The mesh shader uses it too, for materials with a grid. The zone is `GPU.Grid`.

The light image stores colors as 16-bit floats, so it can hold very bright and very dark light. In the depth image, 1 is near and 0 is infinitely far. This gives good precision at long distances.

## How a mesh reaches the GPU

1. A worker thread reads the glTF file.
2. `MVulkanAssetStore` copies the vertices and indices into large shared buffers. It puts the materials into one buffer, and the textures into one array.
3. When an entity with a mesh appears or moves, `MMeshTracker` finds it in the change list of the world.
4. `MInstanceScene` keeps a primitive for each placed mesh. It copies only the changed ones to the GPU.

A `.material` file takes the place of a mesh's own materials. `MRenderAssets` keeps it as an `MMaterial`, one entry in the buffer of the materials. A changed file gets a new entry, because the GPU may still read the old one for the frame it draws.

Because all meshes share the same buffers, the GPU can draw many of them with one command. A mesh that does not move costs no upload.

## How culling works

The CPU does not decide which meshes to draw. The `Cull` compute shader does it for each section:

1. It compares the bounding sphere with the view of the camera and of each cascade.
2. It chooses the simplest level of detail with an error below `r.LodError` pixels.
3. It writes a draw command.

Occlusion culling then skips the meshes that are behind other meshes. It works in perspective views:

1. The GPU draws the meshes that were visible in the last frame.
2. It makes a depth pyramid: a chain of smaller depth images, which each keep the farthest depth.
3. It tests all other meshes against the pyramid, and draws the ones that are visible.

## Shaders

The shaders are Slang files in `Engine/Source/Engine/Rendering/Shaders`. The build compiles them and puts them into the program.

While a Development build runs, you can change a shader and save it. The engine compiles it again and shows the result. If there is an error, the log shows it, and the old shader stays.

Some files have no entry point, because other shaders import them:

| File | Contains |
|---|---|
| `Common.slang` | Helper functions |
| `Instance.slang` | The layout of primitives, sections, and materials |
| `Lighting.slang` | Light and shadows |
| `Atmosphere.slang` | The air of the sky |
| `DebugViews.slang` | The colors of the view modes |

A struct that C++ sends to a shader exists in both languages. A `static_assert` with `FShaderLayout::Matches` stops the build if the two differ. If you change such a struct, build again.

## Add a pass

This example adds a pass named `Outline`. It draws one triangle that covers the picture, reads the depth, and blends dark lines over the light where the depth changes.

1. Write `Shaders/Outline.slang`. Start from `Bloom.slang`, which also covers the picture.
2. Add `Outline` to the `engine_shaders` list in the `CMakeLists.txt` of the module.
3. Add the constants of the shader to `Vulkan/VulkanShaderTypes.h`, with the same fields.
4. Add `Outline` to the `EScenePipeline` enum.
5. In `MVulkanScenePipelines.cpp`, include the two files that the build makes: `Shaders/Outline.spv.h` and `Shaders/Outline.layout.h`.
6. In the same file, check the constants:

   ```cpp
   static_assert(FShaderLayout::Matches<FOutlineConstants>(OutlineLayout, "FOutlineConstants"));
   ```

7. In `CreateAll`, add `FOutlineConstants` to the `FitPushConstants` check, and describe the pipeline:

   ```cpp
   Set(EScenePipeline::Outline, {.Shader = "Outline", .Spirv = OutlineSpirv, .Vertex = "VertexMain",
       .Fragment = "FragmentMain", .Color = Light, .Blend = EBlend::Over, .Label = "Outline"});
   ```

8. Write a function that records the pass:

   ```cpp
   void FVulkanOutline::Record(FVulkanScenePass& Pass, const FOutlineConstants& Constants)
   {
       const VkCommandBuffer Commands = Pass.Commands;
       FVulkanImage& Light = *Pass.Images->Light;
       Pass.Frames->BeginZone(Commands, "GPU.Outline");
       const FGpuAccess Used[] = {{.Image = Pass.Images->Depth.Get(), .Use = EGpuUse::ShaderRead},
           {.Image = &Light, .Use = EGpuUse::ColorTarget}};
       FVulkanBarriers::Use(Commands, Pass.Frame, Used);
       FVulkanPipelines::BeginRendering(
           Commands, {{0, 0}, Light.Extent}, Light.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
       FVulkanSceneDraws::SetSceneViewport(Pass);
       Pass.Pipelines->Bind(Commands, EScenePipeline::Outline);
       Pass.Pipelines->PushConstants(Commands, &Constants, sizeof(Constants));
       vkCmdDraw(Commands, 3, 1, 0, 0);
       vkCmdEndRendering(Commands);
       Pass.Frames->EndZone(Commands);
   }
   ```

9. In `MVulkanScene::RecordLit`, call your function after the meshes and before the exposure.

Call `FVulkanBarriers::Use` before you access an image or a buffer. You say how the pass uses it, and the engine makes the barrier.

The constants have a limit of 128 bytes. Put larger data in a buffer.

If the pass needs an image of its own:

- Put it in `FVulkanSceneImages` if its content is for one frame.
- Put it in `FVulkanViewState` if the next frame needs it.

## Add a view mode

A mode that draws with an output the shaders already have is one registration in a module's `Register`:

```cpp
FRenderViews::AddMode(Registries,
    {.Name = "terrain.lod", .Label = "Terrain Detail", .Output = ESceneViewMode::Lod, .Ramp = LodColors});
```

`AddMode` also registers the mode's debug category, with its legend. A frame reads the mode from `MRenderViews` when `FRenderFrames::Build` makes it. A new shader output needs more:

1. Add a value to `ESceneViewMode`.
2. Add the color to `DebugViews.slang`.
3. Choose its pipeline in `FVulkanMeshPass::GetPipeline`.
4. Choose its tonemapping in `FVulkanPostProcess::GetTonemapMode`.
5. Register a mode that draws with it.

The mode then appears in the **Show** menu and in the `show` command. [View Modes](Views.md) lists them all.

## Debug

- Give each pass a zone. You then see how long it takes in [Profiling](Profiling.md).
- Give each pipeline a `Label`. GPU debuggers show it.
- Set `r.OcclusionCulling` or `r.ShadowCache` to false to find out if one of them causes a problem.

## Source

| Type | Responsibility |
|---|---|
| `FRenderFrames` | Copies a frame out of the world |
| `MWorldRenderer` | Turns a frame into draws |
| `MMeshTracker` | Finds the meshes that changed |
| `MInstanceScene` | Keeps the primitives and sections |
| `MRenderer` | The public class for drawing |
| `MVulkanFrames` | Records and sends the GPU commands |
| `MVulkanScene` | Runs the 3D passes |
| `FVulkanCulling`, `FVulkanShadows`, `FVulkanMeshPass`, `FVulkanSky`, `FVulkanFog`, `FVulkanPostProcess` | The passes |
| `MVulkanScenePipelines` | The shaders and pipelines of the 3D passes |
| `MVulkanAssetStore` | Meshes, materials, and textures on the GPU |
| `FVulkanBarriers` | The barriers |
| `MShaderReloader` | Compiles a shader again after you save it |

The module is in `Engine/Source/Engine/Rendering`.
