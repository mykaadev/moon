# Editor shell

The first editor: a window per project that shows the game's world, lists its entities, edits their names and transforms, lists the project's assets, and plays the game inside a viewport. It is the second step of the foundations order (after the [UI review](../UI/Review.md), before reflection, commands and scenes), and it follows the canvas's [Main board](../UI/README.md) for its layout and look.

## Decisions

| Question | Decision | Why |
| --- | --- | --- |
| One editor, or one per project? | `<Project>Editor`, built with the project's gameplay modules, as the [Engine Guide](../EngineGuide.md#project-executables) planned | everything links statically, so the editor must be built with the game to know its code |
| What is in the edit world before scenes exist? | it starts **empty**; entities can be added by hand to try the panels | games build their worlds in code in `OnStart`; [scenes](Scenes.md), built later, now fill the edit world |
| How does Play work? | a **new play world**, filled by the game's own `OnStart`, runs in the viewport; the Outliner and Details show it live, with Pause and Step; Stop throws it away | no game code changes; the edit world stays as it was |
| Where does the viewport draw? | into a render target texture that the Viewport panel shows | the viewport is a dockable panel, as on the board |
| Which layout? | the "Level design" preset: the viewport in the middle, the Content Browser on the left, the Outliner over the Details on the right, the Output Log below | the preset was made for this board |

## The parts

```text
<Project>Editor
└─ RunEditorProgram (Programs/Editor)          finds the project, creates the application
   └─ MEditor : MApplicationClient              owns the edit world, the play session, the panels
      ├─ SEditorToolbar                         the menu bar: Moon, the project, menus; Play · Step · Stop
      ├─ SViewportPanel   (Scene.Viewport)      render target, editor camera, pan, zoom, pick
      ├─ SOutlinerPanel   (Scene.Outliner)      the shown world's entities, selection
      ├─ SDetailsPanel    (Scene.Details)       name, transform, the list of components
      ├─ SContentBrowser  (Assets.ContentBrowser) the project's assets
      └─ the developer tools' panels            Output Log, Stats, Insights, Console Variables, Input
```

- **The application** gains what an editor needs: a client can draw the world itself (`FApplicationDesc::bDrawWorld`), keep the developer panels without their own menu bar (`bDeveloperMenuBar`), stop and step the world (`SetWorldRunning`, `StepWorld`) and start a fresh one (`ResetWorld`). The renderer gains render targets.
- **The shown world** is the edit world while stopped and the application's world while playing. The Outliner, Details and viewport always work on the shown world.
- **Play** resets the application's world, creates the game with the project's `CreateGame`, and calls its `OnStart`. While playing, the editor passes the frame callbacks on to the game; Pause stops passing them and stops the world; Step runs one fixed step. **Stop** calls the game's `OnShutdown`, destroys the game and resets the world.
- **The viewport** draws the shown world into its texture: while stopped, through the editor camera (pan with the right or middle mouse button, zoom with the wheel, toward the mouse); while playing, through the world's camera, with the game's own `OnRenderBackground` and `OnRender`. Clicking a sprite selects its entity.
- **Details** edits what the engine knows without reflection: the name and the transform (location, rotation as roll, pitch and yaw, scale). It lists the entity's components by name. Reflection (the next step) turns this into a full inspector.

## Status

Built on 2026-12-01, in the passes below. The [Editor reference](../../Reference/Editor.md) describes the result, and [guide 12](../../Guides/12-UsingTheEditor.md) walks through it.

## Built in passes

1. **Program and frame**: `RunEditorProgram`, the `<Project>Editor` executable, `MEditor` with the menu bar and empty panels in the Level design layout, and the Launcher's **Open in Editor**.
2. **Viewport, Outliner and Details** on the edit world: render target, camera, picking, selection, adding entities, editing names and transforms.
3. **Play**: the play world, the game's callbacks, Pause, Step and Stop, the game drawn in the viewport.
4. **Content Browser**, the documentation (a reference page and a guide), and a check against the board.

## Later

Scene tabs and saving (scenes, step 5), transform gizmos and snapping, view modes and the Show menu, the navigation gizmo and 3D views (3D step), the command palette, the agent status and undo (commands, step 4 of the foundations order), the configuration picker and Build & Run from the editor.
