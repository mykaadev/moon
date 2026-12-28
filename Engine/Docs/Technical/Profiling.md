# Profiling

When your game is slow, do not guess the cause. Measure it. `moon` records how long each part of a frame takes, and the **Insights** panel shows the result.

## Before you measure

1. Build in **Development**. A Debug build is slow for reasons that are not in your game, and a Shipping build cannot record.
2. Start the game with `-r.VSync=false`. VSync makes each frame wait for the display, which hides the true time.
3. Go to the place in the game that is slow.

A frame must take less than 16.7 ms for 60 frames in each second, or 8.3 ms for 120. Look at milliseconds, because you can add and compare them.

## Find the slow part

### 1. Look at the frame times

Press `` ` `` to open the command bar and type `stat unit`. The game shows these times:

| Line | Time for |
| --- | --- |
| Frame | The full frame |
| Game | Your gameplay code, the world and physics |
| Render | The preparation of the picture |
| UI | The tool panels |

The line **Steps** shows how many fixed steps the frame ran, and the most that one frame can run.

Type `stat none` to hide them. `stat fps` shows only the frame rate and the time of a frame.

### 2. Open Insights

1. In a game, press `F1` to show the developer menu. The editor always shows its menu.
2. Select **Window > Debug > Insights**.

The graph at the top has one bar for each frame. A red bar is a hitch: a frame that took more than 16.7 ms.

3. Click a red bar, or **Next Hitch**, to stop at a slow frame.
4. Look at the timeline. It has one row for each thread, and one for the GPU. A wide block is slow.
5. Click a block to see its name and its time.

The **Timers** tab shows the same data as a list, with the longest **Inclusive** time first. A large **Exclusive** time shows a zone that does much work itself.

| Column | Meaning |
| --- | --- |
| **Inclusive** | Time in the zone and all zones inside it |
| **Exclusive** | Time in the zone alone |
| **Count** | How many times the zone ran |

### 3. Find the cause

| What you see | Cause | What to do |
| --- | --- | --- |
| `World.Update` or `World.FixedUpdate` is wide | A subsystem or your behaviors | Look at the zones inside it. Each subsystem has one with the name of its class, and `World.Behaviors` covers the behaviors. [Add zones](#add-your-own-zones) to your code to see more |
| `Physics2D.Step` or `Physics3D.Step` is wide | Too many bodies that move or touch | Look at [the parts of the step](#parts-of-a-physics-step) |
| Many `FixedUpdate` blocks in one frame | A slow frame before it | Find what made the first frame slow |
| `Render.Record` or `Render.Upload` is wide | Too many objects that move or change | Type `show uploaded` to see them |
| `Render.WaitForGpu` or `Present` is wide | The main thread waits for the GPU | Look at the GPU row |
| `GPU.Shadows` is wide | Too many or too detailed shadow casters | See [Shadows](Shadows.md) |
| `GPU.Meshes` is wide | Too many triangles or layers of pixels | Type `show complexity` or `show clusterlevels`. See [View Modes](Views.md) |
| A single hitch, then normal frames | A load, or many new entities | Load before you need the asset. See [Assets](Assets.md) |

[Performance](Performance.md) tells you how to correct each cause.

## Common tasks

### Add your own zones

A zone measures a block of your code. Write it at the start of the block:

```cpp
void BEnemySpawnerBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("MyGame.Spawn");
    // ...
}
```

The zone ends at the end of the block. Its name must be text in quotes. For a name in a variable, such as the name of a level, use `ENGINE_TRACE_SCOPE_TEXT(Name)`. Zones also work in [jobs](Jobs.md).

### Count something

A counter records a number in each frame:

```cpp
ENGINE_TRACE_COUNTER("MyGame.Enemies", Enemies.Num());
```

Find it in the **Counters** tab. Shipping builds remove zones and counters.

### Save a trace

A trace is a file with the recorded frames. Save one to compare later, or to send to another person.

| Console command | Effect |
| --- | --- |
| `trace.save` | Save the recorded frames |
| `trace.open <file>` | Show a saved trace |
| `trace.export` | Save in a format that Chrome and Perfetto open. In Chrome, go to `chrome://tracing` |
| `trace.live` | Go back to the program that you run |

