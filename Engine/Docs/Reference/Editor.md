# Editor

Each project has its own editor, `<Project>Editor`, built from the same gameplay code as the game. It opens the project's scenes, edits entities, components and behaviors, lists the assets, and plays the game inside its viewport. Every change is a command, so every change can be undone.

![The editor playing Moon Miner: the Outliner lists the play world, and the game's own Moon Miner panel shows the run](../Images/Reference-Editor.png)

## Two worlds

| | Stopped | Playing |
| --- | --- | --- |
| The world shown | the **edit world**: the open scene, as you change it; editor subsystems, such as a rock scatter, show what they make | the **play world**: a copy of the edit world, running the game's code |
| The camera | the editor's own: Top, Front, Right… or perspective | the game's camera, in an amber frame |
| Changes | saved with **Save All** (Ctrl S); undo with Ctrl Z | gone at **Stop** |

**Play** (Alt P) copies the edit world into a fresh play world and starts the game in it, as if it ran alone. The arrow beside it offers **Simulate** (the world runs, the game gets no controls, the view stays the editor's), **Play from Here**, and the time scale. **Eject** (F8) frees the view while the game plays; **Stop** (Esc) throws the play world away.

## The panels

| Panel | Shows |
| --- | --- |
| **Viewport** | the shown world: tools Q W E R (select, move, rotate, scale), snaps, **World** or **Local** gizmo, the view, the view modes **Lit**, **Unlit**, **Wireframe**, **Lighting** and **Complexity**, **Show** for the grid, every view mode and the debug drawings, up to four panes |
| **Outliner** | the entities as a tree, with folders, search and filters |
| **Details** | the selected entity: name, **Active**, id, its components, then its behaviors in the order they run; **Add** offers both. A list shows its items with **+**; right-click an item to remove or move it. A field whose edit condition is not met is hidden |
| **World Settings** | the open scene's own settings: its 2D plane, background, gravity, and each scene subsystem's settings |
| **Scenes** | the project's scenes; a click opens one |
| **Content Browser** | the assets by folder (Ctrl Space). Drag one into the viewport: it follows the mouse and lands where you let go |
| **Asset Viewer** | one mesh on its own (double-click it in the Content Browser, or `asset.view --asset=Meshes/Rover.glb`): what its file holds, its collision, sockets and box |
| **Commands**, **History** | the latest commands with who ran them; the undo history of the edit world |
| **Problems** | references to missing assets or entities, with a fix |
| **Project Settings** | the project's name, startup scene, game settings file and its values, and the build |
| **Instances** | where a prefab is used and what each instance overrides |
| **Output Log**, **Insights**, **Stats**, **Console Variables**, **Input** | the engine's [tool panels](ToolUI.md) |

A blue dot at a row's left edge marks an unsaved entity or a changed value. **Window** reopens closed panels and switches layouts. Files changed by other programs reload by themselves.

In code, each panel derives from `SEditorPanel`: it lists its tabs, and starts and stops what it needs; the editor keeps the panels in one array and walks it to start and stop them.

```cpp
TArray<FUIPanelDesc> SHistoryPanel::MakeTabs()
{
    return {FUIPanelDesc{.Id = "Scene.History", .Title = "History", .Draw = [this]() { Draw(); }}};
}
```

Prefabs open in tabs of their own above the viewport, each with its own world and undo history; **Simulate** in the tab's strip runs the prefab alone. See [Scenes and Prefabs](ScenesAndPrefabs.md).

## The viewport in 3D

A 2D scene is a 3D scene seen from above, or from the front for a side view. The view button in the bar, or the label beside the axes at the bottom left, switches between **Perspective**, the flat views along each axis, and **2D Plane**; a click on an axis ball looks along it. A scene with meshes opens in perspective, through its game camera when it has one; any other opens on its 2D plane.

![A scene of meshes in perspective: the sun's badge and the camera's frustum, the move gizmo on a crate](../Images/Reference-Editor3D.png)

| In perspective | Does |
| --- | --- |
| right button held, W A S D, Q E | look around and fly; Shift flies faster, the wheel sets the speed, which is kept for the next run |
| Alt and left drag | orbit around the point under the mouse |
| middle drag, wheel | pan, move toward the point looked at |
| F | move smoothly until the selection fills the view |
| End | **Snap to Floor**: rest the selection on the mesh under it, or on the ground; it waits for the selection's meshes to load |

The flat views keep the 2D controls: right or middle drag pans, the wheel zooms. While a mouse button is held over the view, the command keys wait, so W, E and R fly or do nothing instead of switching tools. Flying, orbiting and panning in perspective hold the mouse: the cursor hides, stays where the drag began, and comes back there on release. Panning a flat view keeps the cursor, so the world stays under it.

Meshes draw lit by the scene's lights and with its camera's exposure; a scene with no lights gets a sun, a sky and automatic exposure, so it is never black. **Unlit** shows the base colors, **Wireframe** the triangles' edges, **Lighting** the light alone on gray, **Complexity** how many layers each pixel drew. The bar holds the common view modes and the **Show** menu's **View Mode** section holds them all; one mode is on for every view, game and editor alike, as the console's `show unlit` or the command `view.mode --mode=unlit` choose it, and a mode with a ramp of colors shows its legend. While the game plays, the viewport shows the same view tools over its picture as the game's window: the legend, the textures view and the light probe. A mode is never saved, so the editor always opens in **Lit**. A click picks the nearest mesh under the mouse, by its triangles. Lights and cameras show as round badges; a selected camera shows its frustum, a selected sun its direction, a selected mesh its box.

The grid, badges, dots and selection lines are drawn in the scene, so walls hide them:

| Drawn | In perspective | In the flat views |
| --- | --- | --- |
| grid | on the scene's plane around the eye's foot, a line every tenth of the power of ten below the eye's height (1 m from 10 m up), with the ten-times lines over it; the finer lines fade out as you rise | on the view's plane, behind everything, stepped by how much of the world the view shows |
| badges (lights, cameras), dots (entities that show nothing else), selection lines | hidden behind meshes; the main selection shows through faintly | always on top |
| debug drawing, colliders | as the game draws them | as the game draws them |

Past 256 selected entities, one box around all of them stands for their lines. Badges are pictures made in code on the first frame the viewport draws, and again when the screen's pixel density changes. They keep the same size on screen at any distance, and a selected badge takes the accent color. The badges and dots are found once a frame and shared by every pane. The gizmo and the debug drawing's words stay on top of the picture.

The gizmo has a handle along each axis, a square for each pair of axes, and the middle, which moves across the view; rotate shows a ring around each axis, and scale always follows the entity's own axes. **World** or **Local** in the bar sets the move and rotate handles' axes. A rotate drag keeps counting past half a turn, so a ring can go round several times. Snaps and undo work as in 2D: one drag is one step in the history.

**Place in Scene**, in a mesh's menu in the Content Browser, puts it on the ground at the middle of the view; or drag it to where it should stand: it lands on the mesh under the mouse, or on the ground. **Place Here** in the right-click menu puts things on the surface that was right-clicked, and adds a Directional Light, a Sky Light, a Point Light or a Spot Light (pointing down).

**Camera from View**, in the right-click menu, adds a camera entity that sees what the view sees, with the same lens. **Pilot** looks through a camera and moves it with the view, one undo step per move: a perspective camera from its eye with its field of view, a flat one down the 2D plane. A view command given before the first frame, such as `-Exec="view.top"` or `-Exec="select Habitat;view.focus"`, stays.

**Ctrl Shift 1** to **9** bookmarks the view of a saved scene; **Shift 1** to **9** goes back to it. Every scene's bookmarks live in `Engine/Bookmarks/<Project>Editor.toml` in the user's data folder, one table each, written only where they differ from the defaults:

```toml
[ViewBookmarks]
[[ViewBookmarks.Bookmarks]]
Scene = "Scenes/Moon"
Slot = 3
Pose.Target = [120.0, -40.0, 5.0]
Pose.PixelsPerCentimeter = 0.25
```

**Ctrl Alt R** writes what the editor shows to `Engine/Sessions/<Project>Editor.toml` in the same way (the scene, the prefab tabs, the active tab, the selected entities' ids, the panes' layout and views), and the new editor reads it once with `-RestoreSession`. Automated runs neither read nor write bookmarks, and when the bookmarks file cannot be read the editor warns and leaves it as it is: new bookmarks then last until it closes.

## Commands and undo

Every change goes through one path:

```
Details field ─┐
menu, shortcut ├─▶ command line ─▶ transaction ─▶ the world changes ─▶ History
console line  ─┤                   (before / after snapshots)
CLI, script   ─┘
```

A command is an id with `--name=value` inputs:

```text
entity.create --name=Rock --location=[0, 120, 0]
property.set --entity=Rock --path=Sprite.Tint --value="#FF8000FF"
```

A switch, such as `play.start --simulate`, is on when given alone or with any value but `false`. A menu item that a command can do runs that command, so the menu, the palette and the console never drift apart.

A transaction keeps each touched entity's saved values before and after; undo puts the "before" back. An entity that undo brings back keeps its id, so references to it still work. The play world keeps no history.

**Ctrl K** opens the command palette: type part of a command's name, fill its inputs, press Enter. The palette shows the same line for the console, so anything you click can be typed or scripted.

| Keys | Does |
| --- | --- |
| Ctrl Z, Ctrl Y | undo, redo |
| Ctrl S | save everything that changed |
| Ctrl D, Del, Ctrl C, Ctrl V | duplicate, delete, copy, paste the selection |
| Ctrl B, Ctrl Shift B | build and run the game; build only |
| Ctrl Alt R | rebuild the editor and restart it where you were |
| F9 | save a picture of the viewport |

### Command files and pictures

A command file is console lines, one a line; `#` starts a comment:

```text
# Shots.commands
scene.open --scene=Scenes/Arena
entity.create --name=Rock --location=[0, 120, 0]
script.wait --frames=10
capture.screenshot --file=Saved/Shots/Arena.png
capture.screenshot --file=Saved/Shots/History.png --panel=Scene.History
```

`script.run --file=Shots.commands` runs it from the console or the palette; `-RunFile=Shots.commands` runs it at start and then closes the editor, with exit code 1 when a line failed, and `-RunReport=Report.json` writes what each line did and the pictures saved. Each `Tests/Editor/<Name>.commands` of a project is a test, `<Project>Editor.Script.<Name>`; [guide 12](../Guides/12-DrivingTheEditorFromAScript.md) runs one hidden. The editor runs one line a frame, each once the scene has loaded and the last line's pictures are saved. A line fails when the console answers it with an error.

`capture.screenshot` saves the viewport, any panel by its id (it comes to the front first), or `--panel=window`. Without `--file`, the picture goes in the user's `Screenshots` folder. `-Exec="line;line"` runs lines too, but all at once at start, before anything loads.

### Menus that modules extend

A module puts an item in a menu by naming the menu's extension point in its command's `Menus`. The editor calls each module's `RegisterCommands` after its own:

```cpp
void RegisterCommands(MCommands& Commands) override
{
    Commands.Register({.Id = "sandbox.describe", .Title = "Describe Entity", ...,
        .Inputs = {{.Name = "entity", .Type = "entity", .bRequired = true}},
        .Menus = {"Outliner.Context", "Viewport.Context"}});
}
```

| Extension point | Menu | Gives the inputs |
| --- | --- | --- |
| `MainMenu.File` ... `MainMenu.Help` | each menu of the bar | none |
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
    .Update = [&](FEditorTask& Task) { Build.Update(); Build.GetSteps(Task.Done, Task.Total); return Build.IsBuilding(); },
    .Cancel = [&]() { Build.Cancel(); },
});
```

The status bar shows the newest task as a strip: a dot, its text, its steps as `12 / 340`, a thin bar and Cancel, with `+2` when more run. A click on the strip lists every task, each with its own bar and Cancel. A task leaves the list once it has ended.

| Command | Does |
| --- | --- |
| `task.list` | prints each task: its number, its text, its steps |
| `task.cancel --id=3` | stops task 3; without `--id`, every task that can be stopped |
| `task.wait` | holds a command file's next line until every task has ended |

## The command-line tool

`<Project>CLI`, such as `MoonMinerCLI`, runs the same commands without a window, for scripts and agents:

```sh
MoonMinerCLI -Scene=Scenes/Moon -Save "entity.create --name=Rock" "component.add --component=Sprite"
```

`-Session` reads commands one per line from standard input, `-Json` answers in JSON, `-Save` saves at the end, and `help` lists every command. It exits with 1 when a command fails.

## The Asset Viewer

```
asset.view --asset=Meshes/Lamp.glb
show colliders
```

The viewer opens as a tab beside the viewport and shows the mesh in a world of its own, at the origin. The mouse moves the view as in the viewport's perspective view; the left button orbits without Alt, and **F** fits the mesh again. It takes the light of the open scene's edit world: its suns, its sky and its camera's exposure, or a sun and a sky when it has none. The play world never lights it.

At the top left: the Content Browser's two lines about the mesh (triangles, draws, images, nodes, sockets; then its collision shapes, or how a body collides without them, each level's triangles and warnings). A mesh with warnings has a chip in the bar that opens their table.

**Show** has **Grid**, **Bounds** and **Sockets** of its own, then the view modes and debug drawings every view shares. **Sockets**, on at first, marks each socket with a point, its axes and its name. **Static Colliders** draws the art's collision pieces at their nodes in full color; the body, and each part, without pieces of its own shows its triangles dimmer, which a static body collides on (a dynamic body builds a hull from them); a part's sit at its node. Nothing here needs a physics world.

## Next

[Guide 5](../Guides/05-UsingTheEditor.md) builds a small scene in the editor and plays it.
