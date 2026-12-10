# Profiling with Insights

**Insights** is the engine's profiler. Every Debug and Development program records its last 600 frames: how long each took, the timed **zones** inside it, **counters** such as the number of entities, and the log lines written. Insights shows them as a frame graph and a timeline, live or from a saved file.

![Insights in the editor while Moon Miner plays](../Images/Reference-Profiling.png)

## Opening it

| Where | How |
| --- | --- |
| the editor | **Window → Debug → Insights**: a tab like any panel |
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

The GPU track nests the 3D work under `GPU.Scene`: `GPU.Culling`, `GPU.Shadows` with one zone per cascade (`GPU.Shadows.0` to `GPU.Shadows.3`) and `GPU.Shadows.Copy` (the kept far map copied into the shared one), `GPU.Meshes` with `GPU.Meshes.Occlusion` (the depth pyramid and the second culling pass) between its two passes, `GPU.Exposure`, `GPU.Bloom` and `GPU.Outline.Mask` (tools only), then `GPU.Tonemap` in the target's drawing with `GPU.Outline` inside it. A frame times at most 256 GPU zones; past that the log warns once and the rest are left out.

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

Every frame moves the game and the drawing (exposure, the kept shadow cascade) on by exactly one fixed step, so each machine plays the same frames, and VSync is off. First the run waits, up to a minute, until `Application.IsLoading()` says nothing loads any more (textures, meshes, terrain chunks), counted from before the scene opens, with the game's clock standing still from the second frame (the first one runs, so it can ask for its assets), so the measured frames draw the whole scene and work that follows game time or fixed steps starts from the same state; then two seconds warm up. Neither is counted. A wait that gives up still measures, but the report says `AssetsLoaded = false` and the program exits with code 1. The game sees the benchmark through `Application.GetBenchmark()`: it plays its scripted run, such as an autopilot, and adds notes with `AddNote`.

The report is a TOML file among the user's benchmarks, or at `-BenchmarkReport=File`. It holds frames per second, the slowest one percent, entities and sounds, how long the run waited for the assets (`AssetWaitSeconds`) and whether they loaded, the game's notes, and for each part of a frame (`Frame`, `FixedSteps`, `Update`, `Render`, `Present`) the average, median, 95th and 99th percentile and the slowest. Debug and Development builds also save the last frames beside it as an `.mtrace` file, for Insights, and add a `[Traced]` table: the median of each GPU zone (summed in a frame) and each counter (its last value in a frame) over those frames, so GPU time and triangle counts compare without opening Insights:

```toml
[Traced]
"GPU.Frame" = 0.477
"GPU.Shadows" = 0.204
"Render.Occluded" = 118.000
"Render.Triangles" = 62832.000
```

`Engine/CMake/CheckBenchmarkReport.cmake` runs a one-second benchmark of a scene and fails when one `[Traced]` value is below a minimum; `SandboxGame.OcclusionHides` uses it. `MBenchmark::ReadReport` reads a report back into an `FBenchmarkReport`, the same struct `WriteReport` writes.

The Sandbox measures every one of its scenes, each in a program of its own without a window, and writes one report, `Report.md`, with each scene's report and trace beside it under `Projects/Sandbox/Saved/Benchmarks/<time>/`. Start it with `-Offscreen`: this program only waits on the scenes' programs and opens no scene itself:

```sh
Sandbox -Offscreen -BenchmarkScenes=5 -Only=Shadows -Compare="Saved/Benchmarks/2026-12-08 02-38-02"
```

`-Only` keeps the scenes whose path holds its text, and fails when none does; `-Compare` names an earlier run's folder from the project's folder, adds each scene's change in frame time from it and logs it, and fails when the folder holds no reports. A scene fails when its program fails, measured a scene still loading, or runs far past its time, which stops it. Each row also shows the most sounds playing and the seconds the scene waited for its assets.

When `Assets/Loading` is among its scenes, the run first cooks every model of the project from nothing into a folder of its own, and puts the time, the models and their sizes before and after in the report's heading; then it brings the project's cooked files up to date, so every scene loads as a game does. `Assets/Loading`, one of every model, runs twice: from the cooked files, and again as `Assets/Loading (sources)` with `-NoCooked`, reading each model from its `.glb`. Their asset waits compare the two loads.

Every game's tests include a one-second benchmark. A note records what the game made, not what was asked: Outpost's `Crates` note is the number of crates it dropped, at most the game settings' Max Crates.

The Sandbox's scenes carry their load with them as behaviors; `Projects/Sandbox/README.md` lists the behaviors and the scenes.

## How it records

The recorder, `FTrace`, is one service for the whole program, like the log. It keeps the frame being recorded and the last 600 finished ones:

```
any thread                          FTrace
ENGINE_TRACE_SCOPE ─ begin: push name + start time on the thread's own stack
                   └ end:   pop ─▶ lock ─▶ add a zone to the current frame
ENGINE_TRACE_COUNTER ─────────────▶ lock ─▶ add (name, value)
log line ─────────────────────────▶ lock ─▶ add the message
ENGINE_TRACE_FRAME (thread 0) ────▶ close the frame ─▶ kept frames (600, oldest dropped)
```

- **A zone** is a name, a start, an end, its nesting depth and its thread. The open zones live on a stack of 64 per thread, with no lock; only the finished zone takes the lock, once. Threads get numbers in the order they first time something, the frame's own thread being 0.
- **Names** are string literals, stored as pointers, so recording copies no text. A saved trace copies them into the file.
- **Channels** (CPU, Counters, Log, GPU) are bits; an off channel costs one check, and an open zone still nests so its children keep their depth.
- **Timers** are worked out when Insights shows a frame, not while recording: a zone's exclusive time is its time minus that of the zones one level deeper inside it on the same thread.
- **Log lines** written before the first frame, such as loading, go into the first one.

**GPU zones.** The renderer writes a timestamp before and after each GPU zone, at most 512 a frame (256 zones). It reads them when that frame's slot comes round again, two frames later, turns GPU ticks into the trace's clock (matched to the CPU's clock when the device can calibrate them, otherwise starting at the frame's submit) and adds the zones to the frame they belong to, which has usually ended by then. Counters read back from the GPU, such as `Render.Triangles`, also arrive two frames late.

| Gives | Costs |
| --- | --- |
| always on in Debug and Development at little cost: one lock per finished zone or counter, no text copied, nothing written to disk | every thread shares one lock, so thousands of tiny zones on many workers wait on each other: time a job, not each item in it; frames older than 600 are gone unless saved; Shipping builds compile the macros out, so a Shipping frame cannot be traced |

The Timeline shows every zone by thread; the **Trace channels** switch what is kept.

**Sharing frames.** A program with Insights on screen writes a `Listening` file in `Traces/Live` once a second, with the channels it wants. Every other Debug or Development program checks that file's change stamp each second (a stamp seen for the first time may be an old file, so only a change counts); while it changes, each writes its newest 300 frames to its own live file on a worker and swaps the file in whole. A live file unchanged for 3 seconds is no longer shown as live, and the listener removes one unchanged for 30 seconds, which clears what a killed program left behind.

## Reading a frame

Start from a red bar. In Details, the budget bar shows which zones filled the frame. Then:

- a long `Present` means the program waited for the display (VSync), not that it worked;
- a high `Application.FixedSteps` means the frame ran several fixed steps to catch up after a slow one;
- **40 frames** in Timers shows whether a zone is always slow or only sometimes.

## Next

[Guide 10](../Guides/10-TestingAndProfiling.md) times a piece of game code and finds a hitch. [Performance](Performance.md) lists every technique the engine uses to run fast, and its catch.
