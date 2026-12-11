# Editor

Each project has its own editor, `<Project>Editor`, built from the same gameplay code as the game. It opens the project's scenes, edits entities, components and behaviors, lists the assets, and plays the game inside its viewport. Every change is a command, so every change can be undone.

![The editor playing Moon Miner: the Outliner lists the play world, and the game's own Moon Miner panel shows the run](Images/Reference-Editor.png)

## Two worlds

| | Stopped | Playing |
| --- | --- | --- |
| The world shown | the **edit world**: the open scene, as you change it; editor subsystems, such as a rock scatter, show what they make | the **play world**: a copy of the edit world, running the game's code |
| The camera | the editor's own: Top, Front, Right… or perspective | the game's camera, in an amber frame |
| Changes | saved with **Save All** (Ctrl S); undo with Ctrl Z | gone at **Stop** |

**Play** (Alt P) copies the edit world into a fresh play world and starts the game in it, as if it ran alone. The arrow beside it offers **Play from Here** and the time scale; `play.start --simulate` runs the world without giving the game the controls, the view staying the editor's. **Eject** (F8) frees the view while the game plays; **Stop** (Esc) throws the play world away.

## The panels

| Panel | Shows |
| --- | --- |
| **Viewport** | the shown world: tools Q W E R (select, move, rotate, scale), snaps, **World** or **Local** gizmo, the view, the view modes **Lit**, **Unlit**, **Wireframe**, **Lighting** and **Complexity**, **Show** for the grid, every view mode and the debug drawings, up to four panes |
| **Outliner** | the entities as a tree, with folders, search and filters. A new selection, from anywhere but a click on its rows, unfolds the way to the entity once and scrolls its row (or the selected folder's) to the middle when it is out of sight; while searching or filtering, the folds stay as they were. ⋯ › Columns adds Type and Id, ⋯ › Show Folders groups the roots by folder; ⋯ › Collapse All and Expand All fold the whole tree, and are unavailable while the list is searched or filtered |
| **Details** | the selected entity: name, **Active** and **⋯** (Copy Id, Collapse All, Expand All, Delete), its components, then its behaviors in the order they run; **Add** offers both, a component's **⋯** removes it. Right-click a value for Copy, Paste and Reset to Default (Revert to the prefab on an instance). A list shows its items with **+**; right-click an item to remove or move it. A field whose edit condition is not met is hidden. ⌕ beside an asset field browses to that asset. With nothing selected it shows the open scene (where it is kept in the name's tooltip) and its **World Settings**: its 2D plane, background, gravity, and each scene subsystem's settings |
| **Scenes** | the project's scenes; a click opens one |
| **Content Browser** | the assets by folder (Ctrl Space). Drag one into the viewport: it follows the mouse and lands where you let go. ◀ ▶ (Alt Left, Alt Right) step back and forward through the folders and Browse to Asset jumps |
| **Asset Viewer** | one asset on its own (double-click it or press Enter in the Content Browser, or `asset.open Meshes/Rover`): a mesh with its collision, sockets and box; a texture's picture; a sound's Play; the asset's facts in a column on the right |
| **History** | the undo history of the edit world |
| **Problems** | references to missing assets or entities, with a fix; `No problems.` when there are none |
| **Settings** | the project's name, startup scene, game settings file and its values, and the build |
| **Instances** | where a prefab is used and what each instance overrides |
| **Output Log**, **Insights**, **Stats**, **Console Variables**, **Input Monitor** | the engine's [tool panels](ToolUI.md) |

A blue dot at a row's left edge marks an unsaved entity; a value that differs from its default shows the reset arrow ↺. Files changed by other programs reload by themselves.

The menu bar reads **File · Edit · Entity · Window · Help**, and each action sits in one menu. **Window** reopens the Content Browser, Outliner, Details, Output Log and Problems; **Debug** under it holds the engine's tools and the project's own panels, **Layout** the default layout and the ones you saved. Build, the configuration and the restarts are in the menu beside **Build & Run**. An item that cannot run now is greyed, with the reason as its tooltip.

In code, each panel derives from `SEditorPanel`, which takes the `MEditorContext` (selection, documents, the shown world, undo): it lists its tabs, and starts and stops what it needs; the editor keeps the panels in one array and walks it to start and stop them. Panel ids are the `FEditorPanels` constants, menu groups and extension points the `FEditorMenus` ones.

```cpp
TArray<FUIPanelDesc> SHistoryPanel::MakeTabs()
{
    return {FUIPanelDesc{.Id = FString(FEditorPanels::History), .Title = "History", .Draw = [this]() { Draw(); }}};
}
```

`SEditorPanel`, `MEditorContext`, the document host, the menus (`FMenus`, `SMenuList`), the property grid (`SPropertyGrid`, `FProperties`) and the asset thumbnails (`SAssetThumbnail`, `FAssetKinds`) live in the **EditorFramework** module, which every editor module builds on; see [Modules](Modules.md#editor-modules).

Prefabs open in tabs of their own above the viewport, each with its own world and undo history; **Simulate** in the tab's strip runs the prefab alone. See [Scenes and Prefabs](ScenesAndPrefabs.md).

## The viewport in 3D

A 2D scene is a 3D scene seen from above, or from the front for a side view. The view button in the bar switches between **Perspective** and **2D Plane**; its tooltip lists the mouse moves of the view shown. Perspective, from the menu or `5`, returns to the last 3D angle. The navigation disc at the bottom left gives the flat views: a click on an axis ball looks along it (its tooltip names the view and its key, such as `Top` `7`), and the current view's ball is ringed; a click on it looks from the opposite side, such as `Bottom` from `Top`. Dragging the disc orbits around the middle of the picture, Alt-drag around the point under the mouse; a flat view turns into perspective looking the same way at the same size. Alt and a click never select. The 2D plane never turns: there Alt-drag pans and a disc drag does nothing. A ball click leaves the 2D plane; 2D Plane in the view menu returns to it. Alt-drag while piloting a flat camera turns the view into perspective and ends the pilot. With two or four panes, each pane names its view beside its disc. A scene with meshes opens in perspective, through its game camera when it has one; any other opens on its 2D plane.

![A scene of meshes in perspective: the sun's badge and the camera's frustum, the move gizmo on a crate](Images/Reference-Editor3D.png)

| In perspective | Does |
| --- | --- |
| right button held, W A S D, Q E | look around and fly; Shift flies faster, the wheel sets the speed, which is kept for the next run |
| Alt and left drag | orbit around the point under the mouse |
| middle drag, wheel | pan, move toward the point looked at |
| F | move smoothly until the selection fills the view |
| End | **Snap to Floor**: rest the selection on the mesh under it, or on the ground; it waits for the selection's meshes to load |

The flat views keep the 2D controls: right or middle drag pans, the wheel zooms. While a mouse button is held over the view, the command keys wait, so W, E and R fly or do nothing instead of switching tools. Flying, orbiting and panning in perspective hold the mouse: the cursor hides, stays where the drag began, and comes back there on release. Panning a flat view keeps the cursor, so the world stays under it.

Meshes draw lit by the scene's lights and with its camera's exposure; a scene with no lights gets a sun, a sky and automatic exposure, so it is never black. **Unlit** shows the base colors, **Wireframe** the triangles' edges, **Lighting** the light alone on gray, **Complexity** how many layers each pixel drew. The bar holds the common view modes and the **Show** menu's **View Mode** section holds them all; one mode is on for every view, game and editor alike, as the console's `show unlit` or the command `view.mode --mode=unlit` choose it, and a mode with a ramp of colors shows its legend. While the game plays, the viewport shows the same view tools over its picture as the game's window: the legend, the textures view and the light probe. A mode is never saved, so the editor always opens in **Lit**. A click picks the nearest mesh under the mouse, by its triangles. Lights and cameras show as round badges; a selected camera shows its frustum, a selected sun its direction. A selected mesh, with everything under it, gets an outline in the accent color hugging its silhouette, one line around the whole selection, fainter (35 %) where something covers it; the entity a click in the pane under the mouse would select gets a faint one (half strength) in that pane, except the terrain, a group of more than 256 entities, and while Alt makes a click orbit. **Show ▸ Bounds**, off at first, adds each selected mesh's box in a neutral gray, the same box as the Asset Viewer's Bounds chip; a selected sprite always shows its accent edges, as sprites have no outline yet. The console sets what shows: `editor.ViewportShown Grid,Icons,Bounds`.

The grid, badges, dots and selection lines are drawn in the scene, so walls hide them:

| Drawn | In perspective | In the flat views |
| --- | --- | --- |
| grid | on the scene's plane around the eye's foot, a line every tenth of the power of ten below the eye's height (1 m from 10 m up), with the ten-times lines over it; the finer lines fade out as you rise | on the view's plane, behind everything, stepped by how much of the world the view shows |
| badges (lights, cameras), dots (entities that show nothing else), selection lines | hidden behind meshes; selected ones show through faintly | always on top |
| debug drawing, colliders | as the game draws them | as the game draws them |

With Bounds shown, past 256 selected entities one box around them all replaces their boxes. Badges are pictures made in code on the first frame the viewport draws, and again when the screen's pixel density changes. They keep the same size on screen at any distance, and a selected badge takes the accent color. The badges and dots are found once a frame and shared by every pane. The gizmo and the debug drawing's words stay on top of the picture.

The gizmo has a handle along each axis, a square for each pair of axes, and the middle, which moves across the view; rotate shows a ring around each axis, and scale always follows the entity's own axes. **World** or **Local** in the bar sets the move and rotate handles' axes. A rotate drag keeps counting past half a turn, so a ring can go round several times. Snaps and undo work as in 2D: one drag is one step in the history.

**Place in Scene**, in a mesh's menu in the Content Browser, puts it on the ground at the middle of the view; or drag it to where it should stand: it lands on the mesh under the mouse, or on the ground. **Place Here** in the right-click menu puts things on the surface that was right-clicked, and adds a Directional Light, a Sky Light, a Point Light or a Spot Light (pointing down).

A right-click on an entity offers what fits it: **Edit** its prefab on an instance, **Frame**, then in the Outliner Rename, Duplicate, Copy, Paste, Delete and **Move to Folder**, in the viewport **Snap to Floor**, and **Make Prefab**, or **Unpack** on an instance. **Camera from View**, in the view menu, adds a camera entity that sees what the view sees, with the same lens. **Pilot**, on a camera's right-click menu, looks through it and moves it with the view, one undo step per move: a perspective camera from its eye with its field of view, a flat one down the 2D plane. A view command given before the first frame, such as `-Exec="view.top"` or `-Exec="select Habitat;view.focus"`, stays.

**Ctrl Shift 1** to **9** bookmarks the view of a saved scene; **Shift 1** to **9** goes back to it. Every scene's bookmarks live in `Engine/Bookmarks/<Project>Editor.toml` in the user's data folder, one table each, written only where they differ from the defaults:

```toml
[ViewBookmarks]
[[ViewBookmarks.Bookmarks]]
Scene = "Scenes/Moon"
Slot = 3
Pose.Target = [120.0, -40.0, 5.0]
Pose.PixelsPerCentimeter = 0.25
```

**Ctrl Alt R** writes what the editor shows to `Engine/Sessions/<Project>Editor.toml` in the same way (the scene and the prefab tabs by their asset ids, so a renamed or moved asset still opens, the active tab, the selected entities' ids, the panes' layout and views), and the new editor reads it once with `-RestoreSession`. Automated runs neither read nor write bookmarks, and when the bookmarks file cannot be read the editor warns and leaves it as it is: new bookmarks then last until it closes.

## Commands and undo

Every change goes through one path:

```
Details field ─┐
menu, shortcut ├─▶ command line ─▶ transaction ─▶ the world changes ─▶ History
console line  ─┤                   (before / after snapshots)
CLI, script   ─┘
```

A command is an id with `--name=value` inputs. Its first required input, or else its first input that is not a switch, can go first without its name:

```text
entity.create Rock --location=[0, 120, 0]
property.set --entity=Rock --path=Sprite.Tint --value="#FF8000FF"
scene.open ManyLights
asset.open Meshes/Rover
```

That input must come before any `--name`: words after `--name=value` continue its value, so `--name=Big Rock` is one name. `asset.open` opens any scene, prefab or mesh where it is edited.

An asset input takes the asset's name, its path in Content with or without the extension, or its id. A name two assets share fails and lists both paths; a command that wants one kind, such as `scene.open`, only looks at assets of that kind. A wrong input fails with the command's usage, such as `Use: scene.open <scene> [--discard=<bool>]`.

A switch, such as `play.start --simulate`, is on when given alone or with any value but `false`. A menu item that a command can do runs that command, so the menu, the palette and the console never drift apart.

A command that fails from a panel, menu or shortcut prints a warning in the Output Log; the console and the CLI print their own errors.

A transaction keeps each touched entity's saved values before and after; undo puts the "before" back. An entity that undo brings back keeps its id, so references to it still work. The play world keeps no history.

**Ctrl K** opens the command palette: type part of a command's name, fill its inputs if it asks for any, press Enter. A command has one name in the palette, the menus and the tooltips: `view.focus` is **Frame** everywhere.

The Outliner's header is the search, the filter button (outlined while a filter is on), **+** and **⋯**. A row is the eye, the fold arrow, the icon and the name, sorted A to Z. A hidden row dims its icon and name, and its eye gets brighter. The icon takes the color of the entity's main component, also while selected: meshes blue-grey, prefab instances cyan, lights warm, cameras lilac, terrain green, areas orange, sprites and anything else grey; Details and the viewport's badges use the same colors. That kind (Prefab, Light, Camera, Terrain, Mesh, Area, Sprite, Entity) is also the Type column and what the filter button's kind list hides; **⋯** turns on the **Columns ▸** Type and Id, groups by folder, and has **Collapse All** and **Expand All**, which need the search and the filters cleared. The foot shows `15 of 65` only while the search or a filter narrows the list.

| Keys | Does |
| --- | --- |
| Ctrl Z, Ctrl Y | undo, redo |
| Ctrl S | save everything that changed |
| Ctrl N, Ctrl Q, Ctrl , | new scene, quit, Settings |
| Ctrl D, Del, Ctrl C, Ctrl V | duplicate, delete, copy, paste the selection |
| Ctrl B | Browse to Asset: the Content Browser shows the Asset Viewer's asset while it covers the viewport, else the selected entity's, else the open prefab's |
| Ctrl F5, Ctrl Shift B | build and run the game; build only |
| Ctrl Alt R | rebuild the editor and restart it where you were |
| F9 | save a picture of the viewport, also while the game plays |

### Command files and pictures

A command file is console lines, one a line; `#` starts a comment:

```text
# Shots.commands
scene.open Arena
entity.create Rock --location=[0, 120, 0]
script.wait --frames=10
capture.screenshot --file=Saved/Shots/Arena.png
capture.screenshot --file=Saved/Shots/History.png --panel=Scene.History
```

`script.run --file=Shots.commands` runs it from the console or the palette; `-RunFile=Shots.commands` runs it at start, hidden runs at 1920 x 1080 with the default layout, and then closes the editor, with exit code 1 when a line failed, and `-RunReport=Report.json` writes what each line did and the pictures saved. Each `Tests/Editor/<Name>.commands` of a project is a test, `<Project>Editor.Script.<Name>`, whose report must also equal `Tests/Editor/Baselines/<Name>.json` when that file exists; [guide 12](../Guides/12-DrivingTheEditorFromAScript.md) runs one hidden. The editor runs one line a frame, each once the scene has loaded and the last line's pictures are saved. A line fails when the console prints an error while it runs or during the waits it asks for, a failed command included; `script.expect --entity=Marker` (or `--missing`) fails unless the entity is there (or is not), and `script.expect --menu=File --item=Save All` the same for a menu item; a scene still loading after 60 s fails the next line without running it. Questions a person would answer, such as about unsaved changes or a failed build, are not asked while a file runs: the line fails or the task prints why.

`script.expect --browsed=Meshes/Rover` checks the Content Browser's selected asset, and `--document=CrateStack` the scene or prefab in front.

`capture.screenshot` saves the viewport, any panel by its id (it comes to the front first, and the tab it hid goes back in front after), or `--panel=window`. Without `--file`, the picture goes in the user's `Screenshots` folder. `-Exec="line;line"` runs lines too, but all at once at start, before anything loads.

### Menus that modules extend

A module puts an item in a menu by naming the menu's extension point in its command's `Menus`. It adds its commands in its `Register`, before the editor and `<Project>CLI` add their own:

```cpp
void Register(MRegistries& Registries) override
{
    Registries.Get<MCommands>().Register({.Id = "sandbox.describe", .Title = "Describe Entity", ...,
        .Inputs = {{.Name = "entity", .Type = "entity", .bRequired = true}},
        .Menus = {"Outliner.Context", "Viewport.Context"}});
}
```

| Extension point | Menu | Gives the inputs |
| --- | --- | --- |
| `MainMenu.File`, `.Edit`, `.Entity`, `.Window`, `.Help` | each menu of the bar | none |
| `MainMenu.Build` | the menu beside Build & Run | none |
| `Outliner.Context` | right-click an entity | `entity`, `entities` |
| `Viewport.Context` | right-click the viewport | `location`, and `entity` when one is selected |
| `ContentBrowser.Context` | right-click an asset | `asset` |
| `Details.Property` | right-click a property | `entity`, `path` |
| `Panel.Tab` | right-click a panel's tab | `panel` |

The menu passes only the inputs the command declares. The items go after the menu's own, before a destructive one such as Delete, each with a purple `plugin` badge; one whose required input the menu cannot give now stays visible, disabled, and says why.

### Background tasks

Work that takes many frames, such as a build, runs as a background task in the editor's one task list. Each task advances once a frame and says how far it got:

```cpp
FEditorTasks::Start(Editor.GetTaskData(), {
    .Text = "Building Sandbox (Development)",
    .Update = [&](FEditorTask& Task) {
        Build.Update();
        Task.Done = Build.GetSteps().Done;
        Task.Total = Build.GetSteps().Total;
        return Build.IsBuilding();
    },
    .Cancel = [&]() { Build.Cancel(); },
});
```

The status bar shows the newest task as a strip after the scene name: a dot, its text, its steps as `12 / 340`, a thin bar and Cancel, with a `+2` tag when more run. A click on the strip lists every task in the same row widget, `SUI::TaskProgress`. While a build runs, the state chip just says `Building`; the strip is the one progress view. A task leaves the list once it has ended.

| Command | Does |
| --- | --- |
| `task.list` | prints each task: its number, its text, its steps |
| `task.cancel --id=3` | stops task 3; without `--id`, every task that can be stopped (none is fine) |
| `script.wait --tasks` | holds a command file's next line until every task has ended; the line fails when a task failed |

A task that fails prints why in the console. `build.cancel` is the short way to `task.cancel` the build: both stop it the same way.

## The command-line tool

`<Project>CLI`, such as `MoonMinerCLI`, runs the same commands without a window, for scripts and agents:

```sh
MoonMinerCLI -Scene=Moon -Save "entity.create --name=Rock" "component.add --component=Sprite"
```

`-Scene` takes a scene's name, path or id, as the commands do. `-Session` reads commands one per line from standard input, `-Json` answers in JSON, `-Save` saves at the end, and `help` lists every command. It exits with 1 when a command fails.

## The Asset Viewer

```
asset.open Meshes/Lamp
show colliders
```

Double-click or Enter opens any asset; there is no other meaning per kind. A scene opens in the viewport and a prefab in a tab of its own; everything else opens in the viewer. To place an asset, drag it into the view or pick **Place in Scene**. Enter is the Content Browser's own key, read only while it has the keyboard, so `asset.open` has no global shortcut. An asset deleted while shown leaves the viewer empty.

The viewer opens as a tab beside the viewport. A texture shows its picture on a checker, a sound has **Play**, and other kinds say "No preview yet." A mesh is shown in a world of its own, at the origin, on a near-black backdrop. The mouse moves the view as in the viewport's perspective view; the left button orbits without Alt, and **F** fits the mesh again. Every mesh gets the same fixed light, a sun and a sky with automatic exposure, so it looks the same whatever scene is open.

The column on the right holds the facts, by section; a section shows only when it has rows, and **Search properties** keeps the rows that match:

| Section | Rows |
| --- | --- |
| Asset | Type, Folder |
| Geometry (mesh) | Triangles, Draws, Images, Nodes, Bounds, File Size |
| LODs (mesh) | each level's triangles, when it has more than one |
| Materials (mesh) | each slot's images, neighboring slots with as many images in one row (`Slots 0 to 12`, `3 images each`); metal and roughness in the tooltip |
| Collision (mesh) | the art's shapes, such as `1 box, 2 hulls` |
| Warnings (mesh) | what the import left out, a row each |
| Image (texture) | Size, File Size |
| Used By | each scene, prefab or data file that points at it; the count is in the tooltip, and a click opens it |
| Import (mesh) | **Selene**: cut the mesh into clusters with levels of detail picked per cluster; off by default. A change is saved in the mesh's `.meta` file at once |

While the viewer covers the viewport, Details says the asset's details are beside its preview; selecting an entity brings the viewport back. A floating or split-off viewer leaves Details on the selection.

**⋯** at the right of the bar has **Browse to Asset**, **Copy Path**, **Show in File Manager** and **Open in Default App**. The Content Browser's right-click menu has **Open** (Enter) and **Place in Scene**, then **Show in File Manager**, **Rename** and **Duplicate**.

**Show** has **Grid**, **Bounds** and **Sockets** of its own, then the view modes and debug drawings every view shares. **Sockets**, on at first, marks each socket with a point, its axes and its name. **Static Colliders** draws the art's collision pieces at their nodes in full color; the body, and each part, without pieces of its own shows its triangles dimmer, which a static body collides on (a dynamic body builds a hull from them); a part's sit at its node. Nothing here needs a physics world.

## Inside the viewport

The viewport is one panel that draws one to four panes. Its state is plain data; the code that acts on it is split by what it may touch:

| Part | Holds or does | May change the world |
| --- | --- | --- |
| `FViewportData` | the panes (each its own camera and picture size), the active pane, the tool, snaps, the gizmo's drag, the fly speed, the piloted camera | – |
| `FViewportNavigation` | what the mouse and keys do to the view: fly, orbit, pan, zoom, the views along the axes, framing the selection, bookmarks | no, only the view |
| `FViewportEdits` | the gizmo's drag, Snap to Floor, the piloted camera, Camera from View; each opens and closes one undo step | yes, through transactions |
| `FViewportScene` | the 3D side: the frame for the renderer, picking a mesh, the badges, the selection's lines | no |
| `FViewportDrawing` | the sprites, the grid, and the marks and words over the picture | no |
| `FViewportGizmo` | the gizmo's math: its handles on the picture, which one the mouse takes, how far a drag goes | no |
| `FViewport`, `FViewportCommands`, `FViewportMenus` | the panes, document tabs and drops; the commands and their keys; the menus | through commands |

A bug in navigation can only move the camera, and every world change goes through one place that records it. Each part is a library of static functions over the data, so the tests drive them without a window.

Each frame:

```
marks: every badge and dot of the shown world, found once ──────────────┐
for each pane:                                                         │
  SelectPane            the pane's camera and size become the current ones
  BeginFrame            the camera moves on toward a smooth goal
  ReadInput ─▶ HandleInput ─▶ Navigate (the view)                      │
                          └▶ UpdateDrag (the world, one undo step)      │
  UpdatePilot           a still view writes the piloted camera          │
  draw: meshes ─▶ the pane's grid and lines + the shared marks ◀────────┘
        ─▶ sprites ─▶ on the canvas: the gizmo and the words
```

**Smooth framing.** **F** sets a goal pose; each frame the camera closes `1 - e^(-12 × seconds)` of the way left, so it slows as it lands, and it stops on the goal once less than 0.05% of the view's size and 0.01° are left. Frame times count as at most 1/30 s, so a stall does not throw the view.

**Flying.** The speed runs from 10 to 200,000 cm/s; each wheel notch multiplies it by 1.25, Shift by 3. A changed speed is saved once, to the user's settings, and every pane starts its next flight at it.

**Piloting.** While a camera is piloted, a move writes it only after the view has stood still for 15 frames, so one turn of the wheel is one undo step, and a pose that shows the same shot writes nothing.

**Picking.** A click tests the line of sight against each mesh's box, then against the triangles, through the mesh's tree of boxes, of those nearer than the best hit so far (the `Editor.TraceMeshes` zone). The tree is the one the asset loader built, shared with drawing and physics ([One CPU copy of each mesh](Assets.md#one-cpu-copy-of-each-mesh)).

### Overlays as marks in the scene

The grid, badges, dots and selection lines are not drawn on the UI's canvas. They are lines and points handed to the renderer, which draws them inside the scene with its depth:

```
GetMarks (once a frame)          GetOverlay (each pane)
badges on lights, cameras        the grid, camera frames,
dots on bare entities            selection lines
        └──────────┬───────────────────┘
                   ▼
   renderer: DrawShape / DrawPoint3D, depth-tested in perspective
             (on top in the flat views)

on the canvas, over the scene: the gizmo (its shapes also made by GetOverlay) and the words
```

A badge is a small picture painted in code (a dark disc in a light ring), made again only when the screen's pixel density changes its size. A selected badge in perspective draws twice: tested against depth, and faintly on top, so the selection shows through walls. With Bounds shown, past 256 selected entities one box around them all replaces their boxes.

| Gives | Costs |
| --- | --- |
| walls hide the marks; no projection on the CPU and no UI vertices for them; the walk over the world runs once a frame, however many panes | each mark is uploaded every frame; the walk runs every frame, changed or not; the main selection draws twice in perspective |

Insights times the shared walk as `Editor.Marks` and each pane as `Editor.Overlay`; `Render.Shapes` counts the lines and points drawn.

### Inside the Asset Viewer

The viewer owns a world with one entity, a transform and a static mesh, and asks the render assets for the mesh and the asset loader for its CPU data, which holds the nodes, sockets, collision pieces and import report. It draws with a world renderer of its own, so it never disturbs the viewport's GPU copies:

```
asset.open ─▶ world { Mesh } ─▶ RequestMesh + RequestMeshData
each frame:  camera ─▶ frame lit by the fixed sun, sky, automatic exposure
             + shapes: colliders from the mesh data, sockets, box, grid
             ─▶ its own world renderer
```

Its navigation is the viewport's `FViewportNavigation` on its own pane, so the keys and the mouse behave the same. **Static Colliders** draws the collision the physics would make, read straight from the mesh data, so no physics world is needed. The first frame with the mesh loaded frames it; until then the view waits.

### The Show menu

The **Show** menu has no list of its own: it reads the engine's views, every view mode and debug drawing that any module registered, and lists the modes first, then the drawings by group. Choosing one runs the same change as the console's `show`, so a view added by a module appears in the editor, the Asset Viewer and the games with no menu code. The bar's five buttons are the modes named **Lit**, **Unlit**, **Wireframe**, **Lighting** and **Complexity**, shown when registered. See [Views](Rendering3D.md#views).

## Next

[Guide 5](../Guides/05-UsingTheEditor.md) builds a small scene in the editor and plays it.
