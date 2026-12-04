# Gameplay: report on making a 3D game with the engine

Outpost is now playable: a six-wheeled rover on wheel joints, a chase camera with collision, a photo mode, a HUD with a compass, crates to push into the hangar bay, an autopilot, a benchmark, a crate stress test and four tests. It is about 2,300 lines of C++ and 44 prefab files. This is how building it felt, as the gameplay programmer, on 2026-12-04.

## The short version

The core loop of the engine is good: behaviors, subsystems, reflection on private members, prefabs as text, input actions and the widget file all did what they promised, and the tests run a whole rover over 62 seconds of game time in a tenth of a second. What hurt was everything a 3D game needs that a 2D game never asked for. Collision cannot be authored with a mesh. A collider is one shape. The renderer does not tell game code how the 3D view looks. Two Box3D paths that no test had reached crashed or failed on the first real assets. Each of those cost more time than the rover itself.

## What helped

**Behaviors and tick groups.** The rover is one behavior, `MRoverController`, that reads input or takes controls from code and writes six `FWheel3DComponent`s each fixed step. The chase camera and photo mode are two behaviors on one camera entity, both in the `Late` group so they see where the rover ended up after the physics. Switching between them is `SetEnabled` on each and two input contexts. `OnEnable` lets photo mode pick up the camera's current heading, so the switch does not jump. Nothing here needed a workaround.

**A subsystem for the job.** `MCargoDelivery` sits in `PostPhysics`, recounts the cargo with `World.Each<FCargoComponent>` and runs the clock. The bay's behavior hears `OnTouchBegin` from its sensor and asks the subsystem to deliver. A crate counts once because the flag lives on the crate, not in the bay. It was small and it stayed small.

