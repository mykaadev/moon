# Rendering in 3D

A scene becomes 3D when it has meshes. The engine draws them lit by a sun and the sky, in physical units, as a camera with an exposure sees them, then turns the light into display colors. Sprites and the UI draw over the 3D part, as before.

## Meshes

A mesh is a glTF 2.0 model (`.gltf` with its files, or `.glb`) in the content folder. Give an entity a **Static Mesh** component that names it:

```cpp
FStaticMeshComponent& Rock = Entity.Add<FStaticMeshComponent>();
Rock.Mesh = RockId;          // a Mesh asset
Rock.Tint = FColor::White(); // multiplies its base color
```

A model with moving pieces named `PART_…` draws its body on that entity; another entity with the same mesh and **Part** set draws one piece wherever that entity is, such as a dish turning on its mast ([Parts](Assets.md#parts)).

The mesh loads on a worker the first time it is seen and draws once it is ready. Every mesh of the model's default scene comes in as one, placed as its nodes place it, turned into the engine's axes (glTF's front, +Z, becomes +X) and from meters into centimeters. A changed file loads again while the game runs.

Materials keep their glTF look, described under [Materials](#materials). Normals stay true under uneven scale: a sphere scaled to an egg is lit as an egg. Images draw with all their smaller sizes and 16× anisotropic filtering. Far away, a mesh draws its simpler [levels of detail](Renderer.md#levels-of-detail). Code that loads a mesh itself uses `Application.GetRenderAssets().LoadMesh(Id)`; the mesh's triangles, nodes, sockets and collision shapes are in [Assets](Assets.md#meshes).

A mesh's **Selene** import setting, in the Asset Viewer, marks a dense, still, opaque mesh for clusters with levels of detail picked per cluster. Today it is saved and nothing reads it yet ([Inside Selene](Selene.md)).

## Materials

A material is glTF's metal-and-roughness material, each image multiplying its factor:

| Image | What it gives |
| --- | --- |
| Base color | color, read as sRGB |
| Normal | the surface's tilt, from red and green; **Normal Scale** sets how far it tilts |
| Metal-roughness | roughness from green, metalness from blue |
| Occlusion | how much light from all around reaches each point, from red; **Occlusion Strength** blends it in |
| Emissive | the light given off, read as sRGB, times the emission and the instance's **Emissive Scale** |

Occlusion only darkens the light from the sky and ground; the sun has its own shadows. A normal image keeps only its red and green, so a two-channel compressed image will read the same. A material that leaves an image out simply skips that read.

A material with cells, such as a crate whose labels are numbered, splits its images into columns and rows (`"extras": {"Cells": [4, 2]}`, see [Assets](Assets.md#meshes)). The model's texture coordinates cover the first cell, at the top left; each placed mesh shows the cell its Static Mesh's **Cell** picks, counted across, then down:

```cpp
Crate.Edit<FStaticMeshComponent>().Cell = 7;  // the last of 4 x 2 labels
```

Cells share one image with no gap between them, so at a distance, where smaller mip sizes are read, a cell's edges pick up some of its neighbors' colors; the first column also takes some from the last. Leave a few pixels of plain margin around each cell's picture.

A one-sided material hides its back faces; a two-sided one lights them with the normal turned around. glTF's `doubleSided` picks which, and meshes made in code are two-sided. A mesh placed with a negative scale is mirrored and still shows the same faces, and its normal images tilt the mirrored way.

A **layered** material blends up to four surfaces (`FMaterialLayer`), each a color, normal and ORM (occlusion, roughness, metalness) image asset repeated `Tiling` times across the texture coordinates, weighed by the red, green, blue and alpha of a `LayerWeights` image. Its factors multiply the blend, and a `ColorMap` image tints it across the whole mesh. Meshes made in code, such as [terrain](Terrain.md#layers) chunks, use it; each layer takes the material slot after its material's. Every layer is read at every pixel. A mesh without tangents tilts its layers' normal maps along the direction the texture coordinates run across each pixel.

A material with an alpha cutoff (glTF's `MASK`) is a cut-out: pixels whose base color alpha is below the cutoff are not drawn, as for a fence or leaves. Cut-outs draw after the opaque meshes with their own shader, so opaque pixels keep the GPU's early depth test. Their shadows have the same holes: shadow maps draw them with a shader that reads the base color's alpha on the instance's cell, while every other caster reads positions alone. A glTF `BLEND` material imports as a cut-out at 0.5, so it casts holed shadows too. Insights counts them as `Render.MaskedDraws`, and their shadow draw calls as `Render.MaskedShadowDraws`.

## Many meshes

Every placed mesh is drawn instanced: all the entities that show the same mesh, or the same part of it, are one instance list, whatever their transforms and tints. Meshes are stored together in large GPU pages, and each page draws all its meshes in one call. A page keeps each vertex's position apart from the rest of it (normal, tangent and texture point), so shadows read only positions. The GPU drops each instance whose bounds are outside the camera's view before drawing it, so ten thousand rocks of twenty kinds cost a draw or two, and only those in view are drawn. Nothing needs setting up for this.

The placed meshes stay in GPU memory from frame to frame. A frame sends only the meshes whose transform, mesh component, activation or parent changed, and those moving between steps, so a still scene of ten thousand crates sends nothing and its CPU cost does not grow with the crates. Watch it with `show uploaded` and the `Render.InstancesUploaded` counter. A tool's preview is a small world of its own, drawn into the same scene: `WorldRenderer.DrawMeshes(World, Frame, &Preview)` keeps its meshes in slots beside the world's.

Places in GPU memory are stored relative to the world's origin, and the shaders take the eye away before they add the turned mesh, so precision stays good near the eye. Moving the world's origin sends every mesh again.

### Levels of detail

A model with `Rock_LOD1` and `Rock_LOD2` nodes draws them as it shrinks on screen. Each level's error is measured once when the model loads: the farthest any of its corners lies from the full mesh's surface, or any full corner from its surface, taken for the body and for each part (`PART_Dish_LOD1` against `PART_Dish`), whichever is largest. A part missing from a level counts as off by its whole size, since it vanishes there. The GPU then keeps, for each placed mesh, the simplest level whose error stays within `r.LodError` pixels (1) at the nearest point of its bounds:

```
error  level 1: 0.4 cm   level 2: 3 cm   level 3: 12 cm        r.LodError 1
near     a pixel covers 0.5 cm  ─▶ level 1
far      a pixel covers 15 cm   ─▶ level 3
```

The shadow maps drawn each frame use the camera's levels, so a mesh shadows itself at the level it shows. `r.LodError 0` draws every mesh at its full level, to compare; `show lod` colors each mesh by the level it draws.

How the pages, the kept meshes, culling, occlusion and levels of detail work inside is on [Inside the Renderer](Renderer.md).

### Light in physical units

| Component | Its light | Typical values |
| --- | --- | --- |
| **Directional Light** | lux, along the entity's forward axis | sun at noon 100000, overcast 10000, full moon 0.3 |
| **Sky Light** | nits, from the sky above; its **Ground Color** sends light back from below | clear day 5000, dusk 50, starlight 0.001 |
| **Point Light** | candela, all around; **Range** in cm | candle 1, 60 W bulb 70, street lamp 2000 |
| **Spot Light** | candela, along the entity's forward axis inside its cones | flashlight 500, stage spot 20000 |

A glTF emission strength of 1 gives off 683 nits. A Static Mesh's **Emissive Scale** multiplies what its glowing materials give off, for one placed copy: a floodlight lens gives off hundreds of thousands of nits, far more than sunlit white paint (about 28000 nits under a low sun), so a lamp that must read as a light in daylight gets a scale of 10 to 20. The scale leaves the lamps inside the mesh at their own candela; a scale of 0 turns them off.

## Sky light

A scene has one **Sky Light**. It lights every surface from all around: its **Luminance** and **Color** from the sky above, and from below the ground, which sends back its **Ground Color**'s share of the sun's and the sky's light. A surface facing up sees the sky, one facing down the ground, a wall half of each:

| Facing | Light it receives, in nits |
| --- | --- |
| up | sky |
| down | ground = ground color × (sun lux × sin(sun's height) / π + sky) |
| sideways | (sky + ground) / 2 |

On the Moon the sky is black, so shadows on the ground are nearly black, while walls and the undersides of things are lit by the sunlit regolith: a 128000 lux sun 10° up over 12% regolith gives the ground about 850 nits. Smooth surfaces reflect the sky above the horizon and the ground below it; rough ones blur the two.

The ground color is one value for the whole scene, and nothing shadows the sky light: a room lit only by it is as bright inside as out. A second active sky light is ignored with a warning. The editor's **Unlit** view lights everything with an even 1.2 nits from both halves. [The sky light](Light.md#the-sky-light) in Inside Light and Exposure shows how a pixel reads it.

## Point and spot lights

A **Point Light** shines all around; a **Spot Light** along the entity's forward axis, fully inside its **Inner Cone Angle** and fading out to its **Outer Cone Angle**, both measured from the axis. Their **Intensity** is in candela: a surface 1 m from a 100 cd bulb, facing it, gets 100 lux, and a quarter of that at 2 m.

| Range | Where the light ends |
| --- | --- |
| 0 | where it falls to 1 lux: √cd meters, 10 m for 100 cd |
| set | at that many cm; it fades out over the last part, as (1 − (d/r)⁴)² |

A shorter range costs less: each view keeps the 32 lights nearest the eye whose reach it sees, and every lit pixel walks that list. A light beyond the 32 is dropped, and Insights counts `Render.Lights.Visible` and `Render.Lights.Dropped`. Point and spot lights cast no shadows yet. [Point and spot lights](Light.md#point-and-spot-lights) in Inside Light and Exposure shows how they are picked and faded.

Lamps can come with a mesh: a glTF point or spot light in the file is placed with the mesh at its own candela; an **Emissive Scale** of 0 turns it off ([Assets](Assets.md)). `show lights` (**Light Ranges** in the viewport's **Show** menu) draws each light's reach: a ball for a point light, the cones of a spot light out to its range.

## Exposure and tonemapping

The camera's **Exposure** settings (`Camera.Exposure`, an `FExposureSettings`) turn scene light into a picture, as a real camera does. **Automatic** follows the scene's brightness at the **Adaptation Speed**, putting its average at middle gray (18%), between the **Minimum** and **Maximum Exposure Value**; without it the camera keeps the **Exposure Value** (EV at ISO 100: 15 for a sunny day, 7 for a lit room, -2 for moonlight). **Compensation** makes either brighter or darker by whole stops.

The **Tonemapper** turns light into display colors: **AgX** fades bright colors to white as film does; **PBR Neutral** keeps colors true up to the highlights, for products and materials. Output is SDR. [Exposure](Light.md#exposure) and [Tonemapping](Light.md#tonemapping) in Inside Light and Exposure show how the GPU measures and applies them.

A camera with **Projection** `Perspective` sees meshes in perspective from its location along its forward axis, with its **Field Of View** and **Near Clip**; `Orthographic` keeps its **View Size**.

## Large worlds

Floats keep a location to the millimeter only within about 10 km of the origin; at 100 km a step is 1 cm. Two things keep far places sharp ([how they work](Renderer.md#large-worlds)):

- Drawing is relative to the camera: the GPU only sees small distances, so what is near the camera never shakes, wherever it is.
- The world's origin can move. Set **Origin Shift Distance** in the **World Settings** (in centimeters): when the view camera goes farther than that, the origin moves to it, every entity moves the other way, and nothing changes on screen.

`World.GetOrigin()` gives where the origin is, in double precision (`FDoubleVector`); `ToUniverse` and `FromUniverse` turn locations into lasting ones and back. A subsystem or behavior that keeps locations of its own moves them in `OnOriginShifted`; 2D physics does this already.

## Shadows

The sun casts shadows when its **Directional Light** has **Cast Shadows** on. Its **Shadows** settings (`Light.Shadows`, an `FShadowSettings`) say how. They are cascaded shadow maps: the view from the camera out to the **Distance** is cut into up to four cascades (**Cascade Count**), each with its own map, so near shadows stay sharp and far ones still show. **Cascade Distribution** picks where the cuts fall: 0 cuts even lengths, 1 keeps each cascade a fixed factor longer than the last, which puts more detail near the camera.

| Setting | Use it for |
| --- | --- |
| **Distance** | about 20000 (200 m) for a street, 150000 (1.5 km) for a valley |
| **Resolution** | texels across each cascade's map; 2048 by default |
| **Depth Bias** | in texels, and up to five times more on faces turned away from the sun; more removes stripes on lit faces ("acne"), too much lifts shadows off their casters |
| **Normal Bias** | in texels; more removes acne on slanted faces |

A mesh with **Cast Shadows** off on its **Static Mesh** still receives shadows but casts none. Shadows fade out over the last tenth of the distance, and each cascade blends into the next near its edge, so no seam shows. The cascades stay still as the camera moves and turns, so shadow edges do not shimmer. Only the brightest sun casts shadows and lights the scene; a scene with a second active Directional Light logs a warning once.

A mesh narrower than about one texel of a cascade casts nothing into it, so a pebble shadows the ground near the camera but not a kilometer away.

Each cascade drawn every frame takes only the casters that can shade its slice of the view, so a tree behind the camera with the sun ahead casts into none.

### The far cascade is kept

With perspective and two or more cascades, the farthest cascade is kept from frame to frame and drawn again only under the still meshes that came, went or changed. Meshes moving lately are drawn over it every frame, so a rover driving through a still forest costs the forest nothing. While it is kept, the sun's direction is rounded to a tenth of a degree; a sun that turns in steps more often than once a second is not kept.

`show shadow.regions` shows which parts were drawn again, and `r.ShadowCache false` draws every cascade every frame, to compare. How the cascades, the kept cascade and its regions work inside is on [Inside the Shadows](Shadows.md).

## Bloom

Bright light spreads into its surroundings, as it does in a real lens. The camera's **Bloom Intensity** is the share of light that spreads (0.04 by default, 0 for none). Light is only moved, never added, so an ordinary lit scene shows no glow: only light many stops brighter than its surroundings does, such as a lamp's bulb or the sun on polished metal. Bloom follows the exposure, so it looks the same at noon and at night ([how it works](Light.md#bloom)).

## Lines, points and icons in 3D

Tools draw marks into a 3D scene through the renderer, after the scene is started:

```cpp
Renderer.DrawLine3D(From, To, FColor::Red(), 2.0f);                       // 2 pixels wide, hidden behind surfaces
Renderer.DrawPoint3D(Target, FColor::Green(), 8.0f, EDepthTest::OnTop);   // an 8-pixel square, always seen
Renderer.DrawBillboard(LampIcon, LampLocation, 50.0f);                    // 50 cm across, facing the camera
Renderer.DrawPoint3D(LampIcon, LampLocation, 24.0f);                      // the icon 24 pixels across at any distance
```

`EDepthTest::Tested`, the default, hides a mark behind the scene's surfaces; `EDepthTest::OnTop` shows it through them, for handles that must stay reachable. Lines and points keep their size in pixels at any distance; billboards are sized in centimeters, so they shrink with distance. Marks are drawn in display colors. Tested marks go over the lit scene and under the sprites; marks on top go last, over the sprites too, still under the UI. `Render.Shapes` in Insights counts the marks of a frame.

A camera with perspective shows a 3D scene even before it has meshes, so marks work in an empty scene. A scene with no meshes has nothing to light: it skips shadows, light, exposure and bloom, keeps the target's own background, and only draws its marks. Its exposure holds still until meshes come back; in Insights, its `GPU.Meshes` and `GPU.Exposure` scopes are absent.

## Testing light

Three debug views check light. The false color is a [view mode](#views), in the viewport's **Show** menu under **View Mode**; the probe and the light ranges are under **Light**. The console's `show` switches them all:

- `show exposure` draws each surface in false color by its stops from middle gray, with a legend. Green is middle gray; blues are darker, yellows, oranges and reds brighter, white is clipped.
- `show lights` draws the reach of each point and spot light.
- `show probe` reads the light under the mouse: its luminance in nits, its EV, and its stops from middle gray at the current exposure. Code reads the same with `Renderer.RequestLightProbe(Pixel)` and, a frame or two later, `Renderer.GetLightProbe()`; the reading's `Request` is the number the request returned, so an older reading is never taken for it.
- `exposure auto` makes the view camera's exposure automatic, and `exposure 15` fixes it at an exposure value, to compare the two. It is a cheat, not in Shipping builds.

To walk up to what you measure, give a camera a **Free Camera**. While it runs it flies the camera from the game's input: the game's `.input` file declares a `FreeCamera` context with the actions `FreeCameraMove` (Axis2D), `FreeCameraLift` (Axis1D), `FreeCameraLook` (Axis2D) and `FreeCameraFast`. Only the viewed camera flies, and without input it is left exactly where it is ([Input](Input.md#a-free-camera)). Outpost's photo mode is a Free Camera switched on and off.

The Sandbox project's **LightReference** scene is a reference to test with: an 18% gray, a 90% white and a 4% black card, metal and plastic spheres from smooth to rough, a 1 m crate, a lamp, a polished metal panel turned to throw the sun at the camera, and pillars far out on four kilometers of ground, under a 100000 lux sun and a 5000 nit sky over ground of the terrain's color. Its camera is fixed at EV 15, a sunny day, and has a Free Camera, flown with the controls in the project's `Sandbox.input`. The **SkyLight** scene beside it checks the sky light: 90% white cards facing up, down and to the side, read by probes, and smooth and rough spheres reflecting the horizon. The **MaterialProbes** scene checks materials with probes: a white wedge squashed to half its height reads the same as one turned to the same slope; cards take their roughness, metalness and occlusion from an image; two copies of one card show cells 0 and 7. The **NormalMap** scene lights a flat card tilted 45° by its normal image beside a wedge's 45° slope, under a sun 10° up: both read the same, and a mirrored copy of the card tilts away from the sun. The **Fence** scene checks cut-outs and faces: a fence's slats read as a plain card and its gaps show the background, a one-sided card facing away vanishes, a two-sided one shows its back, and a mirrored copy of the row reads the same. The **CutoutShadow** scene stands the same fence on a white floor under a sun 45° up: the slats cast stripes of shadow and the gaps let the sun through. The **CellSwitchShadow** scene checks the kept shadow cascade: its cut-out card shows a solid cell, then, 1.5 seconds in, a cell of slats (its `CellSwitch` behavior), and the kept far cascade must redraw the card's region for the sun to reach the floor through the gaps. The **MaterialSample** scene shows every material image at once: four crates of one mesh, told apart only by the cell each picks, with planks from the normal image, darker grooves from the occlusion image, a metal rim, a glowing strip and a cut-out grille. Its mesh also holds a glTF spot light, which throws a pool of light on the ground before each crate. The **LocalLights** scene checks point and spot lights with probes, with no sun and no sky: 100 cd lamps 1 m and 2 m over 90% white cards, a lamp whose range ends above its card, spots pointing down and sideways, a spot coming in at 60° that gives half the light it gives from above, and a card halfway through a spot's fade. Its **LocalLightsReach** test draws the same scene with `show lights`: the reach lines are tested against depth, and a ring drawn over a card fails the test.

A **golden-image test** draws a scene offscreen and compares the frame with a stored picture. Put `<Test>.toml` and `<Test>.png` in a project's `Tests/Golden/` folder:

```toml
[Golden]
Scene = "c3a98a85-05ef-441d-b6d8-78f356d4b452"
Frames = 20                # the frame captured, once every asset has loaded
Width = 640
Height = 360
Exec = "show exposure"     # console commands at the start
NeedsConsole = false       # true when the scene runs console commands itself
Arguments = "-Play"        # the game's own command-line options for the test
Tolerance = 6              # how far a channel may be off, out of 255
MaxDifferentPercent = 0.5  # the share of pixels that may be off
Probes = [{Pixel = [320, 180], Nits = 915.7}]   # pixels whose light is checked, in nits
ProbeTolerance = 2.0       # how far a probe may be off, in percent
```

`Build.sh --test` runs each one. A test holds the game's clock while the assets its scene asked for in the first frame load, then steps the game and the drawing by one fixed step every frame, as a benchmark does; `Frames` counts from when they have loaded, so frame 150 is always 2.5 seconds in. The saved frame waits again for any assets it asked for, with the clock held, so it shows the same moment on every run; either wait that lasts past a minute fails the test. Tests read the models' sources, never their cooked files. A failure writes `<Test>.actual.png` and `<Test>.difference.png`, with the differing pixels in red, into the build's `Golden` folder; to accept a new look, copy the actual picture over the stored one. Use a fixed exposure in these scenes, so the result does not depend on how fast the exposure adapts. A test with `Exec`, or with `NeedsConsole = true` because its scene runs console commands itself (a view tour), runs in Debug and Development builds only, as Shipping builds have no console; so does a test with `Arguments`, which the build adds to the test's command line (pass them yourself when you run one by hand). Probes are read one by one after the picture, each a frame or two after it is asked for, and the run fails if one is off; they check light against a number worked out by hand, where a picture only checks that nothing changed.

## Views

A view is a debug category. An overlay draws shapes over the picture, and any number can be on. A mode replaces the picture: choosing one leaves the last, `show lit` goes back, and one mode is on for the whole program, game and editor alike. Modes are never saved, so every run starts Lit. The console's `show` lists both; the editor's **Show** menu has a **View Mode** section and a group per overlay, and a mode with colors shows its legend in the corner. [Inside the Views](Views.md) shows how a mode replaces the picture and lists every mode's colors.

The renderer's modes besides Lit, Unlit, Wireframe, Lighting, Complexity and Exposure show what it does:

- `show draws`: each GPU draw in a color of its own. Meshes on the same mesh pages share one draw, and sprites too.
- `show instances`: each placed mesh in a color of its own, picked by its entity, so it keeps its color while others come and go.
- `show mips`: the mip level the sampler reads, anisotropic filtering included, red for full size through purple for the eighth and smaller; gray has no texture.
- `show cascades`: the shadow cascade each pixel's shadow reads, edge margins included, red for the nearest; gray is past the shadows.
- `show shadow.regions`: the kept far cascade's regions, green where kept and red where drawn again this frame; blue cascades draw every frame; casters moving lately, drawn over the kept map, are yellow.
- `show moved`: the meshes that moved in the last step in red, the others in gray.
- `show lod`: the level of detail each mesh draws, red for the full mesh, then orange, yellow, green and on for each simpler level.
- `show uploaded`: the meshes sent to the GPU this frame in orange, the meshes kept there in gray. A still scene is all gray.
- `show occlusion`: the meshes drawn because the camera saw them last frame in blue, those the second occlusion test found in orange. A still camera is all blue; turning it shows the new side orange for one frame.

Sprites draw as usual in the mesh-only modes: instances, mips, moved, lod, uploaded, occlusion and the two shadow views.

`show shadow.volumes` draws, in the cascade colors, the slice of the view each cascade drawn every frame takes its casters from, and the kept far cascade's when it has moving casters, with a line from each corner toward the sun. The renderer draws them from the very cascades it culls with, so the view shows what was culled. Seen from the camera, the slices lie along the picture's edges; the lines toward the sun show the swept part. The `Render.ShadowDraws` counter gives the cascade draws that had a copy, two frames late.

`show culling.freeze` keeps culling where the eye is now and draws that frustum in cyan. Fly out with a Free Camera to see what the camera keeps: meshes outside the frozen frustum stop drawing. `show culling.freeze` again lets go. Each editor pane freezes its own view. The `Render.VisibleInstances` counter in Insights gives the instances the cameras saw after culling, two frames late, outside Shipping; with one view, `Render.Meshes` minus it is what culling and the level-of-detail choice left out.

### Adding a view

An overlay is a category and the shapes drawn to it; a module adds it when it registers:

```cpp
Debug.AddCategory({.Name = "ai.paths", .Label = "Paths", .Group = "Gameplay", .Color = FColor::FromHex(0x7DCB9A)});
Debug.Line3D("ai.paths", From, To);
```

Overlays come from any module. Modes come from the renderer: a mode that colors meshes is an `ESceneViewMode` value, the same number in the debug shader, and a case for its colors:

```slang
// DebugViews.slang: numbered as ESceneViewMode
public static const uint DebugMoved = 11;
case DebugMoved:
    return (Pixel.bMoved ? Ramp[0].rgb : Gray) * Pixel.Shade;
```

```cpp
// FRenderViews.cpp: its name, label, and the ramp and legend it draws with
{.Name = "moved", .Label = "Moved", .ViewMode = ESceneViewMode::Moved, .Colors = MovedRamp, .Labels = MovedLabels},
```

The renderer's switches then pick its pipeline and how the tonemap shows it; the compiler names a mode they miss, and a test checks the shader's numbers. Modes draw through the debug entry point in pipelines of their own, so the lit pipeline never changes and a view costs nothing while it is off. Saving `DebugViews.slang` reloads every shader that imports it.

The brightness probe reads only the modes that keep the scene's light (lit, lighting, exposure); in the others it says so.

## In the code

`MVulkanScene` keeps each view's state, sends each scene's changed instances to the GPU once a frame, and records a 3D view as a row of passes. Each pass is a library of static functions over `FVulkanScenePass`, what the passes of one view share in a frame and write through:

```cpp
const FVulkanShadowFrame Shadows = FVulkanShadows::Plan(Pass, Instances, ShadowMap);
FVulkanMeshPass::WriteConstants(Pass, Shadows);
const TArray<MInstanceScene::FBatch> Batches = FVulkanSceneDraws::WriteDraws(Pass, Instances, ViewCount, bOcclusion);
Pass.Batches = Batches; // a view: the batches stay in the local above
Pass.bTwoPasses = bOcclusion && !Batches.IsEmpty();
const FCullConstants Cull = FVulkanCulling::Record(Pass, Instances, Shadows);
FVulkanShadows::Record(Pass, Instances, Shadows);
FVulkanMeshPass::Record(Pass, Shadows, Cull);
FVulkanPostProcess::RecordExposure(Pass);
FVulkanPostProcess::RecordBloom(Pass);
```

| Library | Does | Shown by |
|---|---|---|
| `FVulkanSceneDraws` | writes and issues the indirect draws | Instances Uploaded, Draws views |
| `FVulkanCulling` | culls every view on the GPU, the depth pyramid, occlusion's second pass | Occlusion, Levels of Detail views, `Render.VisibleInstances`, `Render.Occluded` |
| `FVulkanShadows` | the cascades, the kept far map and its redrawn regions | Shadow Cascades, Shadow Regions Redrawn views |
| `FVulkanMeshPass` | the scene's constants and the lit meshes | Lighting, Complexity views |
| `FVulkanPostProcess` | exposure, the light probe, bloom, the tonemap | Exposure False Color view |
| `FVulkanShapes` | 3D lines, points and billboards | the shapes themselves |

Below the scene, `MVulkanDevice` holds the GPU: `MVulkanDeviceStartup.cpp` picks it and makes the device, `MVulkanDeviceMemory.cpp` makes buffers, images and the texture array, uploads bytes, and releases them once their frames finish (each release is a function, and one release may queue another). `MVulkanAssetStore` holds what was loaded: it places meshes in the shared pages and their materials in the material buffer, and lists the textures in GPU memory; the renderer asks it for placements, and the passes read its pages and material buffer. `MVulkanFrames` records each frame and sends it; `MVulkanFramesSprites.cpp` draws the 2D batches of each pass.

What a view writes in one frame in flight sits in its own `FVulkanViewSlot`, one per frame in flight (`FramesInFlight`). Views, image sets and GPU scenes are released by reflecting over their members, so a new buffer is never left out.

`MVulkanScenePipelines` owns every pipeline, 3D and 2D, as one table of `FPipelineDesc` rows: shader file and SPIR-V, entry points, vertex input, blend and targets. A reloaded shader remakes every row that names it, all or none. `FVulkanPipelines` turns a row into a pipeline and starts drawing into targets (`BeginRendering`):

```cpp
Set(EScenePipeline::Sprites, {.Shader = "Sprite", .Spirv = SpriteSpirv, .Vertex = "VertexMain",
    .Fragment = "FragmentMain", .Input = EVertexInput::Sprite, .Color = Target, .Blend = EBlend::AlphaOver,
    .Label = "Sprites"});
FVulkanPipelines::BeginRendering(Commands, {{0, 0}, Pass.Size}, Images.Light->View, Images.Depth->View,
    VK_ATTACHMENT_LOAD_OP_CLEAR);
```

`FVulkanBarriers` places every barrier, the window's image too (`UseUntracked`). `VulkanShaderTypes.h` holds the structs the shaders read, each checked against its shader at compile time.

## Next

[Rendering](Rendering.md) covers sprites, cameras and debug drawing. [Inside the Renderer](Renderer.md) shows how a frame is drawn, [Inside Light and Exposure](Light.md) how light becomes a picture.
