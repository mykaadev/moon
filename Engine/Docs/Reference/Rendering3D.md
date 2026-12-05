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

Materials keep their base color (a color and one PNG image), metalness, roughness and emission. Code that loads a mesh itself uses `Assets.LoadMesh(Id)`.

## Many meshes

Every placed mesh is drawn instanced: all the entities that show the same mesh share one draw, whatever their transforms and tints. The GPU then drops each one whose bounds are outside the camera's view before drawing it, so ten thousand rocks cost a draw for each kind of rock, and only those in view are drawn. Nothing needs setting up for this.

## Light in physical units

| Component | Its light | Typical values |
| --- | --- | --- |
| **Directional Light** | lux, along the entity's forward axis | sun at noon 100000, overcast 10000, full moon 0.3 |
| **Sky Light** | nits, the same from every direction | clear day 5000, dusk 50, starlight 0.001 |

A glTF emission strength of 1 gives off 683 nits. A Static Mesh's **Emissive Scale** multiplies what its glowing materials give off, for one placed copy: a floodlight lens gives off hundreds of thousands of nits, far more than sunlit white paint (about 28000 nits under a low sun), so a lamp that must read as a light in daylight gets a scale of 10 to 20.

## Exposure and tonemapping

The camera's **Exposure** settings turn scene light into a picture, as a real camera does. **Auto Exposure** follows the scene's brightness at the **Adaptation Speed**, putting its average at middle gray (18%), between the **Minimum** and **Maximum Exposure Value**; without it the camera keeps the **Exposure Value** (EV at ISO 100: 15 for a sunny day, 7 for a lit room, -2 for moonlight). **Exposure Compensation** makes either brighter or darker by whole stops.

The **Tonemapper** turns light into display colors: **AgX** fades bright colors to white as film does; **PBR Neutral** keeps colors true up to the highlights, for products and materials. Output is SDR.

A camera with **Projection** `Perspective` sees meshes in perspective from its location along its forward axis, with its **Field Of View** and **Near Clip**; `Orthographic` keeps its **View Size**.

## Large worlds

Floats keep a location to the millimeter only within about 100 km of the origin. Two things keep far places sharp:

- Drawing is relative to the camera: the GPU only sees small distances, so what is near the camera never shakes, wherever it is.
- The world's origin can move. Set **Origin Shift Distance** in the **World Settings** (in centimeters): when the view camera goes farther than that, the origin moves to it, every entity moves the other way, and nothing changes on screen.

`World.GetOrigin()` gives where the origin is, in double precision (`FDoubleVector`); `ToUniverse` and `FromUniverse` turn locations into lasting ones and back. A subsystem or behavior that keeps locations of its own moves them in `OnOriginShifted`; 2D physics does this already.

## Shadows

The sun casts shadows when its **Directional Light** has **Cast Shadows** on. They are cascaded shadow maps: the view from the camera out to the **Shadow Distance** is cut into up to four **Cascades**, each with its own map, so near shadows stay sharp and far ones still show. **Cascade Distribution** picks where the cuts fall: 0 cuts even lengths, 1 keeps each cascade a fixed factor longer than the last, which puts more detail near the camera.

| Setting | Use it for |
| --- | --- |
| **Shadow Distance** | about 20000 (200 m) for a street, 150000 (1.5 km) for a valley |
| **Shadow Resolution** | texels across each cascade's map; 2048 by default |
| **Depth Bias** | in texels, and up to five times more on faces turned away from the sun; more removes stripes on lit faces ("acne"), too much lifts shadows off their casters |
| **Normal Bias** | in texels; more removes acne on slanted faces |

A mesh with **Cast Shadows** off on its **Static Mesh** still receives shadows but casts none. Shadows fade out over the last tenth of the distance, and each cascade blends into the next near its edge, so no seam shows. The cascades stay still as the camera moves and turns, so shadow edges do not shimmer.

## Bloom

Bright light spreads into its surroundings, as it does in a real lens. The camera's **Bloom Intensity** is the share of light that spreads (0.04 by default, 0 for none). Light is only moved, never added, so an ordinary lit scene shows no glow: only light many stops brighter than its surroundings does, such as a lamp's bulb or the sun on polished metal. Bloom follows the exposure, so it looks the same at noon and at night.

## Testing light

Two debug views check light against numbers. Both are in the viewport's **Show** menu under **Light**, and the console's `show` switches them:

- `show exposure` draws each surface in false color by its stops from middle gray, with a legend. Green is middle gray; blues are darker, yellows, oranges and reds brighter, white is clipped.
- `show probe` reads the light under the mouse: its luminance in nits, its EV, and its stops from middle gray at the current exposure. Code reads the same with `Renderer.RequestLightProbe(Pixel)` and, a frame later, `Renderer.GetLightProbe()`.
- `exposure auto` makes the view camera's exposure automatic, and `exposure 15` fixes it at an exposure value, to compare the two. It is a cheat, not in Shipping builds.

To walk up to what you measure, give a camera a **Free Camera**. While it runs it flies the camera from the game's input: the game's `.input` file declares a `FreeCamera` context with the actions `FreeCameraMove` (Axis2D), `FreeCameraLift` (Axis1D), `FreeCameraLook` (Axis2D) and `FreeCameraFast`. Only the viewed camera flies, and without input it is left exactly where it is ([Input](Input.md#a-free-camera)). Outpost's photo mode is a Free Camera switched on and off.

The Sandbox project's **LightReference** scene is a reference to test with: an 18% gray, a 90% white and a 4% black card, metal and plastic spheres from smooth to rough, a 1 m crate, a lamp, a polished metal panel turned to throw the sun at the camera, and pillars far out on four kilometers of ground, under a 100000 lux sun and a 5000 nit sky. Its camera is fixed at EV 15, a sunny day, and has a Free Camera: WASD flies, Q and E go down and up, the arrow keys look around, Shift goes faster.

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

## Next

[Rendering](Rendering.md) covers sprites, cameras and debug drawing.
