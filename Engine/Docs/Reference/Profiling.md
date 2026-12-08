# Profiling with Insights

**Insights** is the engine's profiler. Every Debug and Development program records its last 600 frames: how long each took, the timed **zones** inside it, **counters** such as the number of entities, and the log lines written. Insights shows them as a frame graph and a timeline, live or from a saved file.

![Insights in the editor while Moon Miner plays](../Images/Reference-Profiling.png)

## Opening it

| Where | How |
| --- | --- |
| the editor | **Insights** in the menu bar, or **Tools → Insights**: a tab like any panel |
| a game | F1 shows the developer panels; **Window → Insights** |
| on its own | `Engine/Binaries/Development/Insights`, or `-Trace=<file>` to open a saved trace |

## The panel

| Part | Does |
| --- | --- |
| **Sessions** | this program, other running programs (live), and the saved traces; a click shows one |
| **Trace channels** | what is recorded: **CPU** zones, **Counters**, **Log** and **GPU** zones. Frames are always recorded |
| **Frames** | one bar per frame, green under 8.3 ms, amber over budget, red for a hitch over 16.7 ms; a click selects a frame |
| Timeline | the selected frame's zones, one track per thread, and a **GPU** track: `GPU.Draw`, `GPU.UI` and `GPU.Copy` show how long the graphics card took for the frame, which it does just after the frame ends. **−** and **+** or Ctrl and the wheel zoom, **◀ ▶** pan, **Fit Frame** shows it whole; a click selects a zone |
| **Timers** | time per zone name for **This frame**, or merged over **40 frames**: count, inclusive, exclusive, average, max |
| **Counters** | each counter over the shown frames, as a small graph |
| **Log** | the log lines, with the frame each one came in |
| Details | the selected frame's facts and its budget bar, or the selected zone's path, children and hints |

**Stop Recording** freezes the view so you can look around; **Record** follows the newest frame again. **Next Hitch ›** jumps to the next red bar.

## Measuring your own code

```cpp
void MRockField::Spawn()
{
    ENGINE_TRACE_SCOPE("RockField.Spawn");                    // times the rest of this scope
    ...
    ENGINE_TRACE_COUNTER("RockField.Rocks", Rocks.Num());     // one value per frame
}
```

Names are string literals, written `Area.What`. Zones nest: a zone inside another shows under it in the timeline, and its time counts as the parent's inclusive time but not its exclusive time. Shipping builds compile both macros out.

The engine's own zones include `Update`, `World.Update`, `Render`, `UI` and `Present`. Inside a frame's drawing, `Render.WaitForGpu` is the wait for the GPU to finish the frame two before, `Render.Record` writes the GPU's commands, `Render.Upload` copies a 3D scene's changed meshes to the GPU, `Render.Draws` lays out its draws, and `Render.Acquire`, `Render.Submit` and `Render.QueuePresent` hand the frame to the GPU and the window.