Traces are in `%APPDATA%\Engine\Traces`.

### Profile from outside the game

The panel takes some time in each frame. To keep it out of your measurement, start the Insights program:

```text
Engine/Binaries/Development/Insights
```

Select your game in its **Sessions** list. To open a saved trace, add `-Trace=File`.

### Measure a change

A benchmark runs the game for a fixed time and writes a report. All runs play the same, so you can compare a report from before your change with one from after.

```text
Binaries/Development/MyGame -Benchmark=30 -Size=1920x1080 -r.VSync=false -BenchmarkReport=Before.toml
```

The `30` is a time in seconds. Compare only reports of the same size: the cost on the GPU grows with the number of pixels. The benchmark starts after all assets load. The report contains the average frame rate, and the average, middle and worst times of each part of a frame.

You can add facts about your game to the report. `GetBenchmark` returns null in a normal run.

```cpp
#include "Application/Benchmark/Objects/MBenchmark.h"

if (MBenchmark* const Benchmark = Application.GetBenchmark())
{
    Benchmark->AddNote("Enemies", FString::Format("{}", Enemies.Num()));
}
```

## Reference

### Parts of a physics step

`Physics2D.Step` and `Physics3D.Step` contain these zones:

| Zone | Work | If it is wide |
| --- | --- | --- |
| `Pairs` | Finds shapes that come near each other | Too many bodies move |
| `Collide` | Finds where near shapes touch | Use simpler shapes |
| `Solve` | Moves the bodies and pushes them apart. It contains the next two | |
| `Constraints` | Contacts and joints | Use fewer bodies in one pile, and fewer joints |
| `Move` | Gives each body its new place. Stops fast bodies at walls | Fewer fast bodies |
| `Sensors` | Finds what is inside each sensor | Use fewer or smaller sensors |

The name of the physics comes before each, such as `Physics3D.Pairs`.

A step with many awake bodies and contacts is split over the worker threads: from 1500 together in 3D, and from 4000 in 2D. All parts of a split step wait for each other. While other programs use the full CPU, such as a build, a split step can take many times longer. Close them before you measure.

### Counters of the engine

| Counter | Counts |
| --- | --- |
| `Application.FixedSteps` | Fixed steps in the frame |
| `World.Entities` | Entities in the world |
| `World.TransformsChanged` | Entities that moved |
| `Physics2D.AwakeBodies`, `Physics3D.AwakeBodies` | Bodies that are not asleep |
| `Physics2D.AwakeContacts`, `Physics3D.AwakeContacts` | Pairs of shapes near each other, of bodies that are not asleep |
| `Render.VisibleInstances` | Meshes that the GPU draws |
| `Render.Occluded` | Meshes that are hidden, so the GPU skips them |
| `Render.Groups.Tested`, `.TestedForShadows` | Groups of meshes that could show, so the GPU tested their meshes one by one |
| `Render.Clusters` and the counters below it | What [Selene](Selene.md#counters) draws and skips |
| `Render.Triangles`, `Render.ShadowTriangles` | Triangles in the picture and in the shadows |
| `Render.ShadowPages.Drawn` and the counters beside it | What the [shadows](Shadows.md#reference) keep and draw |
| `Render.GpuDraws` | Draw calls for meshes |
| `Render.SpriteBatches` | Draw calls for sprites |
| `Render.InstancesUploaded` | Meshes that the CPU sent to the GPU |
| `Render.Lights.Visible` | Lamps that reach into the views |
| `Render.Lights.Dropped` | Lamps that are too many to draw |
| `Render.Lights.MostInCell` | The most lamps in one cell of the light grid |
| `Render.Lights.FullCells` | Cells with too many lamps, which leave some out |
| `Render.TextureMemory` | Memory of the textures, in MB |

## Limits

- The graph keeps the last 600 frames.
- A minimized game runs no frames.
- A benchmark does not read the settings of the user. Give settings on the [command line](CommandLine.md).

## Source

| Type | Responsibility |
| --- | --- |
| `LTraceLibrary` | Records zones and counters |
| `WInsightsWidget` | Draws the panel |
| `MBenchmark` | Runs a benchmark and writes the report |

`LTraceLibrary` is in `Engine/Source/Engine/Core`. The other types are in `Engine/Source/Engine/Application`.
