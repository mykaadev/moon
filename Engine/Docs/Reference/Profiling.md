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
| **Trace channels** | what is recorded: **CPU** zones, **Counters** and **Log**. Frames are always recorded |
| **Frames** | one bar per frame, green under 8.3 ms, amber over budget, red for a hitch over 16.7 ms; a click selects a frame |
| Timeline | the selected frame's zones, one track per thread. **−** and **+** or Ctrl and the wheel zoom, **◀ ▶** pan, **Fit Frame** shows it whole; a click selects a zone |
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

The engine's own zones include `Update`, `World.Update`, `Render`, `UI` and `Present`. Its counters include `Application.FixedSteps`, `World.Entities`, `Render.DrawCalls`, `Render.Sprites` and `Render.SpriteBatches`.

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

## Reading a frame

Start from a red bar. In Details, the budget bar shows which zones filled the frame. Then:

- a long `Present` means the program waited for the display (VSync), not that it worked;
- a high `Application.FixedSteps` means the frame ran several fixed steps to catch up after a slow one;
- **40 frames** in Timers shows whether a zone is always slow or only sometimes.

## Next

[Guide 10](../Guides/10-TestingAndProfiling.md) times a piece of game code and finds a hitch.