Its counters include `Application.FixedSteps`, `World.Entities`, `Render.GpuDraws` (every draw the GPU runs: sprites, meshes per view and cascade, bloom passes, tonemaps), `Render.CascadesDrawn` (shadow cascades drawn this frame), `Render.ShadowRegionsDrawn` (regions of the far cascades' kept maps drawn again, 64 to a map, summed over the views; 0 while no still caster under them changes), `Render.ShadowMovingCasters` (casters moving lately, drawn over the kept maps each frame, summed over the views), `Render.Meshes` (the runs of triangles of the placed meshes, one per material and level of detail, summed over the views), `Render.Scenes.Empty` (3D scenes with no meshes, which skip lighting), `Render.InstancesUploaded` (kept meshes sent to the renderer this frame: what changed, what moves, what stopped), `Render.Triangles` and `Render.ShadowTriangles` (the triangles culling let through for the cameras and for the shadow cascades, read back two frames late), `Render.ShadowDraws` (the shadow cascades' draws that had a copy, also two frames late), `Render.Occluded` (runs of meshes in a camera's view, not drawn as seen last frame, that occlusion culling hid, also two frames late), `Render.Sprites` and `Render.SpriteBatches`.

The GPU track nests the 3D work under `GPU.Scene`: `GPU.Culling`, `GPU.Shadows` with one zone per cascade (`GPU.Shadows.0` to `GPU.Shadows.3`) and `GPU.Shadows.Copy` (the kept far map copied into the shared one), `GPU.Meshes` with `GPU.Meshes.Occlusion` (the depth pyramid and the second culling pass) between its two passes, `GPU.Exposure` and `GPU.Bloom`, then `GPU.Tonemap` in the target's drawing. A frame times at most 256 GPU zones; past that the log warns once and the rest are left out.

## Saving and sharing

| Console command | Does |
| --- | --- |
| `trace.save` | saves the shown frames as an `.mtrace` file in the traces folder |
| `trace.open <file>` | shows a saved trace: a path, or a name in the traces folder |
| `trace.export` | writes the shown frames as Chrome trace JSON, for `chrome://tracing` and Perfetto |
| `trace.live` | shows this program's frames again |

The traces folder is `<user data>/Engine/Traces` (`~/.local/share/Engine/Traces` on Linux). The toolbar's **Open Trace…**, save and export buttons do the same.

## Watching another program

While an Insights panel is on screen, it asks the other Debug and Development programs on the machine to share their frames. They then write their newest 300 frames, with the channels you chose, into `Traces/Live` about once a second, and appear under **Sessions** as live. When no one listens for a few seconds, they stop and remove their files. So the standalone viewer, or the editor's Insights tab, can watch a game running in its own window.

## Benchmarks

`-Benchmark=Seconds` measures a game for that much game time, 30 seconds by default, and quits:

```sh
MyGame -Benchmark=60 -Offscreen
```

Every frame moves the game and the drawing (exposure, the kept shadow cascade) on by exactly one fixed step, so each machine plays the same frames, and VSync is off. First the run waits for the scene's assets, up to a minute, with the game's clock standing still, so the measured frames draw the whole scene and work that follows game time or fixed steps starts from the same state; then two seconds warm up. Neither is counted. A wait that gives up still measures, but the report says `AssetsLoaded = false` and the program exits with code 1. The game sees the benchmark through `Application.GetBenchmark()`: it plays its scripted run, such as an autopilot, and adds notes with `AddNote`.

The report is a TOML file among the user's benchmarks, or at `-BenchmarkReport=File`. It holds frames per second, the slowest one percent, entities and sounds, how long the run waited for the assets (`AssetWaitSeconds`) and whether they loaded, the game's notes, and for each part of a frame (`Frame`, `FixedSteps`, `Update`, `Render`, `Present`) the average, median, 95th and 99th percentile and the slowest. Debug and Development builds also save the last frames beside it as an `.mtrace` file, for Insights. `MBenchmark::ReadReport` reads a report back into an `FBenchmarkReport`, the same struct `WriteReport` writes.

The Sandbox measures every one of its scenes, each in a program of its own without a window, and writes one report, `Report.md`, with each scene's report and trace beside it under `Projects/Sandbox/Saved/Benchmarks/<time>/`. Start it with `-Offscreen`: this program only waits on the scenes' programs and opens no scene itself:

```sh
Sandbox -Offscreen -BenchmarkScenes=5 -Only=Shadows -Compare="Saved/Benchmarks/2026-12-08 02-38-02"
```

`-Only` keeps the scenes whose path holds its text, and fails when none does; `-Compare` names an earlier run's folder from the project's folder, adds each scene's change in frame time from it and logs it, and fails when the folder holds no reports. A scene fails when its program fails, measured a scene still loading, or runs far past its time, which stops it. Each row also shows the most sounds playing and the seconds the scene waited for its assets.

Every game's tests include a one-second benchmark. The Sandbox's load scenes carry their load with them: a **Stress Grid** on an entity places `Count` copies of a mesh in a square grid ahead of it, and can bob `Moving` of them, replace `Churn` of them each frame, change the mesh of `Swaps` of them each frame (to the next of `Mesh`, `AlternateMesh` and `AccentMesh`) and hang `Lights` point lights over them. `Loops` copies of `LoopSound` play at once, `Shots` copies each frame play `ShotSound` at their place, and `Tags` copies carry a name tag that the game draws every frame. `Levels` stacks copies on top of each other, and `Bodies` gives each a dynamic `Body2D` square or a `Body3D` shaped by its mesh, sent off at `BodySpeed` in a direction that turns from copy to copy. A **Camera Path** on the camera flies it at a steady `Velocity` each fixed step, only while a benchmark measures, so every run sees the same frames. A **View Tour** runs its `Commands` in turn, `Seconds` of game time apart, and starts again after the last; `Views/ViewTour` shows every debug view mode this way:

```toml
[Components.StressGrid]
Mesh = "08021b42-dda3-4325-8dfa-a3a978b69d34"
Count = 10000
Size = 40000.0
```

`CullingAndLod/CrateField` is 10,000 crates and pillars in a 400 m grid with 1,000 ten-sphere meshes among them; `OcclusionWall` hides the same field behind a wall. `Physics3D/CrateStacks` topples 200 stacks of ten crates, `Physics2D/BouncingCrates` keeps 3,000 crates bumping in a walled square, `TerrainAndScatter/ScatterField` is a 400 m terrain with about 12,000 scattered rocks, `Assets/MeshSwap` changes the meshes of 600 of 6,000 copies each frame, `Audio/SoundSwarm` plays a few hundred sounds at once, `UI/NameTags` draws 2,500 name tags, and `Input/Square`, a scene without a camera, moves the square. A note records what the game made, not what was asked: Outpost's `Crates` note is the number of crates it dropped, at most the game settings' Max Crates.

## Reading a frame

Start from a red bar. In Details, the budget bar shows which zones filled the frame. Then:

- a long `Present` means the program waited for the display (VSync), not that it worked;
- a high `Application.FixedSteps` means the frame ran several fixed steps to catch up after a slow one;
- **40 frames** in Timers shows whether a zone is always slow or only sometimes.

## Next

[Guide 10](../Guides/10-TestingAndProfiling.md) times a piece of game code and finds a hitch. [Performance](Performance.md) lists every technique the engine uses to run fast, and its catch.
