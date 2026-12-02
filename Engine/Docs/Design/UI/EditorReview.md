# Editor review against the boards

Every element that the canvas plans for the scene editor's main window, from the [Main](Canvas/Main.dc.html), [PanelsLayouts](Canvas/PanelsLayouts.dc.html), [Inspector](Canvas/Inspector.dc.html), [Assets](Canvas/Assets.dc.html), [Commands](Canvas/Commands.dc.html), [ContextMenus](Canvas/ContextMenus.dc.html) and [ProjectSettings](Canvas/ProjectSettings.dc.html) boards, with its state in the code. Started on 2026-12-01 from screenshots of the running editor; the earlier [UI review](Review.md) covered the Launcher and the overlay, not the editor. Each pass builds a group of rows, checks it on a screenshot, and updates this page. A row is **Built** only once a screenshot shows it working.

Where two boards differ, the Main board decides for the editor, and the other board follows: the PanelsLayouts board's "Level design" preset now has the content and the log in Main's drawer, not in panels.

## Menu bar and status bar

| Element | Board | State |
| --- | --- | --- |
| Moon, the project's name | Main | Built |
| File, Edit, Window, View, Entity, Build, Tools, Help | Main, PanelsLayouts | Built (pass 1) |
| View: density, UI scale | PanelsLayouts | Built (pass 1), with the drawer |
| Play or Pause, Step, Stop, with Alt P and Esc | Main | Built |
| Play options: Simulate, Play from Here, Eject and Possess (F8), time scale | Audit | Built (editor pass 4). Play in a new window is not built: the application draws one window |
| Run a command… Ctrl K | Main | Built |
| Agent chip ("Agent · idle") | Main | Built (pass 1): "Agent · off" until the CLI's session mode exists; it opens the Agent Session panel of the Commands board |
| Insights | Main | Built; Save, Open and Export of traces, and the standalone viewer, since autonomous item 15 |
| Build configuration ("Development ▾") | Main | Built (pass 1), saved per user |
| Save with the number of unsaved objects | Main | Built |
| Build & Run | Main | Built (pass 1): builds the game only, then starts it; Cancel Build while it runs |
| Layout status | PanelsLayouts | Built |
| Status bar: state chip (Ready, Playing, Paused), scene and entity count, configuration and compiler, branch | Main | Built (pass 1), with Building and Build failed |

## Bottom drawer

| Element | Board | State |
| --- | --- | --- |
| Tabs Content, Output, Commands, Problems, with counts | Main | Built (pass 1) |
| Hide or show the drawer, Ctrl Space | Main | Built (pass 1) |
| Commands: recent commands with when, who, command, detail; "Full history ›" | Main | Built (pass 1) |
| Problems: broken references with Select and a fix | Main | Built (pass 1): missing assets, missing entities, sprites without a transform |
| Output: All, Warnings, Errors, filter, clear, line count | Main | Built (line count in pass 3) |

## Viewport

| Element | Board | State |
| --- | --- | --- |
| Scene tabs with view kind ("top-down · ortho") and + | Main | Built (pass 2): one tab, the open scene; + opens another. Several open scenes at once come later |
| Tools Select, Move, Rotate, Scale (Q, W, E, R) and their gizmos | Main | Built (pass 2); the gizmos draw, and their drags are written but not yet tried by hand |
| Snaps: location 16, rotation 15°, scale 0.25 | Main | Built (pass 2) |
| View modes Lit, Unlit, Wireframe, Lighting, Complexity | Main | Built (pass 2): Unlit equals Lit until lights exist; Complexity counts sprites drawn on each pixel, as there is one sprite shader |
| Show menu | Main, Audit | Built (pass 2): grid, sprites, icons, camera frames, bounds, saved per user; colliders greyed until physics |
| Grid and axes | Main | Built |
| Camera frame with "Camera · 1920 × 1080" | Main | Built (pass 2) |
| Icons for cameras (and lights in 3D) | Main | Built (pass 2) for cameras; lights come with 3D |
| Play banner and stats (fps, fixed steps, frame, entities, draws) | Main | Built (pass 2); speed since editor pass 4 |
| Pilot a camera entity (Pilot Camera Here) | ContextMenus | Built (editor pass 4), as Pilot on the right-click menu and `view.pilot` |
| Bookmark This View | ContextMenus | Built (editor pass 5), with Go to Bookmark; Ctrl Shift and Shift with 1 to 9 |
| Split viewports | Audit | Built (editor pass 5): one, two or four panes |
| Navigation gizmo and the view menu (Perspective, Top, Bottom, Front, Back, Right, Left) | Main | Built (pass 2), with keys 5, 7, 1, 3 and Ctrl; hidden while the game plays through its own camera |
| Navigation hint ("drag: pan · wheel: zoom") | Main | Built (pass 2) |

## Outliner

| Element | Board | State |
| --- | --- | --- |
| Scenes tab beside the Outliner | Main | Built (pass 3): the project's scenes |
| World tag (Edit world, Play world) | Main | Built (pass 3), beside the search |
| Filter menu: Unsaved, Has problems, Prefab instances; types; Show folders, Show Id column | Main | Built (pass 3); Prefab Instances works since prefabs exist |
| Filter chips with Clear all | Main | Built (pass 3) |
| Search by name, type or id | Main | Built (pass 3) |
| Create entity | Main | Built |
| Columns: visibility, Label, Type, Id | Main | Built (pass 3); the label sorts A to Z or Z to A |
| Rows: eye, caret, icon (folder, prefab, entity), unsaved mark, problem mark | Main | Built (pass 3); the eye hides in the viewport only and is not saved. The unsaved mark is the changed mark at the row's left edge, as everywhere |
| Folders | Main | Built (pass 3): saved in object files, kept by undo, entity.move and folder.rename; Details shows a selected folder (pass 4) |
| Footer: "N of M entities · K unsaved", "1 selected" | Main | Built (pass 3) |

