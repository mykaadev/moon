# Reviews

Phase 5 and the Outpost sample were built by separate teams, each one an agent with its own job. Each wrote an honest review of the engine as it found it: what scales, what is easy, what feels right, where it needed workarounds, and what to change first. They are here for the owner to weigh; nothing in them is decided.

| Review | Team | Built |
| --- | --- | --- |
| [Physics 3D](Physics3D-Report.md) | engine programmer | 3D physics on Box3D (5.7) |
| [Editor 3D](Editor3D-Report.md) | tools programmer | the editor's 3D view (5.8) |
| [Rendering](Rendering-Report.md) | graphics programmer and technical artist | shadows, bloom, light tools (5.9, 5.10) |
| [Structures](../../../../../Projects/Outpost/Art/Reports/Structures.md) | artist | habitat, hangar, solar array, dish, pad, light mast |
| [Vehicles](../../../../../Projects/Outpost/Art/Reports/Vehicles.md) | artist | rover, wheel, lander, crate, fuel tank |
| [Ground](../../../../../Projects/Outpost/Art/Reports/Ground.md) | artist | terrain, height map, rocks, boulders, the Earth |
| [Tech art](../../../../../Projects/Outpost/Docs/Reports/TechArt.md) | technical artist and level designer | Outpost's layout, rock scatter and light |
| [Gameplay](../../../../../Projects/Outpost/Docs/Reports/Gameplay.md) | gameplay programmer | Outpost's rover, cameras, delivery job and HUD |
| [Outpost rebuilt](OutpostRebuild-Report.md) | technical artist | Outpost on the review work: levels of detail, collision, parts and lamps from the art (R.29) |

## Where they agree

What two or more teams asked for, most asked first:

1. **Collision made from the art.** Convex hulls, height fields and simple shapes should come with a mesh, and a collider should hold more than one shape. Today the game copies physics onto props from a prefab matched by mesh, and the hangar needs ten child entities to hold its boxes. (Gameplay, Physics 3D, Vehicles, Structures, Ground)
2. **The full glTF material.** Normal maps, a metal-roughness-occlusion image, emissive images, mipmaps and sRGB formats. Without them detail is baked into base color, fine patterns shimmer, and the rover needs 12 materials. (all three art teams)
3. **Less work per entity each frame.** Static meshes and rocks that never move still cost CPU time every frame, and instances are sorted and copied to the GPU every frame; both physics modules check every body for changes each step. A static instance list kept on the GPU, and change tracking in the world. (Tech art, Rendering, Physics 3D)
4. **Depth-tested 3D lines and shapes in the renderer,** for the editor's gizmos, grid and badges and for physics debug drawing. Today they are a 2D overlay over the scene. (Editor 3D, Physics 3D)
5. **Mesh data kept in memory once, loaded on workers,** with a bounding volume tree, shared by picking, wireframes, physics and culling. Picking re-reads the glTF file today, and the physics loads hulls on the game thread. (Editor 3D, Physics 3D)
6. **Reflection with lists of structs and project-level settings,** and a warning when a scene file names a field that does not exist. Their lack forced six fixed mesh slots in the scatter, the game's settings found by scanning prefabs, and the autopilot route kept as named child entities. (Tech art, Gameplay)
7. **The editor for 3D levels.** Placing on the ground, cameras saved in the scene, procedural content such as the scatter shown in the editor. The layout was written as numbers and checked with offscreen screenshots, because the 3D view landed at the same time. (Tech art, Editor 3D)
8. **Shadows are most of the GPU frame** in the stress scenes: cache far cascades, cull casters tighter, use level of detail for casters. (Rendering, Tech art)

## Strengths they name

- Light in physical units, exposure that ignores the empty sky, AgX, and the large-world precision: a 128,000 lux sun and the Earth at its real distance worked without tricks.
- Subsystems with tick groups were the whole contract for adding physics; Physics 2D worked as its template; the job system mapped directly onto Box3D's tasks, with bit-identical results.
- Reflection gives editing and saving for free; behaviors, text prefabs and input actions worked well.
- Headless tests are fast: 62 seconds of rover physics run in about 0.1 s.

## Bugs they found

Building on real content found bugs that the tests had missed, all fixed: instance writing read back from GPU memory (27,000 meshes went from 24 to 123 frames per second); every glTF mesh was lit from behind; a scene crashed before its first mesh loaded; Box3D refused every real convex hull and crashed when a sensor met a height field; a wheel joint lost its suspension when its torque changed. The gameplay team suggests an engine test that builds colliders from every sample mesh.

## Since they were written

The teams worked side by side, so some points were answered while they wrote:

- The physics and rendering reviews ask for large worlds (5.6). It landed in parallel: the world's origin follows the camera in double precision, drawing is relative to the camera, and the 3D physics follows the origin. Entity locations stay floats near the origin; there are no double-precision locations on each entity.
- The tech-art review asks for shadows and bloom, which were built in parallel and are in Outpost now.
