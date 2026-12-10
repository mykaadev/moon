# Outpost: a tech artist's and level designer's report

What it was like to build the engine's 3D showcase, a lunar outpost at dawn, with the engine as it stands at the end of Phase 5 before shadows, bloom and the 3D editor view. Written on 2026-12-04 by the senior tech artist and level designer on Outpost.

![The start camera](../Images/Outpost_Start.png)

## In short

The engine's lighting is physically sound, and when I used real units I got the results I expected. Large worlds also work: the Earth sits at its real distance and size, and nothing breaks. The renderer and the entity model handle about 20,000 meshes well, but not 100,000. Building a scene, however, felt like building one without an engine: there is no 3D view to place things in, so the whole level came from a script I wrote that writes scene files. And with no shadows yet, a low sun, which should be the scene's best feature, looks flat.

| Question | Answer |
| --- | --- |
| Does it scale to thousands of objects? | Yes, up to about 50,000 at 60 fps, after one fix (below). Not to 100,000: the cost per entity on the CPU sets the limit, not the GPU |
| Does it scale to a planet? | The precision side does: the Earth at 384,400 km renders and stays steady. The content side does not yet: one 500 m height field, with no streaming, tiles or level of detail |
| Is it easy to use? | For light: yes. For layout: no. Every placement was a number in a file, checked with an offscreen screenshot |
| Does it feel right? | The light does. Sunlit white paint, dark regolith and a black sky all hold up under a single exposure, with no tricks |

## What I built

