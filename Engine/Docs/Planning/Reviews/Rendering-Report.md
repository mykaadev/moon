# Rendering report

A review of the 3D renderer as it stands after roadmap items 5.9 (sun shadows, bloom) and 5.10 (tools to test light). It covers how far the design scales, toward a planet-sized Phase 7 and toward thousands of objects; how it feels to use from game code; the shortcuts in it; what helped and what got in the way; and what to change first. Measurements are from the Sandbox's LightReference scene on an RTX 4060, Development build.

## Measured

**Light.** The probe on the 18% gray card, in sun and sky (100000 lux, 5000 nits):

| Exposure | Reading on the gray card | Stops from middle gray |
| --- | --- | --- |
| Manual, EV 15 | 4681 nits, EV 15.2 | -0.6 |
| Auto, before calibration | 4681 nits | -0.8 |
| Auto, after calibration | 4680 nits | -0.1 |

EV 15 reads as a sunny day: the gray card sits half a stop under middle gray, the white card two stops over, the black card two to three under, and the ground one under. Auto exposure used to aim the scene's average at 0.104, which is what a light meter does (K = 12.5). It now aims the average at 0.18, so a mostly gray scene shows as middle gray. The cost: an auto-exposed EV reads 0.79 stops lower than a meter would give. This is recorded in the Backlog.

**GPU time,** from the new per-pass zones, averaged over 240 frames at 1280x720 with 2048-texel cascades:

| Scene | Frame (GPU) | Shadows | Meshes | Bloom | Tonemap | Culling | Exposure |
| --- | --- | --- | --- | --- | --- | --- | --- |
| LightReference (about a dozen meshes) | 0.38 ms | 0.12 | 0.11 | 0.12 | 0.03 | 0.01 | 0.01 |
| 10000 crates and pillars over 400 m | 4.76 ms | 2.65 | 1.45 | 0.43 | 0.15 | 0.05 | 0.03 |
| 5000 mixed, a quarter of them the 10-sphere test mesh | 17.8 ms | 12.7 | 4.98 | 0.11 | 0.02 | 0.01 | 0.01 |

What the numbers say:

- **Shadows cost about twice the main pass.** Four cascades draw most casters more than once.
- **Triangle count, not object count, is what hurts.** The sphere mesh has about 23000 triangles, and 1250 copies of it outweigh 10000 crates. There is no LOD, so a far sphere costs as much as a near one, in every cascade.
- **CPU render time stays small:** 1.3 to 1.5 ms for 5000 to 10000 meshes.
- **The 10000-mesh frame took 13.2 ms, but the GPU zones add up to only 4.8 ms.** The rest is spent waiting in present on the offscreen driver. This is not explained yet and is worth a look with a real window.

**Screenshots** were checked close up and far away, with and without shadows and bloom:

- **No acne, no peter-panning.** A one-meter crate's contact shadow is solid at 1.5 m. Pillar shadows stay attached at 30 m and at 600 m.
- **No visible seam between cascades** on the 4 km terrain, seen from 30 m and from 600 m up.
- **Bloom is absent from an ordinary surface.** Against a frame without bloom, the ground differs by at most 1 of 255. The 400000-nit lamp bulb and a polished metal panel that throws the sun at the camera both glow. The rough metal spheres barely change (at most 4 of 255).

**Bugs found while testing:**

- **Every glTF mesh was lit from behind.**
  - The cause: the import's axis change mirrors the mesh, and the view mirrors it again, so a glTF front face stays counterclockwise. The pipeline declared clockwise, so every front face counted as a back face and had its normal turned around.
  - Only the sky light and the uniform ambient reached the surfaces, so the scene looked dim rather than broken, and no test noticed.
  - Fixed by declaring counterclockwise front faces.
- **Dark specks along far hilltops,** about 60 single pixels per frame at 1280x720. A first fix for the lighting bug turned each normal toward the eye. At a hill's silhouette, though, the smoothed normal can face away from the eye on a surface that is lit, and turning it put the surface in shadow. Deciding by the triangle's winding, as above, removed every speck.
- **The depth bias now grows with the surface's slope,** up to five times its base. The 3x3 filter's outer taps reach a texel to each side, and on a surface leaning away from the sun they are nearer the sun than the pixel. No acne was seen without this, but it is the usual safeguard and costs nothing.

## How a frame flows

