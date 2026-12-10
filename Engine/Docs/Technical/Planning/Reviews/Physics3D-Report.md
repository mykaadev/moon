# Physics 3D: a review after building it

Roadmap item 5.7, built on Box3D v0.1.0 in double precision. This page says what was built, how it holds up, what was cut short, and what in the engine helped or got in the way. The last section ranks what to change first.

## What was built

- A `Physics3D` module beside `Physics2D`, with the same shape: one subsystem, `MPhysics3D`, in the `Physics` tick group; components **Body 3D**, **Collider 3D**, **Wheel 3D**; scene settings **Physics 3D** (gravity, in cm/s²); `FBody3DEvents` for behaviors; `FPhysics3DDebug` with the 2D debug categories.
- Shapes: sphere, box, capsule, convex hull from a mesh's points (scaled with the entity), static height field from a 16-bit grayscale PNG.
- Static, kinematic and dynamic bodies; damping, gravity scale, fixed rotation, bullets; continuous collision on by default.
- Touch begin and end for bodies and sensors; `CastRay`, `CastSphere`, `OverlapSphere`, `OverlapBox`; `IsTouching`, `GetTouching`, `GetContacts`.
- Wheel joints with a motor, steering and suspension; a four-wheeled rover drives and turns in the tests.
- Large worlds: Box3D keeps world positions in doubles; the engine side is centimeters in floats. `ShiftOrigin` moves the mapping between them in O(1) without teleporting anything. In the tests, a ball 10,000 km from the physics origin falls and comes to rest one radius above the ground, as one near it does.
- Determinism: the same history gives the same bits with no workers and with three; Box3D's tasks run on the engine's job system.
- 12 doctest cases, 199 assertions, green in Development and in Debug with the address and undefined-behavior sanitizers; both builds have no warnings. Docs page, roadmap, backlog.
- Not checked by eye: no sample uses 3D physics yet, so the 3D debug lines were not seen in a running game or in the editor.

To make it work outside the module: a `Line3D` debug shape (World), the renderer draws it in the 3D scene (Engine), the editor's overlay draws it; a 16-bit PNG decoder (`stb_image`, PNG only) because the SDL path decodes to 8 bits; `MPhysics3DAssets` in the Engine module that reads mesh points and height maps for the physics.

## How it holds up

**Feel.** Box3D is solid: stacks settle, the rover drives on sphere wheels with a soft suspension, a 5 cm ball at 300 m/s stops at a 10 cm wall. The engine's units (cm, degrees, +X forward, +Z up) map onto Box3D's meters, radians and right-handed math with no axis swaps, because the engine's quaternion math is the standard one. The wheel's signs came out right on the first run: positive motor speed rolls forward, positive steering turns right.

**Ease of use.** Putting a Body 3D and a Collider 3D on an entity is all it takes, and a behavior that worked with 2D touches works with 3D touches by changing the type names. The weak spot is the Collider 3D in Details: one struct carries the fields of every shape (radius, height, size, mesh, height map, height range), and reflection has no way to hide the ones that do not apply.

**Scalability.** 300 falling balls cost about 0.2 ms a step, sync included, on this machine. The cost that grows worst is not Box3D's; it is the sync around it:

- Every step walks every entity with a Body 3D or Collider 3D, recomputes its world transform up its parent chain, and compares settings, collider, transform and velocities with the copy from the last step. There is no change tracking in the world, so the physics polls. At tens of thousands of static colliders, that walk will cost more than the step.
- Writing back sorts moved bodies by hierarchy depth, so a child is written after its parent. That is a sort and a parent walk per moved body each step.
- Any change to a body's settings or collider destroys and remakes the body (it loses its sleep state and contacts restart). Fine for editing, wrong for gameplay that tweaks damping every frame.

**Large worlds, honestly.** The physics is ready; the engine is not. `FVector` is float, so an entity 1,000 km out sits on an 8 cm grid. `ShiftOrigin` works and is tested, but nothing in the engine calls it: there is no world-origin shift that moves entities, cameras and every subsystem together (that is 5.6, which 5.7 was meant to follow). Until then, "large worlds" means "the physics will not be the part that breaks".

