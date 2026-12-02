# Interface design canvas

The screens and the visual language of the editor and the tools were designed on a shared design canvas, "Moon Engine — Interface Concepts", and approved there. `Canvas/` is a copy of its design files, kept with the code so that the design and the implementation can be compared at any time.

- **Copied from** version `1796129147-eb2f` of the canvas, on 2026-12-01, after the [editor review](EditorReview.md) brought the boards in line with the built editor (drawer, command ids, deletes, menus, Project Settings) and every menu item, button and property name became Title Case. The live canvas may be newer; when they differ, the live canvas wins.
- **Format:** each `*.dc.html` file is one artboard: HTML markup with the screen's data and behavior in a script at its end. `canvas.json` is the index: titles, positions and the notes with decisions and open questions. The files need the canvas viewer to render, but they read well as text: the tokens, labels, data and proposed APIs are all in them.
- **Do not edit the copy.** Change the design on the canvas, then copy the files again.

## The artboards

| Artboard | Shows | Roadmap step |
| --- | --- | --- |
| `StyleGuide.dc.html` | the Moon UI language: color tokens, type, metrics, icons, the ImGui style mapping | UI layer (built) |
| `WidgetLibrary.dc.html` | every widget and its proposed call | UI layer (core widgets built) |
| `Launcher.dc.html` | Launcher v2 | UI layer (built) |
| `PanelsLayouts.dc.html` | panels, the Window menu, layouts and presets, the layout file, the tab menu | UI layer (built) |
| `Main.dc.html`, `Editor3D.dc.html` | the editor: one editor for 2D and 3D, viewport, Outliner, Details, drawer | 6 |
| `Inspector.dc.html` | reflection → Details → saved TOML | 3 |
| `Commands.dc.html` | commands, history, agent sessions | 5 (the palette and History built with the foundations' commands and undo; agent sessions later) |
| `Assets.dc.html` | the content browser and persistent identity | 3 |
| `Insights.dc.html` | the profiler: frames, timeline, timers | 2 |
| `Audit.dc.html` | what the editor still needs, by roadmap step | all |
| `SpriteEditor.dc.html`, `FlipbookEditor.dc.html`, `TilemapEditor.dc.html` | 2D asset editors | 5–6 |
| `Console.dc.html` | the in-game console and console variables | 2 (built) |
| `ContextMenus.dc.html` | right-click menus from commands, and prompts: unsaved work, deletes, reimport, crash recovery, failing builds | 5 |
| `DebugDraw.dc.html` | debug drawing from systems: colliders, contacts, paths, with Show flags | 4 |
| `MemoryInsights.dc.html` | Insights' memory view: memory by tag, snapshots, biggest allocations | 4 |
| `ReferenceViewer.dc.html` | the graph of what an asset uses and what uses it | 5 |
| `SoundEditor.dc.html` | sound asset preview | 4 |
| `HUDDesigner.dc.html` | the in-game UI (HUD) designer | 4 |
| `InputActions.dc.html`, `ProjectSettings.dc.html`, `TestRunner.dc.html` | input actions (actions built), layered settings (settings built; the window comes with the editor), the test runner (backlog) | 2 |
| `ImportDialog.dc.html`, `DataAssetEditor.dc.html` | import settings, data asset editor | 3 |
| `PrefabEditor*.dc.html`, `MaterialEditor*.dc.html`, `ShaderEditor.dc.html` | asset editors, 2D and 3D | 5–7 |
| `Ship.dc.html` | build and ship pipeline | 8 |

The [UI Framework design](../Decisions/UIFramework.md) says what of this is built and in which order the rest comes. The [UI review](Review.md) compares every built screen with its board, and records where the code changed and where the board must.
