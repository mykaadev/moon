# Inside the Views

How the views work: what a view is, how a mode changes the picture, the colors of every mode, and why it is built this way. To use them, read [Views](Rendering3D.md#views) in Rendering in 3D first; for the frame around them, [Inside the Renderer](Renderer.md).

```text
show complexity          a mode: the picture is replaced
show colliders           an overlay: shapes drawn over it
show lit                 back to the lit scene
```

## The data

Every view is an `FDebugCategory`, kept by `MDebugDraw`, a subsystem the application adds to its session outside Shipping builds, so the game and every editor world see the same list.

| Field | What |
| --- | --- |
| `Name` | what `show` and the setting `debug.Show` use: `complexity`, `colliders` |
| `Label`, `Group` | the menu's name and section: **Complexity** under **View Mode**, **Static Colliders** under **Physics** |
| `Color` | what an overlay's shapes are drawn in |
| `bMode` | a mode: one at a time, never saved |
| `Legend` | the colors the view draws and what each means, shown in the corner while it is on |

There are two kinds:

| | Overlay | Mode |
| --- | --- | --- |
| does | draws shapes over the picture | replaces the picture |
| how many on | any number | exactly one; the first added, `lit`, is on until another is chosen |
| saved | in `debug.Show` | never: every run starts Lit |
| who adds one | any module or game, with `AddCategory` | the renderer, from its table of modes |
| costs while off | nothing: a shape in a category that is off is never kept | nothing: the lit pipeline never changes |

An overlay's shapes go through `MDebugDraw` (`Line3D`, `Box`, `Text`...) and are drawn after the scene, always in Lit. A few of the renderer's overlays draw from its own data instead: the frame records that the overlay is on and the renderer draws it (light ranges, mesh parts, cascade volumes, frozen culling), or the UI draws it (the brightness probe, resident textures).

## A frame in a mode

```text
MDebugDraw::GetMode()            "complexity"
FRenderViews::FindMode           ESceneViewMode::Complexity          an unknown name gives Lit
FRenderFrames::Build             Frame.Scene.ViewMode
GetBackground                    black in Complexity, the usual clear color otherwise
MRenderer::SetViewMode           the game's 2D drawing and sprites in the mode too
                                 (back to Lit for the overlays, so they draw as usual)
MVulkanScene::Record
  FVulkanMeshPass::WriteConstants  ViewMode, and the mode's ramp: up to 8 colors
  FVulkanMeshPass::GetPipeline     lit, debug, wire or complexity               GPU.Meshes
  exposure                         only in Lit, Lighting and Exposure           GPU.Exposure
  bloom                            only in Lit                                  GPU.Bloom
  FVulkanPostProcess::GetTonemapMode  lit, false color, raw or display          GPU.Tonemap
SViewOverlay::DrawLegend         the mode's legend in the corner
```

The mode is a number in the scene constants, the same in C++ (`ESceneViewMode`) and in `DebugViews.slang`, which a test checks. The shaders read the ramp's colors from the constants, so a mode's colors live in one place, its row in `FRenderViews`, which also builds its legend.

## The debug pipelines

Every mode but Lit and Exposure draws meshes through the mesh shader's second entry point, `FragmentDebug`. It runs the same surface code as the lit one (so cut-outs stay cut out) and then, instead of lighting, gathers what the views need into one `FDebugPixel` and hands it to `DebugColor`, a single switch over the mode:

```text
FDebugPixel   BaseColor, Shade, Draw, Instance, MipLevel, Cascade, Region,
              bMoved, Lod, bUploaded, bMovingCaster, bSecondPass
```

| Pipeline | Modes | Differs in |
| --- | --- | --- |
| lit (and cut-out lit) | Lit, Exposure False Color | the usual meshes |
| "Meshes in a view mode" | Unlit, Lighting, Draws, Instances, Mips, Cascades, Shadow Regions, Moved, Lod, Uploaded, Occlusion | the debug entry point |
| "Meshes' edges" | Wireframe | triangles filled as lines by the GPU |
| "Meshes' layers" | Complexity | added together, no depth test |
| "Sprites' layers" | Complexity, for sprites and 2D drawing | each sprite's color added, times its texture's coverage |

Culling, occlusion, levels of detail and the draw records are the same in every mode, so a view shows what the lit scene would draw. Most modes shade their flat color by how much the surface faces the eye, from 0.35 edge on to 1 head on, so shapes stay readable; the legend shows the head-on color.

| Gives | Costs |
| --- | --- |
| views cost nothing while off: the lit shader has no mode branch, so Outpost's benchmark frame stayed within noise (5.90 and 6.18 ms before, 6.00 ms twice after) | four more pipelines built at start; a new mode is an enum value, a shader number and a case, not a plugin |

Wireframe draws the meshes again with the GPU's line fill, tested only against each other's lines, with no filled depth first:

| Gives | Costs |
| --- | --- |
| no CPU walk over the triangles: 3,000 Sandbox editor frames took 1.84 s against 1.78 s Lit (the old CPU lines took 2.24 s) | line width and look vary between GPUs; the device must offer non-solid fill; back edges show through |

## How the tonemapper shows each mode

The meshes write the light image as usual; the tonemapper then shows it one of four ways:

| Way | Modes | What it does |
| --- | --- | --- |
| lit | Lit, Lighting | bloom (Lit only), times the exposure, AgX or PBR Neutral |
| false color | Exposure | each pixel's stops from middle gray, one color a stop, at this frame's exposure |
| raw | Unlit, Wireframe | linear colors as they are, only encoded for the display |
| display | every mode with a ramp | the colors as written, already in display space, clipped to 1 |

Ramps are written in **display space**, the same 8-bit values the legend draws, so a swatch and a pixel match exactly: no tone curve bends them. Complexity relies on it, as layers add up in display values. Pixels where no mesh drew (alpha below one half) stay see-through, so the 2D drawing and the clear color show.

The exposure step runs only in the ways that read it (lit and false color); the others keep the last exposure, so going back to Lit does not flash. The brightness probe reads the scene's light only in Lit, Lighting and Exposure and says so in the others; the editor sends no point or spot lights in modes without light.

## Every mode

| `show` | Menu | Colors (display space) |
| --- | --- | --- |
| `lit` | Lit | the lit scene |
| `unlit` | Unlit | each surface's base color, no light |
| `wireframe` | Wireframe | the edges in one slate gray |
| `lighting` | Lighting | the light alone, on fully rough middle-gray surfaces that give off nothing |
| `complexity` | Complexity | each layer adds `#401405`: 1 dark red, 4 red, 8 orange, 16 yellow, 64 and more white |
| `exposure` | Exposure False Color | one color a stop from −5 to +5, middle gray green; darker is `#1E0B2E`, brighter white |
| `draws` | Draws | a hashed color per GPU draw, each channel at least a quarter bright |
| `instances` | Instances | a hashed color per placed mesh, by its lasting number |
| `mips` | Mip Levels | 0 red `#E04848`, orange, yellow, green, teal, blue, violet, 7+ purple `#B04FB0`; gray, no texture |
| `cascades` | Shadow Cascades | 1 red `#DE3A2E`, 2 green, 3 blue, 4 yellow; gray past the shadows |
| `shadow.regions` | Shadow Regions Redrawn | gray none, blue every frame, green kept, red redrawn, yellow `#E8B321` moving caster |
| `moved` | Moved | moved this step red `#F2332A`; still in a gray that follows the base color's brightness |
| `lod` | Levels of Detail | the mip colors: Full red, then each simpler level |
| `uploaded` | Instances Uploaded | sent this frame orange `#F29E4C`; kept in gray |
| `occlusion` | Occlusion | seen last frame blue `#4C8DF2`; found by the second test orange |

Sprites and 2D drawing follow the mode in Draws (a color per batch) and Complexity (their layers added); in the mesh-only modes they draw as usual.

## The renderer's overlays

| `show` | Menu (group) | Drawn by |
| --- | --- | --- |
| `probe` | Brightness Probe (Light) | a GPU read of the light under the mouse, back a frame or two later: nits, EV and stops from middle gray |
| `lights` | Light Ranges (Light) | three circles of each point light's ball; each spot light's cone rims and four lines to its outer rim |
| `culling.freeze` | Frozen Culling (Rendering) | the frozen frustum in cyan, out to 100 m |
| `shadow.volumes` | Cascade Volumes (Rendering) | each cascade's caster slice, from the cascades culling uses |
| `parts` | Mesh Parts (Meshes) | a box per part: a color each, red when its mesh lacks it, orange when no entity draws it |
| `textures` | Resident Textures (Rendering) | a list of the textures in GPU memory, largest first |

**Frozen culling** keeps the view-projection and the eye (in universe coordinates, so a moved origin does not shift it) of the first frozen frame. Later frames cull with those planes, moved by how far the eye went, while drawing from the new eye. Each viewport keeps its own, and another world shown in its place freezes anew. Leaving the overlay drops it.

## Adding a view

An overlay: add a category, draw to it. A mode: an `ESceneViewMode` value, the same number and a case in `DebugViews.slang`, and a row in `FRenderViews` with its ramp and labels; the compiler names the switches that miss it ([example](Rendering3D.md#adding-a-view)). Modes from modules outside the renderer, and a mode per editor pane, are planned.

## Next

[Rendering in 3D](Rendering3D.md#views) lists the views by what they show. [Performance](Performance.md#seeing-them) names the view of each technique.
