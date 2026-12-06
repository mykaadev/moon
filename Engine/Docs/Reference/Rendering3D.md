# Rendering in 3D

A scene becomes 3D when it has meshes. The engine draws them lit by a sun and the sky, in physical units, as a camera with an exposure sees them, then turns the light into display colors. Sprites and the UI draw over the 3D part, as before.

## Meshes

A mesh is a glTF 2.0 model (`.gltf` with its files, or `.glb`) in the content folder. Give an entity a **Static Mesh** component that names it:

```cpp
FStaticMeshComponent& Rock = Entity.Add<FStaticMeshComponent>();
Rock.Mesh = RockId;          // a Mesh asset
Rock.Tint = FColor::White(); // multiplies its base color
```

The mesh loads on a worker the first time it is seen and draws once it is ready. Every mesh of the model's default scene comes in as one, placed as its nodes place it, turned into the engine's axes (glTF's front, +Z, becomes +X) and from meters into centimeters. A changed file loads again while the game runs.

Materials keep their base color (a color and one PNG or JPEG image), metalness, roughness and emission. Base color images draw as sRGB textures with all their smaller sizes and 16× anisotropic filtering. Only the full mesh draws; its simpler levels of detail wait for level-of-detail drawing. Code that loads a mesh itself uses `Assets.LoadMesh(Id)`; the mesh's triangles, nodes, sockets and collision shapes are in [Assets](Assets.md#meshes).

## Many meshes

Every placed mesh is drawn instanced: all the entities that show the same mesh are one instance list, whatever their transforms and tints. Meshes are stored together in large GPU pages, and each page draws all its meshes in one call. The GPU drops each instance whose bounds are outside the camera's view before drawing it, so ten thousand rocks of twenty kinds cost a draw or two, and only those in view are drawn. Nothing needs setting up for this.

## Light in physical units

| Component | Its light | Typical values |
| --- | --- | --- |
| **Directional Light** | lux, along the entity's forward axis | sun at noon 100000, overcast 10000, full moon 0.3 |
| **Sky Light** | nits, the same from every direction | clear day 5000, dusk 50, starlight 0.001 |

A glTF emission strength of 1 gives off 683 nits. A Static Mesh's **Emissive Scale** multiplies what its glowing materials give off, for one placed copy: a floodlight lens gives off hundreds of thousands of nits, far more than sunlit white paint (about 28000 nits under a low sun), so a lamp that must read as a light in daylight gets a scale of 10 to 20.

## Exposure and tonemapping

The camera's **Exposure** settings (`Camera.Exposure`, an `FExposureSettings`) turn scene light into a picture, as a real camera does. **Automatic** follows the scene's brightness at the **Adaptation Speed**, putting its average at middle gray (18%), between the **Minimum** and **Maximum Exposure Value**; without it the camera keeps the **Exposure Value** (EV at ISO 100: 15 for a sunny day, 7 for a lit room, -2 for moonlight). **Compensation** makes either brighter or darker by whole stops.

The **Tonemapper** turns light into display colors: **AgX** fades bright colors to white as film does; **PBR Neutral** keeps colors true up to the highlights, for products and materials. Output is SDR.

A camera with **Projection** `Perspective` sees meshes in perspective from its location along its forward axis, with its **Field Of View** and **Near Clip**; `Orthographic` keeps its **View Size**.

## Large worlds

Floats keep a location to the millimeter only within about 100 km of the origin. Two things keep far places sharp:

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

### The far cascade is kept

With perspective and two or more cascades, the farthest cascade is not drawn every frame. Its map is kept from frame to frame, placed around the camera in steps of 1/16 of its width, and the camera's turning does not move it. The map is split into 8 by 8 regions; a region is drawn again only when a mesh that casts into it comes, goes or moves, and then only the rectangle around the changed regions is drawn. The whole map is drawn again when the camera steps into the next cell, when the world's origin moves, or when the sun turns.

While the map is kept, every cascade uses the sun's direction rounded to a tenth of a degree (and to straight up or down when it is within half a degree of either), so the near and far shadows always agree. A sun that turns in steps more often than once a second (a fast day-night cycle) is not rounded: the far cascade is then drawn every frame, as the others are.

The console's `r.ShadowCache false` draws every cascade every frame, to compare. The `Render.ShadowRegionsDrawn` counter shows how much of the kept maps each frame draws again. A kept map unused for about two seconds gives its memory back.

## Bloom

Bright light spreads into its surroundings, as it does in a real lens. The camera's **Bloom Intensity** is the share of light that spreads (0.04 by default, 0 for none). Light is only moved, never added, so an ordinary lit scene shows no glow: only light many stops brighter than its surroundings does, such as a lamp's bulb or the sun on polished metal. Bloom follows the exposure, so it looks the same at noon and at night.

## Lines, points and icons in 3D

Tools draw marks into a 3D scene through the renderer, after the scene is started:

```cpp
Renderer.DrawLine3D(From, To, FColor::Red(), 2.0f);                       // 2 pixels wide, hidden behind surfaces
Renderer.DrawPoint3D(Target, FColor::Green(), 8.0f, EDepthTest::OnTop);   // an 8-pixel square, always seen
Renderer.DrawBillboard(LampIcon, LampLocation, 50.0f);                    // 50 cm across, facing the camera
```

`EDepthTest::Tested`, the default, hides a mark behind the scene's surfaces; `EDepthTest::OnTop` shows it through them, for handles that must stay reachable. Lines and points keep their size in pixels at any distance; billboards are sized in centimeters, so they shrink with distance. Marks are drawn in display colors over the lit scene, under the sprites and the UI. A camera with perspective shows a 3D scene even before it has meshes, so marks and exposure work in an empty scene.

## Testing light

Two debug views check light against numbers. The false color is a [view mode](#views), in the viewport's **Show** menu under **View Mode**; the probe is under **Light**:

- `show exposure` draws each surface in false color by its stops from middle gray, with a legend. Green is middle gray; blues are darker, yellows, oranges and reds brighter, white is clipped.
- `show probe` reads the light under the mouse: its luminance in nits, its EV, and its stops from middle gray at the current exposure. Code reads the same with `Renderer.RequestLightProbe(Pixel)` and, a frame later, `Renderer.GetLightProbe()`.
- `exposure auto` makes the view camera's exposure automatic, and `exposure 15` fixes it at an exposure value, to compare the two. It is a cheat, not in Shipping builds.

To walk up to what you measure, give a camera a **Free Camera**. While it runs it flies the camera from the game's input: the game's `.input` file declares a `FreeCamera` context with the actions `FreeCameraMove` (Axis2D), `FreeCameraLift` (Axis1D), `FreeCameraLook` (Axis2D) and `FreeCameraFast`. Only the viewed camera flies, and without input it is left exactly where it is ([Input](Input.md#a-free-camera)). Outpost's photo mode is a Free Camera switched on and off.

The Sandbox project's **LightReference** scene is a reference to test with: an 18% gray, a 90% white and a 4% black card, metal and plastic spheres from smooth to rough, a 1 m crate, a lamp, a polished metal panel turned to throw the sun at the camera, and pillars far out on four kilometers of ground, under a 100000 lux sun and a 5000 nit sky. Its camera is fixed at EV 15, a sunny day, and has a Free Camera, flown with the controls in the project's `Sandbox.input`.

A **golden-image test** draws a scene offscreen and compares the frame with a stored picture. Put `<Test>.toml` and `<Test>.png` in a project's `Tests/Golden/` folder:

```toml
[Golden]
Scene = "c3a98a85-05ef-441d-b6d8-78f356d4b452"
Frames = 20                # the frame captured, once every asset has loaded
Width = 640
Height = 360
Exec = "show exposure"     # console commands at the start
Tolerance = 6              # how far a channel may be off, out of 255
MaxDifferentPercent = 0.5  # the share of pixels that may be off
```

`Build.sh --test` runs each one. A failure writes `<Test>.actual.png` and `<Test>.difference.png`, with the differing pixels in red, into the build's `Golden` folder; to accept a new look, copy the actual picture over the stored one. Use a fixed exposure in these scenes, so the result does not depend on how fast the exposure adapts. A test with `Exec` runs in Debug and Development builds only, as Shipping builds have no console.

## Views

A view is a debug category. An overlay draws shapes over the picture, and any number can be on. A mode replaces the picture: choosing one leaves the last, `show lit` goes back, and one mode is on for the whole program, game and editor alike. Modes are never saved, so every run starts Lit. The console's `show` lists both; the editor's **Show** menu has a **View Mode** section and a group per overlay, and a mode with colors shows its legend in the corner.

The renderer's modes besides Lit, Unlit, Wireframe, Lighting, Complexity and Exposure show what it does:

- `show draws`: each GPU draw in a color of its own. Meshes on the same mesh pages share one draw, and sprites too.
- `show instances`: each placed mesh in a color of its own, picked by its entity, so it keeps its color while others come and go.
- `show mips`: the mip level the sampler reads, anisotropic filtering included, red for full size through purple for the eighth and smaller; gray has no texture.
- `show cascades`: the shadow cascade each pixel's shadow reads, edge margins included, red for the nearest; gray is past the shadows.
- `show shadow.regions`: the kept far cascade's regions, green where kept and red where drawn again this frame; blue cascades draw every frame.
- `show moved`: the meshes that moved in the last step in red, the others in gray.

Sprites draw as usual in the mesh-only modes: instances, mips, moved and the two shadow views.

`show culling.freeze` keeps culling where the eye is now and draws that frustum in cyan. Fly out with a Free Camera to see what the camera keeps: meshes outside the frozen frustum stop drawing. `show culling.freeze` again lets go. Each editor pane freezes its own view. The `Render.VisibleInstances` counter in Insights gives the instances the cameras saw after culling, two frames late, outside Shipping; `Render.Meshes` minus it is what culling dropped.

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

## Next

[Rendering](Rendering.md) covers sprites, cameras and debug drawing.