**Reflection on private members.** Every tuning number (top speed, torques, steering at speed, swing rate, the autopilot's turn speed) is a private `MPROPERTY` with a clamp. The prefab files hold the values, so tuning the rover meant editing a TOML file and running again, with no rebuild. That was the fastest loop in the whole project.

**Prefabs as plain text.** All 44 prefab files were written by a throwaway script, including the hangar's arch, which is four boxes placed by trigonometry. Hand-editing `[Components.Wheel3D]` and seeing it in the next run is the right level of friction. The nested crate prefab inside the prop physics prefab just worked.

**The physics, where it is tested.** Wheel joints with motors, suspension and steering gave a believable lunar rover with little code. Under Moon gravity it floats over bumps, slides wide in turns and takes a while to stop. `CastSphere` with an ignored entity made the camera's collision a few lines. The fixed-step blend, with `bTeleport` to skip it, kept the camera smooth without effort. Height fields from a 16-bit PNG worked the first time.

**Input actions.** Axis1D with `Negate` gave throttle and steering on keys, triggers and stick in one file. The per-frame `WasActionPressed` against the fixed-step `GetAxis` split is documented and was right for Reset and photo mode. `FWidgetKeys` put the bindings into the HUD's hints with no code.

**Headless tests.** `MWorld::Create()`, `MPhysics3D`, the prefab library and the project's content give a real rover on a flat slab in a test. Four tests (driving, delivery, the full autopilot route, reset from upside down) run in 0.13 s. They caught the autopilot circling a waypoint forever, which the Moon's grip causes at cruise speed, and two wrong expectations of mine.

**The benchmark as a camera.** `-Benchmark` takes exactly one fixed step a frame, so `-ExitAfterFrames=3120` is exactly 52 seconds into the route. That made screenshots reproducible, which offscreen real-time runs at 3,500 frames a second are not.

## What got in the way

**1. Collision cannot be authored with the mesh (the biggest cost).** The level designer places meshes; the game needs bodies on them. There is nowhere to say "a crate is a dynamic box of 130 kg" once, so I built `FOutpostSetup::AddPropPhysics`: a `PropPhysics` prefab whose children are templates, matched to scene entities by the mesh they show, whose Body 3D, Collider 3D and Cargo are copied over at start, with parts under a template copied as children. It works and the contract is in the README, but it is a second scene graph that the level designer cannot see in the editor. Edit the hangar's mesh and its walls silently no longer fit.

**2. One collider per entity.** The hangar is an arch: four rotated boxes for the shell, two low walls, a back wall, a floor, an apron and a ramp. That is ten child entities whose only job is to hold a shape. The landing pad's octagon is two boxes, one turned 45°. The habitat, masts, solar arrays, dish and lander are each one convex hull of the whole mesh, so the rover bumps into the air between a light mast's legs.

**3. Box3D paths that only a real game reaches.** Two crashes and failures came from the first real assets, not from my code:

- Every convex hull failed ("its points lie on a plane"). `MaxHullCorners` was 64, and Box3D keeps at most 255 half edges; a rounded hull of 64 corners has about 370. The engine test used a cube. I fixed it in `MPhysics3D::FindHull`: 40 corners, halved on failure. I added a 2,000-point sphere test.
- The benchmark died with SIGILL: Box3D asserts when a sensor (the hangar bay) overlaps a height field (the terrain). I fixed it by keeping height fields out of sensor events, with a test that puts a sensor over a field.

Earlier in this task, a third bug: changing `MaxMotorTorque` every step (the way a vehicle brakes) re-created the wheel joint and reset the suspension. That is fixed and tested too.

**4. The renderer keeps only the 2D view.** `MRenderer::GetCamera()` is the 2D camera, which for a 3D scene is the top-down default. So my first compass said "north" whatever the rover did, and the bay marker projected through the wrong view. `MOutpostGame::MakeView` now rebuilds the perspective from the view camera's transform and field of view. It is not blended, so the marker can lag the picture by a fraction of a step.

**5. The HUD cannot follow the world.** A widget file places nodes on the screen; it cannot place one at a world point or scroll a strip. `SUIPainter` has rectangles, images and text, but no lines. The compass (ticks, letters, marks that clamp to the edge, labels that step apart when the base and the bay line up) and the marker over the bay are 160 lines of hand layout in `SOutpostHud`. The messages are worded in code, as Moon Miner's are.

**6. Settings the game may not point to.** The engine supports a project `StartupData`, but `Outpost.project` was not mine to edit. So `FOutpostSetup::FindSettings` looks through every prefab for the one whose root has the Outpost Game component. It is clean enough and has no ids in code, but it loads every prefab at start. The scene also has no Player Start (the origin holds the habitat), so the settings carry a Fallback Start.

**7. No lists in reflection.** The autopilot route is a prefab whose children are waypoints, sorted by name (`Waypoint 01` …). It is fine to edit in a prefab editor, but it is a workaround for `TArray<FVector>`.

**8. Exposure and the black sky.** The scene's camera adapts between EV 8 and 16. With half the picture black sky and the ground lit at a grazing dawn angle, the meter brightens until the sunlit rover clips to white; at a floor of EV 13 the ground goes black. The chase camera keeps its own range (9.5 to 16) instead of copying the scene's. The real fix is metering that ignores the sky, or a histogram (already in the Backlog).

**9. First-step hitches.** Hulls and height maps load on the game thread in the first physics step: about 200 ms at start here, mostly the 17,000-vertex habitat. A game that streams props would feel it every time.

**10. Iteration speed.** Content changes (prefab tuning, input, the HUD file) need no build and take seconds. Code changes take 2 to 4 minutes on this shared machine, mostly linking the game, the editor, the CLI and the tests every time. The first build took 24 minutes. A new `Tests/` folder was invisible until CMake reconfigured, because the folder is checked at configure time. The game's console cannot run editor commands such as `property.set`, so to check a crate in the real hangar I edited a scene file by hand and put it back.

**Smaller ones:** `CastSphere` ignores one entity, not the rover's wheels. There is no mouse look; photo mode turns with the arrows and the right stick. `MotorSpeed` is in degrees per second while gameplay thinks in cm/s, so the controller keeps `DegreesPerCentimeter` per wheel. `World.Find("Player Start")` scans the world.

## Scalability

The physics scales well and the drawing does not yet. On an RTX 4060 in Development, the base alone runs at 2,400 frames per second. With `-Crates=1000` it runs at 189 fps: physics 0.41 ms, present 4.6 ms. With `-Crates=4000` it runs at 47 fps: physics 2.3 ms, render 0.7 ms, present 18.3 ms. Each crate is 1,892 triangles in four materials, with no level of detail, so 4,000 crates are 7.6 million triangles. Gameplay code is negligible: the rover, camera and job together are under 0.1 ms.

## Feel

The rover feels lunar, which is what the brief asked for, and is honest about it. It reaches top speed (18 km/h) in about 3.5 s because grip, not torque, is the limit. Above walking pace it understeers, and it rolls on long after the throttle is off. Hitting a crate at speed sends it tumbling, which is fun once and annoying the third time. Steering that narrows with speed and the rear wheels that steer against the front ones keep it controllable. The chase camera swings round behind the rover a beat late, which sells the slide. Reset puts it back on its wheels facing the same way. The things I would tune next: a little more rolling resistance, so the rover stops pushing a crate when you let go, and a camera that pulls back with speed.

## What I would change first

1. **Collision with the mesh, and several shapes per collider.** Let a mesh asset (or a prefab per prop) carry its bodies and shapes, compound included, so a placed crate is a crate. That removes `AddPropPhysics`, the ten hangar part entities and the hull-of-everything compromise. Every 3D game will hit this on day one.
2. **Test the physics against real assets.** Two of the three engine bugs I hit were limits of Box3D that unit tests with cubes cannot see. An engine test that builds a collider from every mesh in the sample projects, with a sensor over every height field, would have caught both before a game did.
3. **Give game code the 3D view, and let the HUD follow the world.** Keep the last frame's `FCameraView` for 3D, and add widget nodes anchored to a world point plus lines in `SUIPainter`. That turns `MakeView` and most of `SOutpostHud` into data.
4. **Typed game settings and lists in reflection.** A game-owned settings asset that the project names, and `TArray` properties, would remove the prefab scan, the route-as-children trick and the fallback start.
5. **Faster code iteration.** Link only what changed (the game target alone when only game code changed), and find test folders at build time. A 3-minute loop for a one-line behavior change is the main reason tuning moved into prefab files.

## After integration

The level designer's final scene was merged in, with sun shadows and bloom. Then I made one integration pass. The scene had moved on from what the game assumed, and four things were broken in the shipped build, which no test could see: all my tests ran on a flat slab.

- **The autopilot stopped at a solar array.** The route was made for the old layout, and the solar field now stands where it ran. The new route goes along the survey track from the Player Start and round the north end of the solar field. It passes the habitat and its airlock, then the hangar door, and comes back past the tank racks to the pad track. It is about 120 m, with a lap of 46 s.
- **The scene's crates were not cargo** (the HUD said `CARGO 0 / 0`). The level designer's `Crate Stack` prefab now carries the Cargo component, so every stack placed in the scene counts. The stack that stands in the hangar from the start is now stock: the bay's touches in the first step take its Cargo away. Without that rule, the job would have started at 4 of 12.
- **The hangar had no delivery bay.** This one I did not expect. The setup log said "Gave 0 props and buildings of the scene their physics". Every structure now had its own colliders, so the prop-physics step skipped all of them, the hangar included, and the hangar's template also held the bay's sensor. The bay is now its own prefab, `Prefabs/Hangar/HangarBay`, placed in the scene under the hangar. It holds the sensor, plus the floor, apron and ramp that the hangar mesh shows and the scene's walls leave out. That is one new object file in the scene; none of the level designer's files changed.
- **The rover could not turn tightly.** Every wheel motor ran at the same speed, so in a turn the wheels fought each other, and the rover ploughed through a circle of about 9.5 m. The autopilot orbited a waypoint for a minute. Each motor now runs at the speed of its own wheel's arc, like an electronic differential. The autopilot also slows for the corner at the next waypoint 12 m before it, and brakes whenever it is over the speed it wants. Before, it held a band of 75 cm/s above that speed, which is where it circled.

This pass also removed `AddPropPhysics`, the `PropPhysics` and `FuelTank` prefabs, and the gravity fallback; the scene now provides all three. Of the fallbacks, only the Player Start one is left, at the origin, which is open ground in this layout. That settles point 1 of "What got in the way": collision now lives where the level designer can see it.

The pass also changed my view of the tests. The flat-slab tests passed throughout, while the game was broken in four places. The tests now load the shipped scene, with the real height field and hulls read from the content. One test checks that every structure collides, on itself or on its children but never both. One checks the scene's cargo, stock and bay. One drives the autopilot once round the real base and fails if anything makes the rover back out. That last one first failed on a light mast, and the first waypoint moved because of it. A sample whose content is still changing needs its tests to load that content, not a stand-in for it. The tests' asset reader is a copy of the engine's private one, which is in the Backlog.

The exposure changed too: after the merge, the old chase-camera settings made the sunlit ground clip to white. Earlier, in point 8, the screenshot was dark; with the sky now left out of the meter and shadows in the frame, one stop of compensation (−1 EV) on the chase camera fixes it. Performance moved as well: the finished scene, with 21,000 scattered rocks and shadows, runs at about 120 frames per second here (8.2 ms a frame), against 2,400 for the bare base before. The rocks are the cost: with `-Rocks=0` it runs at about 430.
