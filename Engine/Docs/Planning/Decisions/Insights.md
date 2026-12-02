# Moon Insights

**Status:** phase 1 is built: the capture API, the frame zones of the engine loop, and an Insights panel in the developer overlay. The standalone viewer, trace files, live streaming and channels come next.

## Goal

A profiler that answers "why was this frame slow?" in a few clicks: a graph of frame times, the timeline of one frame with its zones on each thread, and a table of where the time went. It is our own, built on the [UI layer](UIFramework.md), following the Insights artboard of the [design canvas](../UI/README.md). The capture API has engine names (`ENGINE_TRACE_*`), so the viewer behind it can change without touching game code.

## Decisions

| Decision | Why |
| --- | --- |
| Our own viewer, not an outside profiler | one look with the rest of the tools, and it can show engine concepts (frames, assets, agents) directly |
| Macros (`ENGINE_TRACE_SCOPE`, `ENGINE_TRACE_FRAME`, `ENGINE_TRACE_COUNTER`) | They must compile out of Shipping, and a scope needs a hidden local object |
| Names are string literals | Recording keeps a pointer, never copies text; the macros reject anything that is not a literal |
| One trace service for the program, like the log | Profiling is cross-cutting: any code on any thread records into it. The coding standard accepts logging as a global; tracing is the same kind of service |
| A history of the last 600 frames in memory | Enough to find a hitch that just happened, small enough (about a megabyte) to keep on in every development build |
| Recording stops while you look | Pausing keeps the history still, so a selected frame does not scroll away |

## What is built

- **Core: `FTrace`, `MTraceScope`, the macros.** Zones (name, start, end, depth, thread), counters, frames, the history, recording on and off, and timer statistics (`FTraceFrame::ComputeTimers`: count, inclusive, exclusive, maximum per zone name).
- **Engine: frame zones.** Each frame is marked, and the loop records `PollEvents`, `FixedUpdate` (once per step), `Update`, `Render`, `UI` and `Present`.
- **Insights panel** in the developer overlay (Debug group, bottom): Pause/Record, Next Hitch, the frame graph (240 frames, green under 8.3 ms, amber under 16.7 ms, red above, with the two budget lines), the timeline of the selected frame (one band per thread, one row per depth, colored by zone name, tooltips, click to highlight a zone name), and the timers table.
- **`-ShowPanels=Debug.Insights`** opens it at start, for scripts and screenshots.
- The loop records `World.FixedUpdate` and `World.Update` for the game's world. Moon Miner adds `MoonMiner.DrawStars`, `MoonMiner.DrawWorld` and `MoonMiner.DrawScreen`, as an example.
- **Trace files** (`MTraceRecording`): Save, Open and Export in the panel and as `trace.*` console commands; `.mtrace` files in the user's `Engine/Traces` folder; Chrome trace JSON for `chrome://tracing` and Perfetto.
- **The standalone viewer**: the `Insights` program with the Insights layout preset, opening `-Trace=<file>`; previous and next frame buttons.

## What comes next

1. **Channels** (Frames, CPU, GPU, Log, Counters, Assets, Memory), switched on and off at run time; an off channel costs one check.
2. **The viewer's board, beyond files**: opening it from the Launcher and the editor, an Open Trace dialog for any folder, sessions, zoom and pan with Fit Frame, frame ranges, the details panel with known-hitch hints (shader compile on the main thread, synchronous asset loads), counters as small graphs, the log linked to frames.
3. **Live streaming** from a running game to the viewer over a local socket.
4. **GPU zones** from renderer timestamp queries, when the step 7 renderer exists.
5. **Memory tracking** through allocation hooks in development builds.
