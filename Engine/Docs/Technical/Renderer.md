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
| Shadow page | A small square of the shadow map of the sun. Only the pages in view exist. See [Shadows](Shadows.md#how-it-works) |
| Barrier | Tells the GPU to finish one use of an image or a buffer before the next use |
| Light grid | Cells over the view, which each name the point and spot lights that reach them |

## A frame

```text
World              entities and components
  |
FRenderFrame       camera, lights, sprites, shapes
  |
FDrawList          what to draw, in order
  |
3D passes          culling, shadows, meshes, exposure, bloom, post processes
  |
Target             tonemap, sprites, debug shapes
  |
UI
  |
Window
```

1. `LRenderFramesLibrary` copies what the frame needs out of the world. For meshes, `MMeshTracker` finds only the changes.
2. `MWorldRenderer` and `MRenderer` turn the copy into a list of draws. This step does not call Vulkan.
3. `MVulkanFrames` records the list into a command buffer and sends it to the GPU.

The CPU can prepare one frame while the GPU draws the one before it.

## What the graphics card must have

The engine has two lists of features, in `MVulkanDeviceStartup.cpp`:

- **Base**: what each program needs. 2D scenes, tiles, 2D lights, fog and water, and the UI draw with it.
- **Scene**: what 3D scenes need besides, such as geometry shaders and 64-bit numbers.

A graphics card without the scene features still runs the engine and draws 2D. A 3D scene stays empty there, and the log says why. If the computer has more than one graphics card, the engine prefers one that draws 3D.

The pipelines follow the same split. `MVulkanFramePipelines` holds those that need only the base, and the engine makes them when it starts. `MVulkanScenePipelines` holds the 3D ones, and the engine makes them when the first 3D view draws. So a 2D game never waits for them.

To try a game with the base alone, start it with `-GpuBase`. A `static_assert` in each of the two files stops the build when a shader asks for more than its list gives.

## The 3D passes

`MVulkanScene::RecordLit` runs these passes in order. The zone is the name that you see in [Profiling](Profiling.md).

| Pass | Zone | Result |
|---|---|---|
| Upload | | The meshes that changed go to the GPU |
| Sky tables | `GPU.SkyTables`, `GPU.SkyLight` | The sky around the camera, and its light. Only with a [Sky](Sky.md) |
| Clouds' shadow | `GPU.CloudShadow` | How much light the clouds let through. Only made again after a change |
| Shadow pages | `GPU.Shadows.Pages` | Which pages of the shadow map must be drawn: those that changed or came into view |
| Culling | `GPU.Culling` | The list of meshes to draw, for the camera and for those pages |
| Shadows | `GPU.Shadows` | The pages of the shadow map |
| Meshes | `GPU.Meshes` | Which triangle each pixel shows, and the depth |
| Light | `GPU.Meshes.Resolve` | The light of each pixel, and how far the meshes that moved did so |
| Sky | `GPU.Sky`, `GPU.Stars` | The sky, where no mesh is, and the stars over it |
| Shadow marks | `GPU.Shadows.Mark` | The shadow pages that the picture needs, for the next frame |
| Water | `GPU.CopyBehind`, `GPU.GlassBehindWater`, `GPU.Water` | A copy of the picture and its depth, with the glass that lies behind the water, then the water over it. Only when the view sees water or glass |
| Clouds | `GPU.Clouds` | The clouds, in an image of half the size. See [Clouds](Clouds.md) |
| Fog | `GPU.Fog`, `GPU.LightShafts` | Haze, fog, beams of sunlight and the clouds over the picture. See [Fog and haze](Fog.md) |
| Glass | `GPU.Glass` | The glass that the view sees, over the picture, from far to near |
| Smooth edges | `GPU.AntiAliasing` | The frame, blended into the ones before. See [Smooth Edges](AntiAliasing.md) |
| Particles | `GPU.Particles` | The particles of effects, over the smoothed frame. See [Effects](Effects.md) |
| Exposure | `GPU.Exposure` | The brightness of the picture |
| Bloom | `GPU.Bloom` | The glow |
| Post processes | `GPU.PostProcess` | The tonemapped picture in an image, then changed by each pass that modules add. A pass can also read the depth. Only when the view runs some |
| Tonemap | `GPU.Tonemap` | The final colors, in the target. With post processes, the last picture they made |

The grid and the outlines of the editor, sprites, debug shapes, and the UI draw into the target after the tonemap. The grid is one triangle over the picture. Its shader, `Grid.slang`, works out where each pixel sees the ground and which lines are there, so nothing is made on the CPU. `GridPattern.slang` draws the lines. The mesh shader uses it too, for materials with a grid. The zone is `GPU.Grid`.

The light image stores colors as 16-bit floats, so it can hold very bright and very dark light. In the depth image, 1 is near and 0 is infinitely far. This gives good precision at long distances.

## How a mesh reaches the GPU

1. A worker thread reads the glTF file.
2. `MVulkanAssetStore` copies the vertices and indices into large shared buffers. It puts the materials into one buffer, and the textures into one array.
3. When an entity with a mesh appears or moves, `MMeshTracker` finds it in the change list of the world.
4. `MInstanceScene` keeps a primitive for each placed mesh. It copies only the changed ones to the GPU.

A `.material` file takes the place of a mesh's own materials. `SRenderAssetsSubsystem` keeps it as an `AMaterialAsset`, one entry in the buffer of the materials. A changed file gets a new entry, because the GPU may still read the old one for the frame it draws. A new material draws without its images until they are there.

Because all meshes share the same buffers, the GPU can draw many of them with one command. A mesh that does not move costs no upload.

## How culling works

The CPU does not decide which meshes to draw. The GPU does it, and starts with whole groups.

`MSceneGroups` keeps the sections in **groups** of up to 64 that stand close together and have about the same size. A group knows the sphere around all of its sections. The `GroupCull` compute shader tests these spheres first. When no part of a group can show, the GPU does not look at its sections at all, so a large world costs little where the camera does not look.

- The CPU updates a group only when something in it is added, changed or removed.
- A mesh that moved goes to a group with other meshes that move. So it does not make a group of still meshes larger.
- A group has room for the farthest that the wind can move its plants, so a gust changes no group.

`show groups` gives each group a color of its own. See [View Modes](Views.md#scene-groups).

The `Cull` compute shader then tests each section of the groups that are left:

1. It compares the bounding sphere with the view of the camera, and with the shadow pages that are drawn in this frame.
2. It finds the clusters of the section that the view may need, or writes a draw command when it has only one.

Many copies often show the same triangles, such as far plants. The threads of the shader that find this share one draw command with many copies. The shadow pages do the same.

Occlusion culling then skips the meshes that are behind other meshes. It works in perspective views:

1. The GPU draws the meshes that were visible in the last frame.
2. It makes a depth pyramid: a chain of smaller depth images, which each keep the farthest depth.
3. It tests the groups against the pyramid, then all other meshes of the groups that are left, and draws the ones that are visible.

[Selene](Selene.md) culls each mesh in small parts, its clusters, with the same tests. Two more compute shaders do this after `Cull`: `BlockCull` tests blocks of 64 clusters, and `ClusterCull` the clusters of the blocks that are left. It draws the simplest clusters that stray less than `r.DetailError` pixels from the full mesh.

## How a pixel gets its light

Meshes are drawn in two steps:

1. `Visibility.slang` draws the triangles into the **visibility buffer**. Each pixel keeps only two numbers: which section it shows, and which triangle of it.
2. One pass over the picture reads those numbers. For each pixel it finds the three corners of the triangle, then the texture coordinates, the material and the light.

So the light of a pixel is worked out once, however many meshes were drawn on top of each other there. `MeshSurface.slang` holds the material and the light, and does not know how a pixel was found.

`r.VisibilityBuffer` turns it off. The engine then works out the light while it draws each triangle, also where a nearer one covers it later. Wireframe, Complexity and Overdraw always draw that way, because they show the drawing itself.

The second pass costs time for each pixel of the picture. It wins that time back where many meshes cover each other, or where triangles are smaller than a pixel, because less light is worked out twice. With few meshes on top of each other, or with thousands of tiny meshes, the frame can take a little longer. So compare both ways in a scene of your own. `GPU.Meshes.Resolve` is the time of this pass.

### Materials made from nodes

Each [material graph](Rendering3D.md#make-a-material-from-nodes) has a shader of its own. `MMaterialWriter` writes it as Slang code, and `MMaterialShaders` compiles it while the engine runs. The numbers and images of a graph are not in the code but beside the material in its buffer. So a change of a number needs no new shader, and materials that differ only in numbers share one.

The pixels that show such materials get their light in compute shaders, before the pass over the picture:

1. `GraphSort.slang` sorts the pixels by the shader of their material.
2. Each shader runs once for each of its own pixels, and keeps the light in a buffer.
3. The pass over the picture copies that light, and works out all other pixels as always.

So a graph costs only what its own pixels cost, however many graphs a scene has. A view without them skips all of this. `GPU.Meshes.SortGraphs` and `GPU.Meshes.Graphs` are the times of the two steps, which are a part of `GPU.Meshes.Resolve`.

A graph with holes also has a shader for the first pass and one for the shadows. They run only what leads to **Opacity**. A graph of glass has one that lights it as it is drawn, in the pass for glass. Only meshes with such a graph switch shaders between them; all others are drawn together as before.

Holes that depend on the time or on the eye change without a move of the mesh. The engine finds them by their nodes, and draws their shadows again in each frame, as for a mesh that moves.

A game for players has no shader compiler. `asset.cook` makes the shader of each graph in advance, and `LMaterialCookLibrary` names its file by a hash of the code and of `GraphVersion.slang`. So a game never runs a shader that was made for another version of the engine. A material whose shader is missing shows its simple values.

## How point and spot lights work

A pixel does not test every lamp of the scene. It reads only the lamps near it, from a light grid:

1. `LLightCullingLibrary` keeps the lights that reach the view, nearest first. A view draws at most 4096.
2. `LLightGridsLibrary` divides the view into cells: 16 columns, 9 rows and 24 slices in depth. The slices go from the nearest light to the farthest. With perspective each slice is deeper than the one before it, so near and far cells look about the same size. Without perspective all slices are equally deep.
3. Each cell gets a list of the lights that reach it. A spot light counts only in the cells near its cone.
4. `LVulkanLightGridLibrary` sends the lights, the cells and the lists to the GPU. The buffers grow when they must.
5. The shader finds the cell of its pixel, and adds the lights of that cell.

This happens on the CPU, once for each view and each frame, in the zone `Render.LightGrid`. Each view has its own grid, so the views of the editor do not share cells.

| Limit | Value | Past it |
|---|---|---|
| Lights in a view | 4096 | The farthest are not drawn. `Render.Lights.Dropped` counts them |
| Lights in a cell | 256 | The cell keeps the nearest to the camera, so a block of the picture can be too dark. `Render.Lights.FullCells` counts these cells, and `show lights.cells` shows them in white |

The grid does not know meshes. A shader that has the constants of the scene can read it at any point in the view, for example to light fog:

```slang
import LightGrid;

const uint2 Found = FindLights(Scene.LightGrid, Position);
for (uint Index = 0; Index < Found.y; ++Index)
{
    const FLight Light = GetLight(Scene.LightGrid, Found, Index);
}
```

`Position` is relative to the eye. A cell also names lights that only come close, so test the range of each light.

## Shaders

The shaders are Slang files in `Engine/Source/Engine/Rendering/Shaders`. The build compiles them and puts them into the program.

While a Development build runs, you can change a shader and save it. The engine compiles it again and shows the result. If there is an error, the log shows it, and the old shader stays.

Some files have no entry point, because other shaders import them:

| File | Contains |
|---|---|
| `Common.slang` | Helper functions |
| `Instance.slang` | The layout of primitives, sections, and materials |
| `DetailRules.slang` | The [detail rule](DetailRules.md) of a primitive |
| `Lighting.slang` | Light and shadows |
| `LightGrid.slang` | The point and spot lights that reach a point |
| `Atmosphere.slang` | The air of the sky |
| `DebugViews.slang` | The colors of the view modes |
| `ShownSurface.slang` | What a pixel of the visibility buffer shows |
| `MaterialGraph.slang`, `GraphHoles.slang`, `GraphGlass.slang` | What the shaders of material graphs use |
| `MeshPoint.slang`, `HolePoint.slang` | What the points of a triangle send to its pixels |
| `GraphVersion.slang` | The shaders of an empty graph, whose code tells this version of those shaders from others |
| `PostProcess.slang` | What a module's post process reads: `FPostProcessInput`, `FPostProcessConstants`, `ReadPicture` and `ReadPixel`, and the functions that [read the scene's depth](#read-the-scenes-depth). It imports `Common` for you |

The build checks that each compiled shader keeps the rules of SPIR-V, the format that the driver reads. The graphics driver turns the shaders into pipelines, which takes seconds the first time. The engine keeps the result in a file for each program, so the next start only reads it. The files are in the folder `PipelineCache` of the engine's user folder, on Windows `%APPDATA%/Engine`. You can delete them at any time: the next start makes them again.

A module's own shaders can import these files too. The build looks for them in the engine's `Shaders` folder.

A struct that C++ sends to a shader exists in both languages. A `static_assert` with `LShaderLayoutLibrary::Matches` stops the build if the two differ. If you change such a struct, build again. A program that runs does not take a shader whose structs changed after it was built. The log names the struct, and the old shader stays.

## Add a pass

This example adds a pass named `Contours`. It draws one triangle that covers the picture, reads the depth, and blends dark lines over the light where the depth changes.

1. Write `Shaders/Contours.slang`. Start from `Bloom.slang`, which also covers the picture. Name its functions `VertexMain` and `FragmentMain`.
2. Build. The build finds the new shader.
3. Add the constants of the shader to `Vulkan/VulkanShaderTypes.h`, with the same fields.
4. Add `Contours` to the `EScenePipeline` enum.
5. In `MVulkanScenePipelines.cpp`, include the two files that the build makes: `Shaders/Contours.spv.h` and `Shaders/Contours.layout.h`.
6. In the same file, add `ContoursSpirv` to the `static_assert` with `AsksOnly`, and check the constants:

   ```cpp
   static_assert(LShaderLayoutLibrary::Matches<FContoursConstants>(ContoursLayout, "FContoursConstants"));
   ```

7. In `DescribeAll`, describe the pipeline:

   ```cpp
   const FShaderCode Contours = FShaderCode("Contours", ContoursSpirv);
   AddFullScreen(EScenePipeline::Contours, "Contours", Contours, LightFormat).Blend = EBlend::Over;
   ```

8. Write a function that records the pass:

   ```cpp
   void LVulkanContoursLibrary::Record(FVulkanScenePass& Pass, const FContoursConstants& Constants)
   {
       const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Contours");
       FVulkanImage& Light = *Pass.Images->Light;
       const FGpuAccess Used[] = {
           FGpuAccess(*Pass.Images->Depth, EGpuUse::ShaderRead), FGpuAccess(Light, EGpuUse::ColorTarget)};
       LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Used);
       LVulkanSceneDrawsLibrary::DrawOver(Pass, Light, EScenePipeline::Contours, Constants, true);
   }
   ```

9. In `MVulkanScene::RecordLit`, call your function after the meshes and before `LVulkanAntiAliasingLibrary::Record`. After that, the picture is in another image.

Call `LVulkanBarriersLibrary::Use` before you access an image or a buffer. You say how the pass uses it, and the engine makes the barrier.

The constants have a limit of 128 bytes, and `PushConstants` checks it when you build. Put larger data in a buffer.

If the pass needs an image of its own, make it with `MVulkanDevice::MakeTarget`:

- Put it in `FVulkanSceneImages` if its content is for one frame.
- Put it in `FVulkanViewState` if the next frame needs it.

## Add a post process from a module

A post process changes the finished picture, for example to grade its colors or to give a game a pixel look. A module adds one without changing the engine. It runs after the tonemap, on display colors, and every pass reads the picture that the pass before it made.

This example adds `Posterize`, which keeps fewer shades of each color.

1. Put the shader in your module's `Shaders` folder, as `Shaders/Posterize.slang`. Two modules cannot have shaders with the same name: the build stops and names both.

   ```slang
   // Fewer shades of each color
   import PostProcess;

   struct FPosterize
   {
       float Shades;
   };

   [[vk::push_constant]]
   ConstantBuffer<FPostProcessConstants<FPosterize>> Constants;

   [shader("vertex")]
   FScreenOutput VertexMain(uint Vertex : SV_VertexID)
   {
       return ScreenTriangle(Vertex);
   }

   // The colors come premultiplied by their opacity, and go out the same way
   [shader("fragment")]
   float4 FragmentMain(FScreenOutput Input) : SV_Target
   {
       const float4 Picture = ReadPicture(Constants.Input, Input.TextureCoordinate);
       const float Steps = max(Constants.Own.Shades - 1.0, 1.0);
       return float4(round(Picture.rgb * Steps) / Steps, Picture.a);
   }
   ```

2. Build. The build makes `Shaders/Posterize.spv.h` and `Shaders/Posterize.layout.h`.
3. Write the same struct in C++, and check that the two match:

   ```cpp
   #include "Rendering/Libraries/LShaderLayoutLibrary.h"
   #include "Shaders/Posterize.layout.h"
   #include "Shaders/Posterize.spv.h"

   struct FPosterize final
   {
       float Shades = 8.0f;
   };
   static_assert(LShaderLayoutLibrary::Matches<FPosterize>(PosterizeLayout, "FPosterize"));
   ```

4. Register the pass in your module's `Register`. `Gather` runs once a frame for the view's camera. It says if the pass runs and fills what the shader reads. Keep the settings on a component of your own on the camera, so the editor shows them:

   ```cpp
   #include "Rendering/Registries/MPostProcessRegistry.h"
   #include "World/Objects/MWorld.h"

   FPostProcessDesc Posterize;
   Posterize.Name = "game.posterize";
   Posterize.Label = "Posterize";
   Posterize.Shader = "Posterize";
   Posterize.Spirv = PosterizeSpirv;
   Posterize.Gather = [](MWorld&, FEntity Camera, FPostProcessParameters& Out)
   {
       const CPosterizeComponent* const Look = Camera.FindComponent<CPosterizeComponent>();
       if (Look == nullptr || Look->Shades < 2)
       {
           return false;
       }
       FPosterize Parameters;
       Parameters.Shades = static_cast<float>(Look->Shades);
       Out.Set(Parameters);
       return true;
   };
   Registries.GetRegistry<MPostProcessRegistry>().Register(MoveTemp(Posterize));
   ```

The renderer makes the pipelines of every registered pass when it starts. A shader that does not compile into a pipeline stops the start, with the pass's name in the error.

- `FPostProcessInput` holds the picture's texture, its size in pixels, and the frame's number, for patterns that change every frame.
- The colors are in the target's 8-bit format, premultiplied by opacity. Opacity is 0 where the scene has nothing, so the background behind the scene still shows. Write colors back the same way.
- Your struct may have up to 96 bytes. `FPostProcessParameters::Set` checks it when you build.
- `Order` sets which pass runs first: lower first. Passes with the same order run in the order their modules registered them.
- Post processes run in the lit view of the game, also when the editor plays it. They do not run in a view mode, because a view mode shows the scene's own values, and they do not run in the editor's edit view, which has no game camera.
- In a [2D scene](Rendering.md#make-the-scene-a-2d-scene) they change the background, the sprites and the particles, with the light on them. Debug shapes and the interface stay as they are. A 2D scene has no depth, so `HasScene` is false there, also for a pass that asks for it.

### Read the scene's depth

A post process can find out how far away each pixel is, and where it is in the world. Use it for banks of fog, outlines, blur by distance, or a ring that runs over the ground. Set `bReadsDepth` when you register the pass:

```cpp
Scan.bReadsDepth = true;
```

A pass that does not set it costs nothing extra, and the functions below tell it that there is no scene.

| Function in `PostProcess.slang` | Result |
|---|---|
| `HasScene(Input)` | True when the pass registered with `bReadsDepth` and the scene is not a 2D scene |
| `ShowsNothing(Input, Coordinate)` | True where the scene has nothing: only the sky or the background |
| `ReadDistance(Input, Coordinate)` | How far in front of the camera it is, straight ahead, in centimeters. A wall that faces the camera has the same distance all over |
| `ReadPositionFromEye(Input, Coordinate)` | Where it is, seen from the camera, along the world's axes. Its `length` is the real distance to the camera |
| `ReadWorldPosition(Input, Coordinate)` | Where it is in the world |
| `ReadDepth(Input, Coordinate)` | What the depth image holds: 1 near, toward 0 far away, and 0 where the scene has nothing |

`Coordinate` goes from 0 to 1 across and down, as for `ReadPicture`. This shader draws a ring that grows over the ground from the point `Center`:

```slang
struct FScan
{
    float3 Center;
    float Radius;
};

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    float4 Picture = ReadPicture(Constants.Input, Input.TextureCoordinate);
    if (ShowsNothing(Constants.Input, Input.TextureCoordinate))
    {
        return Picture;
    }
    const float3 Place = ReadWorldPosition(Constants.Input, Input.TextureCoordinate);
    const float Away = abs(distance(Place, Constants.Own.Center) - Constants.Own.Radius);
    Picture.rgb += float3(0.0, 0.6, 0.5) * saturate(1.0 - Away / 50.0) * Picture.a;
    return Picture;
}
```

- The functions work the same with and without perspective, and with a `Coordinate` between two pixels. They give the point that the nearest pixel of the depth image shows, so it always lies on a surface.
- Where the scene has nothing, `ReadDistance` gives `NothingDistance`, 10,000 km, and `ReadPositionFromEye` gives a point that far away along the pixel's ray.
- Far from the world's origin, world positions are rounded: to about a millimeter at 10 km. If you can, send the shader places relative to the camera and use `ReadPositionFromEye`, which stays exact. Without perspective, depth itself is exact to about a millimeter.
- [Smooth edges](AntiAliasing.md) draw each frame a part of a pixel aside. The functions correct for this, so positions stay on their surface. But the point that a pixel shows still moves by up to half a pixel from frame to frame, and post processes run after the smoothing. Give the edges of an effect a width of more than a pixel, or they can flicker.
- Clouds, fog, sprites and the grid are not in the depth image. A pixel of a cloud has the depth of what is behind it.

What a post process cannot do:

- Read the scene's light. It reads only the picture and the depth.
- Reload while the program runs. A module's shader changes when you build again; only the engine's own shaders reload when you save them.

## Add a view mode

A mode that draws with a debug color the shaders already have is one registration in a module's `Register`:

```cpp
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FRenderViewDesc.h"

FRenderViewDesc Terrain("terrain.detail", "Terrain Detail", EViewColor::ClusterLevels);
Terrain.Look.bClusters = true;
Terrain.Look.Ramp = DetailColors;
LRenderViewsLibrary::AddMode(Registries, MoveTemp(Terrain));
```

`AddMode` also registers the mode's debug category, with its legend. A frame reads the mode from `MRenderViewRegistry` when `LRenderFramesLibrary::Build` makes it.

The `FViewLook` of a mode says how it draws, and the passes of the renderer read only that:

| Field | What it chooses |
|---|---|
| `Surfaces` | `Lit` draws the materials in the scene's light, `Colors` one debug color for each pixel, `Edges` the lines of the triangles. `Layers` and `Overdraw` add a color for each surface |
| `Color` | The debug color of each pixel |
| `Tonemap` | How the light becomes the picture: `Lit` with exposure, `FalseColor` by stops, `Raw` linear colors as they are, `Display` colors that are ready |
| `Smoothing` | A view of the smoothing of edges in place of the picture |
| `bClusters`, `bCulledClusters` | That the color needs the cluster of each pixel, or that the culled clusters are drawn too |
| `Ramp` | Up to 8 colors for the shader |

A look made from an `EViewColor` has the `Surfaces` and the `Tonemap` for it. A new debug color needs more:

1. Add a value to `EViewColor`.
2. Add a constant with the same number and the color to `DebugViews.slang`.
3. If it shows something that no other color does, find it out in `MakeDebugPixel` of `MeshSurface.slang`.
4. Register a mode that draws with it.

The mode then appears in the **Show** menu and in the `show` command. [View Modes](Views.md) lists them all.

## Debug

- Give each pass a zone. You then see how long it takes in [Profiling](Profiling.md).
- Give each pipeline a label that says what it draws. GPU debuggers show it.
- Set `r.OcclusionCulling` or `r.ShadowCache` to false to find out if one of them causes a problem.

## Source

| Type | Responsibility |
|---|---|
| `LRenderFramesLibrary` | Copies a frame out of the world |
| `MWorldRenderer` | Turns a frame into draws |
| `MMeshTracker` | Finds the meshes that changed |
| `MInstanceScene` | Keeps the primitives and sections |
| `MSceneGroups` | Keeps what stands close together in groups. It knows only numbers and spheres, so it can group anything that is placed |
| `MDetailRulesRegistry`, `LDetailRulesLibrary` | How much detail each [kind of thing](DetailRules.md) needs |
| `MRenderer` | The public class for drawing |
| `MVulkanFrames` | Records and sends the GPU commands |
| `MVulkanScene` | Runs the 3D passes |
| `LVulkanSceneGroupsLibrary`, `LVulkanDetailRulesLibrary`, `LVulkanCullingLibrary`, `LVulkanShadowsLibrary`, `LVulkanMeshPassLibrary`, `LVulkanSkyLibrary`, `LVulkanCloudsLibrary`, `LVulkanFogLibrary`, `LVulkanSeeThroughLibrary`, `LVulkanAntiAliasingLibrary`, `LVulkanPostProcessLibrary` | The passes. `LVulkanSeeThroughLibrary` draws water and glass |
| `MVulkanFramePipelines` | The shaders and pipelines of 2D scenes, and of the post processes that modules add |
| `MVulkanScenePipelines` | The shaders and pipelines of the 3D passes |
| `MVulkanPipelines` | What both do: make pipelines, bind them, and make them again when a shader changes |
| `MVulkanPipelineBatch` | Pipelines that threads of their own make while the frames go on |
| `MPostProcessRegistry`, `FPostProcessDesc` | The post processes that modules register |
| `MVulkanPipelineCache` | The pipelines that the driver built before, in a file |
| `MVulkanAssetStore` | Meshes, materials, and textures on the GPU |
| `LLightCullingLibrary`, `LLightGridsLibrary` | The point and spot lights of a view, and the cells that they reach |
| `LVulkanBarriersLibrary` | The barriers |
| `MShaderReloader` | Compiles a shader again after you save it |
| `MMaterialWriter`, `MMaterialShaders`, `LVulkanGraphsLibrary` | Write the shaders of material graphs, compile them, and draw with them |

The module is in `Engine/Source/Engine/Rendering`.