- **Layout:** a habitat, a hangar whose rover bay faces the base, six solar arrays aimed at the sun, a comms dish aimed at the Earth, a landing pad with its lander, four light masts, cargo and tank clusters (as prefabs), and boulders placed by hand. Everything stands on the flat ground within 45 m of the origin. The composition is built for the start camera.
- **Rock scatter:** about 21,000 rocks in three layers: rocks over the whole map, pebbles in clumps around the base, and boulders with colliders. It is a project subsystem with reflected settings, deterministic from a seed, and kept away from the base, the pad, the solar field and two rover tracks by keep-out shapes. `-Rocks=N` scales it; I tested it up to 200,000.
- **Light in physical units:**
  - a 128,000 lux sun 10° up;
  - a 370 nit regolith bounce;
  - a 2 nit earthshine;
  - lamps at hundreds of thousands of nits;
  - auto exposure per camera.

  The derivations are in [Art.md](../Art.md#light).
- **Four cameras:** the start view, a camera inside the hangar, an Earth shot over the airlock, and a plan view from above.

| | |
| --- | --- |
| ![Hangar](../Images/Outpost_Hangar.png) | ![Earth](../Images/Outpost_Earth.png) |
| ![Plan](../Images/Outpost_Plan.png) | ![100,000 rocks](../Images/Outpost_Rocks100k.png) |

## What I changed in the engine

Each change follows the engine's standards, and each comes with docs and, where it can be tested, a test.

| Change | Why |
| --- | --- |
| **Instance batching no longer reads GPU memory back** (`MVulkanScene::WriteInstances`) | Each placed mesh read a value back from the mapped draw buffer: that is write-combined memory, and each uncached read cost about 1 µs. 27,000 meshes went from **24.5 to 123 fps**. This was the biggest finding of the project |
| **Convex hulls keep at most 42 corners** (`MPhysics3D`) | Every boulder's collider failed. Box3D refuses a hull with 255 or more half edges, and a round mesh with 64 corners has up to 372. The error message also blamed "points on a plane", which was wrong. Added a test with a dense ball of points |
| **`Emissive Scale` on Static Mesh** | A lamp with glTF emission strength 20 gives 13,660 nits, which is *dimmer* than sunlit white paint (about 28,000). Physically, a floodlight lens is hundreds of thousands of nits. Without a scale, every lamp in daylight looks off |
| **`camera [name]` console command** | There was no way to look through a second camera. With it, `-Exec="camera Hangar Camera"` takes screenshots from any camera, and a designer can flip between cameras while playing |

I recorded what I worked around instead of fixing in [Backlog.md](../../../../Engine/Docs/Technical/Planning/Backlog.md) ("Shortcuts to evaluate", the Outpost lines).

## Scalability

### Thousands of objects

The project's benchmark was measured on an RTX 4060 on a shared, loaded machine, at 1280×720, with the start camera, after the fix:

| Meshes | fps | Frame | Fixed steps | Update | Render (CPU) | Present |
| --- | --- | --- | --- | --- | --- | --- |
| 64 (no rocks) | 2,660 | 0.4 ms | 0.03 | 0.00 | 0.28 | 0.05 |
| 21,000 (as shipped) | 155 | 6.4 ms | 1.3 | 0.8 | 3.4 | 1.0 |
| 50,000 | 65 | 15 ms | 3.0 | 1.9 | 8.0 | 2.4 |
| 100,000 | 19 | 53 ms | 7.5 | 4.5 | 30 | 11 |
| 200,000 | 12.6 | 79 ms | 12.8 | 7.8 | 42 | 17 |

Before the fix, 12,000 rocks ran at 58 fps, and 14 of every 17 ms were spent in "Present". Pointing the camera at the empty sky changed nothing. That ruled out the GPU's drawing, and the cause turned out to be one line that read from GPU memory. The lesson for the engine: **"Present" hides the scene's whole CPU submit**. `WriteInstances` and the recording deserve their own trace scopes, so the next person finds a problem like this in a minute rather than an afternoon.

The rest of the cost grows with the number of entities, not with what is visible:

- Every rock is an entity, with a transform, a world transform and a static mesh.
- Every frame, the engine gathers all of them, sorts them, and writes them to the GPU again, even though none of them will ever move.
- The fixed step and the update walk them too.

The GPU part, meanwhile, is cheap. The rock meshes have 150 to 590 triangles, and GPU culling does its job.

**What it takes to reach 100,000 and beyond:** a *static instance list*. That is one entity holding many transforms, uploaded once and culled on the GPU, the way foliage works in every engine that ships open worlds. In the scatter, it would take one component and no change to the art.

### A planet

The parts for precision are in place, and they are good:

- Reverse-Z with an infinite far plane.
- Drawing relative to the camera, from double-precision positions.
- An origin that shifts.

The Earth at 3.844×10¹⁰ cm and scale 6.371×10⁶ needed nothing special: I placed it, and it rendered steady and sharp. A float at that distance has a step of about 40 m, and nobody can see that.

What a planet needs, and the engine does not have:

- **Terrain that streams in tiles, with level of detail.** Today the terrain is one 513×513 height field mesh with 150,000 triangles, with a collider of the same size.
- **Level of detail for meshes.** A rock 200 m away draws all of its triangles.
- **Scatter that streams by cell,** instead of being placed once at start. 100,000 rocks take 270 ms to scatter, which is fine for a 500 m map but not for a planet.

## The pipeline, from Blender to the screen

**What helped:**

- Blender scripts that export to `.glb` in meters, front along -Y, gave meshes that arrived in the engine at the right size and facing the right way. The axis rule is written down, and it held for every one of the 21 meshes.
- The glTF material model maps cleanly: base color, metallic and roughness, and emission in physical terms (strength 1 is 683 nits).
- A `.meta` file beside each asset, with a stable id, makes references survive renames.

**What got in the way:**

- **No per-asset report on import that I could find.** I had to write a Python script to learn a mesh's triangle count, bounds and materials. A boulder of 2,950 triangles quietly broke its hull, and nothing at import time warned me.
- **No collision cooking at import.** Hulls are built when the game starts, from every vertex. A simplified hull baked into the asset would be faster, and it would fail in the asset browser instead of the log.
- **No level of detail in the format.** The art brief's rocks are cheap enough without it, but the habitat (17,000 triangles) and the terrain are not.

## Scene files and components

**What helped:**

- One TOML file per object, named by its id, reads well in a diff, and two people changing different objects of one scene never touch the same file. That matters on this project, where the gameplay programmer and I work on the same scene in parallel.
- The format is plain enough that I could generate it.
- Components with reflected fields made the scatter's settings appear in Details with tooltips and clamps, for free.
- Prefabs (Crate Stack, Tank Rack) worked as promised: an instance in the scene with a position, and four dynamic crates came out of it.

**What got in the way:**

- **No list properties.** The scatter's meshes are six fixed slots (`Mesh1` to `Mesh6`), because a property cannot be a `TArray` of structs. Every procedural tool will hit this.
- **Scene keys are hard to write by hand.** Type names drop their prefix and "Component", nested struct fields become `Mesh1.Mesh`, and a parent is a UUID. A misspelled component gets a warning, but a misspelled field is skipped without a word, and the field just keeps its default.
- **Procedural content exists only at runtime.** The editor shows three scatter entities, not 21,000 rocks. Every change to a scatter means a restart and a screenshot.
- **A project's tests cannot see its own `Private` headers,** so the scatter, the most algorithmic code I wrote, has no unit tests.

## Light, exposure and tonemapping

This is the best part of the engine today. I set real numbers and the image came out believable:

- The sun is 128,000 lux, white.
- The bounce light from the regolith is derived from the ground's albedo and the sun's angle: 0.15/π × 128,000 × sin 10° ≈ 1,060 nits of ground, about 370 nits as seen by a wall.
- Auto exposure leaves the black sky out of its measurement, which is exactly right for space. Without that, a black sky would push every frame to overexposure.
- AgX rolls the sunlit white paint off gracefully. The habitat's lit side and its shaded end both read in one frame with only -1 EV of compensation.

**Where it fell short:**

- **One sky light, the same from every direction.** It lights the ground as much as the walls, and it lights the night side of the Earth with the regolith's bounce, so the Earth shows a blue-grey night side instead of black. A cheap fix would be a hemisphere light, with different colors from the ground and from the sky. The real fix is image-based light from the Atmosphere phase.
- **No shadows.** At 10° of sun, every rock should throw a shadow ten times its height. Without shadows, the low sun shows up only as bright facets, and the scene's best feature reads flat. The hangar's bay is lit by a sun that should be blocked by its roof, so the hangar camera cannot show exposure adapting yet. I designed the scene for shadows: the sun comes from the side of the start view, and the hangar camera looks from a dark bay out into a bright doorway. **When shadows land, the scene should change the most of anything.**
- **No light tools.** I had no false-color view and no probe in nits or EV. I checked exposure by reading PNGs. With roadmap item 5.10, an afternoon of iteration would take ten minutes.
- **No bloom.** The lamps are 10 to 20 times brighter than the paint around them, so they will glow when bloom lands. Today they look like flat white squares.

## Iteration speed

| Loop | Time |
| --- | --- |
| Change the layout script, regenerate the scene, take an offscreen screenshot | 5 to 20 s |
| Change C++ in the project, then build | several minutes on the shared machine, mostly linking |
| Change the engine, then build with the editor and the tests | 5 to 10 min on the shared machine |
| Move one object and see it | the same as the first row: there is no view to drag it in |

Offscreen screenshots with `-ExitAfterFrames` and `-Screenshot` are excellent for automation, and they let me check five cameras in one command. As a level designer's main loop, though, they are a poor substitute for a viewport.

## What needed workarounds

All of these are recorded in the Backlog:

1. **The whole scene came from a Python script outside the repository.** It turns positions in meters, yaws in degrees and heights sampled from the height map into 46 object files. Without a 3D view, this was the only way to keep a layout of 46 objects consistent. Nobody should have to do this.
2. **Six fixed mesh slots** in the scatter component, instead of a list.
3. **Rocks exist only at runtime.** There is no preview in the editor.
4. **One entity per rock.** It works now, but it is the scaling limit.
5. **The sky light reaches the Earth's night side.** I accepted that and recorded it.

## What to change first, ranked

1. **The 3D editor view (5.8), with placement on the ground.**
   - Every hour I spent on this project went through a script and a screenshot.
   - A level designer needs to drag the habitat 2 m and see its shadow move.
   - Snapping to the height field, and a camera that can be saved as a scene camera, matter as much as the gizmos.
2. **Sun shadows (5.9).**
   - The engine's light is physically right, but without shadows it cannot show it.
   - Low sun is the look of the Moon, and the look of any dawn.
   - Bloom comes second: the lamps are already bright enough for it.
3. **Static instance lists, and instances that stay on the GPU.**
   - The renderer is fast, but the entity model costs about 0.4 µs per mesh per frame on the CPU, even for things that never move.
   - For a showcase that should be able to put 1,000,000 rocks on a planet, this is the limit.
   - Add trace scopes inside "Present" while at it.
4. **List properties of structs in reflection, and procedural components that run in the edit world.**
   - Scatter, splines, fences and cable runs all need both.
5. **Light tools (5.10): false color, and a probe in nits and EV.**
   - Physical units only pay off when you can measure them.
6. **Import reports and import-time processing:**
   - triangle counts and bounds in the asset browser;
   - hulls cooked and simplified at import;
   - levels of detail.
7. **A hemisphere sky light,** as a step before image-based light.
   - Different light from the ground and from the sky would fix both the Earth's night side and the ground's over-bright ambient.

## What I would keep exactly as it is

- **Physical light units everywhere,** with the derivations in the docs. The first image with a 128,000 lux sun already looked like the Moon, and the fixes after it (sun 3° higher, -1 EV) were the kind a photographer makes.
- **Auto exposure that skips the empty sky.**
- **Scene files, one per object, in text.** They diff, merge and generate well.
- **Reverse-Z and camera-relative drawing.** The real Earth at its real distance took one line.
- **Offscreen runs with screenshots, benchmarks and `-Exec`.** Every claim in this report has a command behind it that anyone can run again.
