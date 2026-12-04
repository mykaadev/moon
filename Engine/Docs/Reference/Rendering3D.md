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

The camera's **Exposure** settings turn scene light into a picture, as a real camera does. **Auto Exposure** follows the scene's brightness at the **Adaptation Speed**, between the **Minimum** and **Maximum Exposure Value**; without it the camera keeps the **Exposure Value** (EV at ISO 100: 15 for a sunny day, 7 for a lit room, -2 for moonlight). **Exposure Compensation** makes either brighter or darker by whole stops.

The **Tonemapper** turns light into display colors: **AgX** fades bright colors to white as film does; **PBR Neutral** keeps colors true up to the highlights, for products and materials. Output is SDR.

A camera with **Projection** `Perspective` sees meshes in perspective from its location along its forward axis, with its **Field Of View** and **Near Clip**; `Orthographic` keeps its **View Size**.

## Large worlds

Floats keep a location to the millimeter only within about 100 km of the origin. Two things keep far places sharp:

- Drawing is relative to the camera: the GPU only sees small distances, so what is near the camera never shakes, wherever it is.
- The world's origin can move. Set **Origin Shift Distance** in the **World Settings** (in centimeters): when the view camera goes farther than that, the origin moves to it, every entity moves the other way, and nothing changes on screen.

`World.GetOrigin()` gives where the origin is, in double precision (`FDoubleVector`); `ToUniverse` and `FromUniverse` turn locations into lasting ones and back. A subsystem or behavior that keeps locations of its own moves them in `OnOriginShifted`; 2D physics does this already.

## Next

[Rendering](Rendering.md) covers sprites, cameras and debug drawing.