1. `FRenderFrames::Build` walks the world: the best camera, the brightest sun, the sky lights, every Static Mesh, every sprite. The result, `FRenderFrame`, is plain data.
2. `MWorldRenderer` turns it into calls on `MRenderer`: `StartScene(View)`, then `DrawMesh` per mesh, which appends one `FDrawMesh` per mesh section to the current pass of the `FDrawList`.
3. `MVulkanFrames` records the passes. For a pass with a scene, `MVulkanScene::Record` runs before the pass's rendering starts: write instances, cull every view on the GPU (camera plus up to four cascades), draw the shadow atlas, draw meshes into the HDR light image, measure exposure, read the probe, spread bloom. `Composite` then tonemaps into the pass's target.
4. Each target that shows a scene keeps its own images (light, depth, shadow atlas, bloom chain) and exposure, keyed by the target's pointer.

The flow is short and easy to follow. One file, `MVulkanScene.cpp` (about 1100 lines), owns every 3D pass.

## Scalability

### Thousands of objects

What works:

- The GPU does the per-object work. Culling is one compute dispatch for every instance and every view; each mesh section is one indirect draw per view. The shadow cascades reuse the same instance buffer and the same culling dispatch, so 5.9 added no CPU cost per object beyond a flag.
- Instances are 128 bytes, written once per frame into a mapped buffer.

What will not hold:

- **The CPU rebuilds everything every frame.** An entity becomes an `FRenderMesh` (in `FRenderFrame`), then an `FDrawMesh` per section (about 170 bytes, in `FDrawList`), then is sorted and copied into an `FInstanceData`. That is three copies and an O(n log n) sort per frame, for objects that mostly do not move. Measured, it costs 1.3 ms at 10000 meshes: not the first wall, but it grows linearly and adds to every frame.
- **Shadow drawing is the first wall.** It is 55 to 70% of the GPU frame in the stress scenes. Every cascade is redrawn, with every caster's full mesh.
- **Each mesh section is its own indirect draw and binds its own vertex and index buffers.** The number of draws grows with the number of distinct meshes times (1 + cascades). With four cascades, a scene of 200 distinct meshes is 1000 indirect draws.
- **Every view culls every instance.** Culling is cheap per instance, but there is no hierarchy: 100000 instances times five views is 500000 sphere tests per frame. Fine today; a cluster or grid structure is needed before Phase 7's counts.
- **Every cascade is redrawn every frame.** The far cascades of a 1.5 km shadow distance hold most of the casters and change least.
- **No occlusion culling, no LOD.** Both matter more than raw draw speed for "thousands of things". A 23000-triangle mesh drawn 1250 times, in five views, took 17.8 ms.

### Planet-sized worlds (Phase 7)

- **Positions are floats end to end.** `FSceneView::Eye`, `FTransform::Location` and `FDrawMesh::World` are float. Drawing relative to the eye is done (5.6 is partly done), but the subtraction `Transform.Location - Eye` happens in float, so precision is lost before it helps: at 1000 km from the origin a float is only good to about 6 cm, and at a planet's radius (6400 km) to about 50 cm. Shadow snapping is computed in double, but from float inputs. Roadmap 5.6 (double positions) is the prerequisite for everything in Phase 7.
- **Reversed infinite depth** is the right choice and is in place; depth precision at range is not the problem.
- **Cascaded shadow maps reach a few kilometers, not a planet.** Four cascades over 1.5 km at 2048 texels give about 1 cm texels near the camera and about 1.5 m texels at the far end. Beyond that a different technique is needed: a terrain horizon or height-field shadow for mountains, and contact shadows near the eye. The cascade code itself does not need to change for this; a second shadow source does.
- **The light model is one sun and a uniform sky.** For Phase 6 (atmosphere) the sky light must become image-based, and the sun's color must come from the atmosphere's transmittance. The constants block (`FSceneConstants`) is a fixed struct shared by hand with `Mesh.slang`; it will grow quickly and is easy to get out of step.

### Memory

- The shadow atlas is a 32-bit depth image of 2x2 tiles: 4096x4096x4 = 64 MB at the default resolution, **per view**. The editor's four viewport panes would hold 256 MB of shadow maps for the same scene. The bloom chain is another set per view. Views of the same scene should share the shadow map.
- The textures table is fixed at 4096 entries; each view's light, shadow atlas and seven bloom images take nine of them.

## Ease of use and feel

From game code, 3D needs no renderer calls at all: put a Camera, a Directional Light, a Sky Light and Static Mesh components in a scene and it draws, culls, shadows, exposes and blooms. Shadow settings sit on the light under "Shadows", bloom on the camera under "Bloom", each with a tooltip in physical terms. That is the right level for this engine.

Rough edges:

