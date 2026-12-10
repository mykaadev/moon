# 11. Adding a Test Bench Scene

**Guide 11 of 13** · Previous: [10. Testing and Profiling](10-TestingAndProfiling.md) · Next: [12. Driving the Editor from a Script](12-DrivingTheEditorFromAScript.md)

You will add a scene to the Sandbox, the engine's test bench, give it a load and a benchmark, and keep its picture with a golden image.

You need: the engine built (guide 1) and the Sandbox project (`Projects/Sandbox`).

## 1. Make the scene

Each feature has a folder, and each scene a folder of its own inside it:

```
Projects/Sandbox/Content/Scenes/Shadows/MovingCasters/MovingCasters.scene
```

Make the scene in the Sandbox editor and save it there, or copy a scene folder and give the copy new ids. The scene menu (Tab in the game) and the command line find it by this layout, so no code names it:

```sh
Sandbox -Open=Shadows/MovingCasters
```

A scene shows one feature alone. Write what it shows in its World Settings' `Notes`.

## 2. Give it a load

The load lives in the scene, on entities, as behaviors. A **Stress Grid** places copies of a mesh; its settings add movement, churn, mesh swaps, lights and bodies:

```toml
[Components.StressGrid]
Mesh = "08021b42-dda3-4325-8dfa-a3a978b69d34"
Count = 2500
Size = 10000.0
Moving = 500
```

A **Sound Swarm** or a **Name Tag Load** beside the grid adds sounds or name tags over its copies. A **Camera Path** on the camera flies it in a straight line while a benchmark measures. A **View Tour** runs console commands in turn, such as `show lod`. `Projects/Sandbox/README.md` lists every setting. Push the feature hard: thousands of entities where the count matters.

## 3. Measure it

Every scene is measured with no extra work:

```sh
Sandbox -Offscreen -BenchmarkScenes=5 -Only=MovingCasters
```

Each scene runs in a program of its own without a window: it waits for the assets, warms up for two seconds, then measures five seconds of game time. The report goes to `Projects/Sandbox/Saved/Benchmarks/<time>/Report.md`. Add `-Compare="Saved/Benchmarks/<an earlier time>"` to see each scene's change in frame time. Every run first times cooking the Sandbox's models, and runs `Assets/Loading` a second time from the models' sources.

## 4. Keep its picture

When the picture matters, add a golden image: a `.toml` in `Projects/Sandbox/Tests/Golden/` that names the scene's asset id and a frame:

```toml
[Golden]
Scene = "e8fdc7f7-f7fc-4782-b4e4-36786c70a063"
Frames = 20
Width = 640
Height = 360
```

Run the Sandbox tests once; the first run fails and saves the frame. Look at it, copy it beside the `.toml` with the same name and `.png`, and the tests compare every later run against it.

Stress scenes keep their picture too. A golden run holds the game's clock until the assets the scene asked for have loaded, then moves by one fixed step a frame, so bobbing copies, bodies, toppling stacks and tags land in the same place on every run.

To show the scene from another place than its camera, add a second camera with `Priority = -1` and pick it in the test:

```toml
Exec = "camera Edge Camera"
```

## Next

- How the benchmark runs and what its report holds: [Profiling](../Reference/Profiling.md#benchmarks).
- What each speed technique buys: [Performance](../Reference/Performance.md).