## Details

| Element | Board | State |
| --- | --- | --- |
| Tabs Details and World Settings, "How fields map ›" | Main | Built (pass 4); World Settings edits the scene's settings object |
| Play banner ("Play world · edits here are temporary") | Main | Built (pass 4) |
| Name, Active, Id | Main | Built (pass 4): Active is saved, undoable, and stops drawing and behaviors; the id copies |
| Search properties, Changed, Add | Main | Built (pass 4) |
| Components that fold, with "N changed" | Main | Built (pass 4); changed since: the count badge is the changed mark at the header's left edge, the one mark for every changed row |
| Category headers | Inspector | Built (pass 4); Moon Miner's rocks use Motion and Ore |
| Changed dot and brighter label | Main, Inspector | Built (pass 4) |
| Vectors with X, Y, Z (and Roll, Pitch, Yaw) colors | Main | Built (pass 4) |
| Slider for a value with both limits | Inspector | Built (pass 4); Moon Miner's oxygen |
| Enums | Main | Built (pass 4): a reflection kind, saved by name; Moon Miner's rock size |
| Asset and entity pickers with icons; a missing asset in pink | Main | Built (pass 4) |
| Color swatch with hex text | Main | Built (pass 4) |
| Read-only with a lock, "not saved" for transient values | Main, Inspector | Built (pass 4) |

## Content

| Element | Board | State |
| --- | --- | --- |
| Breadcrumb, type filters, search, Import… | Assets | Built (pass 5); Import copies one file from a native dialog |
| Folder tree with counts | Main, Assets | Built (pass 5) |
| Tiles with pictures or type glyphs | Assets | Built |
| Details of the selected asset: path, GUID, identity, references, depends on | Assets | Built (pass 5): references from the open scene as it is, other scenes, data and input files, and the project file |
| Rename, Duplicate, Move…, Delete with broken references | Assets | Built (pass 5) as asset.* commands. The board's "Undo restores the file" became "the files go to Saved/Deleted": asset changes are file changes, outside the undo history |

## Menus and prompts

| Element | Board | State |
| --- | --- | --- |
| Right-click menus from commands (Outliner, viewport, Content) | ContextMenus | Built (pass 6), and for Details properties and Outliner folders and empty space. Items for missing systems (lights, reimport, sprite sheets, view bookmarks, piloting) are greyed with why; the prefab items work since prefabs exist. The board's plugin item waits for plugins; the panel tab menu is the UI layer's |
| Copy, paste, in-place rename (F2), Focus (F), Show references | ContextMenus | Built (pass 6) as edit.copy, edit.paste, outliner.rename, view.focus and entity.references |
| Source file changed: reimport prompt | ContextMenus | Built without a prompt: changed files reload at once, and a document with unsaved changes warns instead ([Editor](../../Reference/Editor.md#files-changed-outside-the-editor)). Reimport settings wait for the import dialog |
| Crash recovery | ContextMenus | Not built: needs autosave first |
| Save changes before closing? | ContextMenus | Built |
| Delete with references | ContextMenus | Built (pass 5), in the Content details |
| Failing build | ContextMenus | Built (pass 1) for Build & Run: the first errors and Show output. The board's "Play last good build" has no meaning here: gameplay code is built into the editor |

## Prefab editor

| Element | Board | State |
| --- | --- | --- |
| Document tabs: scene and prefabs, the changed mark, × with a prompt for unsaved changes | PrefabEditor | Built (editor pass 3) |
| Prefab strip: path, id, Browse, Collision, Pivot | PrefabEditor | Built (editor pass 3); Save is the main toolbar's Save All |
| Simulate | PrefabEditor | Not built: needs a physics step for a world that is not the game's; comes with play options |
| Example picker | PrefabEditor | Not built: the board's own demo control, not an editor element |
| Prefab Hierarchy with Label and Type | PrefabEditor | Built as the Outliner, which follows the active tab |
| Viewport "isolated", framed on the prefab, pivot marker | PrefabEditor | Built (editor pass 3) |
| Details with override marks | PrefabEditor | Built: the marks show on instances in the scene's tab |
| Instances panel: Instance, Scene, Overrides, Status; per-value Revert and Apply to Prefab | PrefabEditor | Built (editor pass 3); other scenes show how many instances they hold, and open to show overrides once opened |

## Project Settings

| Element | Board | State |
| --- | --- | --- |
| Sections: Project, then Editor Preferences | ProjectSettings | Built (pass 6): General and Maps & Startup from the project file, then a section for each area of registered settings (Logging, Physics, Rendering, and a game's own); Appearance, Editor and Keyboard Shortcuts. The board's Packaging and Windows sections wait for their settings: sections come from what code registers |
| Search over every section, Modified, Write to Project, platform or User | ProjectSettings | Built (pass 6); Editor Preferences always write to the user's file |
| A row: value, the layer it comes from as a chip, reset, and the layers unfolded | ProjectSettings | Built (pass 6): bools as checkboxes, a few options as a segmented control, other values as fields that apply on Enter; read-only values behind a lock; cheats tagged |
| Keyboard shortcuts, rebindable, with conflicts | ProjectSettings | Built (pass 6): each command's keys are a keys.<command> setting in the user's file, so the console and files can change them too; shared keys show red with the other commands |
| Project file: name, version, description, startup scene and data | ProjectSettings | Built (pass 6); the name stays read-only, since it names the project's folder and files. The default 2D plane is each scene's, in World Settings |