- **The scene only starts when there is at least one mesh.** A camera and lights with no meshes yet draws nothing 3D, so auto exposure and bloom have nothing to work on; this surprised me while building the reference scene.
- **Only the brightest sun is used, and silently.** A second directional light (a moon) is ignored without a warning.
- **Shadow distance is a property of the light, but it really depends on the camera.** A street-level camera and a flying camera in the same scene want different distances; today they share one. It may belong on the camera, with the light's value as a default.
- **Auto exposure used to aim the scene's average at 0.104, not 0.18.** That is how a light meter is calibrated. It left the gray card under middle gray. It now aims at 0.18, and an auto-exposed EV reads 0.79 stops below a meter's. See "Measured".
- **Smooth metal looks dark.** Nothing but the sun reflects in it, because there is no image-based sky light. The polished spheres in the reference scene read almost black away from their highlight. This is expected until Phase 6, but it surprises at first sight.
- **The flying camera, the exposure switch and the probe readout live in the Sandbox, not the engine.** A free camera in the game's view (not only in the editor) would help every 3D project.
- **Golden-image tests need a fixed exposure and a stored picture made on this GPU.** They catch real regressions here; on another vendor they may need their own pictures.

## Shortcuts taken in 5.9 and 5.10

Each one is in the Backlog under "Shortcuts to evaluate". The ones that matter most:

- Caster culling per cascade uses the cascade's box with the side toward the sun left open. Casters far toward the sun are drawn into every cascade they cross. It is correct, not tight.
- Casters in front of a cascade are flattened onto its near plane in the vertex shader. A very large triangle crossing that plane can stretch its shadow. Depth clamp would be exact.
- Shadow filtering is a fixed 3x3 of hardware comparisons; there are no contact-hardening soft shadows.
- The false-color ramp exists twice, in C++ for the legend and in the shader.
- The probe reads one pixel, a frame or two late, and only the last scene drawn into a target.
- A captured frame waits only for meshes and textures to load, up to 600 frames.
- Golden pictures include the UI drawn over the game.

## What helped and what got in the way

- **The draw list** helped. Passes with an optional scene made it natural to add shadows, bloom and the probe as steps inside "draw this scene into this target", without the game or the editor knowing. It got in the way in one place: requesting the probe means finding "the last pass with a scene", which is implicit state (`MRenderer::RequestLightProbe`).
- **Passes recorded by hand** helped for speed of writing, and the new per-pass GPU zones (Scene, Culling, Shadows, Meshes, Exposure, Bloom, Tonemap) make cost visible in Insights. But every barrier is "wait for everything" (`MVulkanDevice::TransitionImage`, `WaitForWrites`), and each pass hand-tracks image layouts. Adding bloom meant six more of them. A small render graph (declare reads and writes, derive barriers and lifetimes) is the next structural step, before Phase 6 adds a sky, aerial perspective and clouds.
- **Per-view targets** were essential: the editor's viewport and the game's window each got their own shadows, bloom and exposure with no extra code. The cost is memory (above) and the pointer key, which is fragile if a target is freed and another allocated at the same address within the release window.
- **Components to `FSceneView`** worked well: a component field becomes a view field in one line in `FRenderFrames::Build`. It is also where it becomes repetitive: every camera and light setting is copied by hand, field by field, in two places (component and view). Reflection already knows these fields; a shared settings struct embedded in both would remove the copying.
- **Shader reload** helped a great deal: shadow bias, PCF and bloom weights were tuned with the program running. Matching a reloaded file to its pipelines by name in `MVulkanScene::ReloadShader` is a string switch; it works, and is the one place to edit when a shader is added, but pipelines that knew their source file would remove it.
- **Bindless** made every new pass easy: a pass reads any image by index, and the comparison sampler was one more binding. The only friction is that a depth image's index lives in a different binding from a color image's, so an index alone does not say which array it belongs to.

## What to change first

1. **Double-precision positions and eye-relative math in double (roadmap 5.6).** Everything in Phase 7 depends on it, and the shadow snapping, culling spheres and instance matrices all inherit the error today.
2. **Cheaper shadows.**
   - Redraw the far cascades every few frames, or when the sun or a caster moves.
   - Cull casters against the box swept toward the sun.
   - Skip casters smaller than a texel in a cascade.
   - Use mesh LOD for casters.

   Shadows are 55 to 70% of the GPU frame in the stress scenes.
3. **Persistent GPU instances.** Keep instances on the GPU and update only what moved, instead of three CPU copies and a sort per frame. It is 1.3 ms at 10000 meshes today and grows with every object, and it is the base that LOD and cached cascades build on.
4. **A small render graph** for barriers, image layouts and transient images (the bloom chain, the light image), with views of the same scene sharing the shadow map. It removes the hand-written barriers before Phase 6 doubles the number of passes, and fixes the per-view memory cost.
5. **Shared mesh buffers and one multi-draw per view** (`vkCmdDrawIndexedIndirectCount` over one big vertex and index buffer), so the number of draw calls stops growing with distinct meshes times cascades.

After these: occlusion culling from last frame's depth, mesh LOD for the main pass, an image-based sky light, and a far-shadow technique for terrain.