## Shortcuts and workarounds

All are rows in [Backlog](../Backlog.md).

- Meshes and height maps load on the game thread, in the step that first needs them, through a small interface (`IPhysics3DAssets`) the application supplies. Loaded shapes are kept per physics world, by asset, and never freed while it lives.
- Entity numbers ride in Box3D's user-data pointers, as in 2D.
- Contacts report the first point of the first manifold only.
- Scale changes convex hulls only; other shapes ignore it.
- A height field is always static, whatever its Body 3D says (with a warning).
- 3D debug lines need a 3D scene: a frame without meshes now starts one when it has `Line3D` shapes. In the editor, they are drawn by the 2D overlay, without depth.
- The editor's edit world has no physics, so it draws a height field as its bounds and a convex hull not at all.
- Box3D's own sources warn under GCC (`-Wmaybe-uninitialized`, false positives); that one warning is off for the Box3D target only.

## What in the architecture helped

- **Subsystems and tick groups.** `MSubsystem` with `OnFixedUpdate` in `ETickGroup::Physics` was the whole integration contract. Gameplay before, results after, events after the step: no new mechanism needed.
- **The 2D module as a template.** Physics2D already solved the hard questions (who owns the transform, when events fire, what a destroyed entity hears, deterministic job-system tasks). Mirroring it made 3D predictable, and both feel the same to a user.
- **Reflection.** `MSTRUCT`/`MPROPERTY` on the components gave Details editing, saving and tooltips for free, including asset pickers filtered to meshes and textures.
- **`TBehaviorEvent`.** Bindings that die with their behavior made the touch events safe with no extra code.
- **The job system's shape.** `Start`/`Wait` mapped one-to-one onto Box3D's `enqueueTask`/`finishTask`, and determinism held.

## What got in the way

- **Module layering for assets.** Asset loading (glTF, PNG) lives in the Engine module, next to the renderer. A runtime module below Engine cannot read a mesh, so the physics needs an interface and the application needs glue. A small, renderer-free asset-reading layer would remove both.
- **No change tracking in the world.** The sync is a per-step diff of copied component values. It is simple and correct, and it is the scaling ceiling of both physics modules.
- **Debug drawing assumed 2D.** Shapes were points on the scene's plane; the 3D scene only started when there were meshes; the editor's overlay draws in screen space. A `Line3D` kind was enough for now, but debug drawing should be a pass of the 3D renderer with depth.
- **Everything registers in `MApplication`.** Each new runtime module means edits in four places in one file (components, debug categories, the subsystem, an owner for its helpers), plus the list of reserved names. A module-level registration hook would keep modules self-contained. Every world now also runs both physics subsystems, used or not; it is cheap when empty, but a scene should opt in.
- **Reflection has no edit conditions or units.** One collider struct for five shapes, units written in tooltips.
- **Float transforms.** Covered above: the physics' doubles stop at the engine boundary.

## What to change first

1. **Finish 5.6: double-precision world positions and an engine-wide origin shift.** Without it, 3D physics in large worlds is half done, and `ShiftOrigin` has no caller.
2. **Change tracking in the world** (dirty flags or component observers for transforms and physics components). It removes the per-step diff in both physics modules, makes "remake the body on any change" unnecessary, and lifts the scaling ceiling.
3. **Collision assets loaded with the scene, on workers, shared and reference-counted,** from a renderer-free asset layer. It removes the game-thread hitch, the interface glue, and lets the editor draw hulls and height fields without physics.
4. **3D debug drawing as a depth-tested pass of the renderer,** used by both the game and the editor's view.
5. **Module self-registration and per-scene subsystems,** so a module registers its components, debug categories and subsystem itself, and a 2D game does not run a 3D physics world.

After those: edit conditions in reflection (or one component per shape), more joint types, collision layers, and a 3D sample that drives a rover over the Outpost terrain.
