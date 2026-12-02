# Editor

Each project has its own editor, `<Project>Editor`, built next to the game from the same gameplay modules. It shows a world from above, lists its entities, edits their components, lists the project's assets, and plays the game inside its viewport. Every change to the edit world is a [command](Commands.md) and can be undone. [Guide 12](../Guides/12-UsingTheEditor.md) walks through it.

![The editor playing Moon Miner](../Images/Editor.png)

## Opening it

| From | How |
| --- | --- |
| the Launcher | select the project and press **Open in Editor**: the Launcher builds the project, then starts its editor ([how](ProjectsAndLauncher.md#opening-a-project-step-by-step)) |
| a terminal | `Engine/Build.sh --project Projects/MoonMiner`, then `Projects/MoonMiner/Binaries/Development/MoonMinerEditor` |

Debug and Development builds have an editor; Shipping builds are for players and do not. The editor finds its project as the game does, and takes the same [command-line options](EngineModule.md#command-line-options-every-application-understands). `-Play` starts the game at once, for scripts and screenshots.

## The window

| Part | Is |
| --- | --- |
| Menu bar | **Moon** and the project's name, then the menus: **File** (New Scene, Open Scene, Save All, Save Scene as…, Set as Startup Scene, Quit), **Edit** (Undo, Redo, Copy, Paste, Duplicate, Delete, Run a Command…, Project Settings…, Editor Preferences…, History), **Window** (every panel, and the [layouts](UI.md#layouts)), **View** (density, UI scale, the Content Browser), **Entity** (create, duplicate, delete, add and remove components), **Build** (Build & Run, Build, Cancel Build, Rebuild and Restart Editor, Restart Editor, the configuration), **Tools** (Run a Command…, History, Agent Session, Insights, Console Variables, Input) and **Help** (Documentation, Getting Started, Keyboard Shortcuts, which opens the command palette, and About Moon, with the version and the folders). The play controls sit in the middle of the free room. At the end: **Run a command…**, the **Agent** chip, **Insights**, the build configuration (**Development ▾**), **Save** with the number of unsaved objects, **Build & Run**, and the layout in use. Menu items show their commands' shortcuts and grey out while a command cannot run |
| **Viewport** (`Scene.Viewport`) | the shown world, drawn into a picture |
| **Outliner** (`Scene.Outliner`) | the shown world's entities as a table: an eye that hides one in the viewport (in the editor only, not saved), the label with its folder and children under it, the type (Prefab for an instance's root, Camera, Sprite, Entity) and the first part of the id. The [changed mark](#the-changed-mark) at a row's left edge marks an unsaved entity, a sign one with a problem; a prefab instance's entities have the prefab's color. **Filter** shows only unsaved entities, ones with problems or [prefab](Prefabs.md) instances, leaves out types, and turns folders and the Id column on or off; the filters on show as chips. The search finds names, types and ids. The foot counts what shows, what is unsaved and what is selected. A click selects one entity; Ctrl and a click adds one to the selection or takes it out; Shift and a click selects every row from the last one picked to it ([many at once](#many-entities-at-once)) |
| **Scenes** (`Scene.Scenes`) | the project's scenes, the open one marked; a click opens one, after asking about unsaved work |
| **Details** (`Scene.Details`) | the selected entity: its name, Active and id, then each of its components and registered behaviours, with their properties; several selected entities together; or the selected Outliner folder. See [Details](#details) |
| **World Settings** (`Scene.WorldSettings`) | the open scene's [settings](Scenes.md#world-settings): its 2D plane, background color, sprite sort, 2D gravity and notes |
| **History** (`Scene.History`) | the edit world's changes, the newest first, with Undo and Redo; opened from **Edit → History** |
| **Agent Session** (`Tools.Agent`) | whether an AI agent is connected, and what it may do without asking: Ask Every Time, Ask for Deletes or Allow All. No agent connects to the editor until the MCP adapter (roadmap step 8); an agent can already work on the project through the [CLI](CLI.md)'s session mode |
| Along the bottom | five panels as tabs, which dock, float and close like any other: the **Content Browser** (`Assets.ContentBrowser`, the project's assets), the **Output Log** (`Debug.Output`), **Commands** (`Agent.Commands`: the latest commands, with when, who and what they did, and the way to the full History) **Problems** (`Debug.Problems`: references that point at nothing, and sprites without a transform, each with Select and a fix) and **Instances** (`Scene.PrefabInstances`, the instances of a prefab). A number after a tab's title tells how many are new or waiting. **Ctrl Space** brings the Content Browser to the front, or closes it when it is in front already |
| The status bar | what the editor does (Ready, Playing, Paused, Building with its progress, Build failed), the scene and its number of entities, the editor's own configuration and compiler, and the branch of the project's repository |
| **Stats**, **Insights**, **Console Variables**, **Input** | panels that **Window** opens, as it reopens any closed panel. The console opens with **`** as in a game |

The editor starts with the "Level design" layout: the viewport in the middle, the Outliner over the Details on the right, and the Content Browser, Output Log, Commands, Problems and Instances below. **Window → Reset to Level design** brings it back. The editor keeps its own layout and settings, apart from the game's (`<Project>Editor.toml` in the user's folder).

## Building and running the game

**Build & Run** (Ctrl B) builds the project's game with the configuration chosen in the menu bar (**Development ▾**, or **Build → Configuration**), then starts it in its own window. **Build** (Ctrl Shift B) builds without starting it. Only the game is built, never the editor that runs, so the editor keeps going; play in the editor still runs the game it was built with. While a build runs, the status bar shows its progress and the button becomes **Cancel Build**; the compiler's errors and warnings go to the Output. A failed build opens a dialog with its first errors and **Show Output**.

## Files changed outside the editor

The editor follows the content folder while it runs, so an image saved from a paint program, a TOML file edited by hand or by an agent, or a file copied in shows without a restart:

- A new file becomes an asset, with its `.meta` file, as if it were imported.
- A changed texture reloads where it is drawn, in the viewport and the Content Browser.
- A scene or prefab tab whose object files another program changed reopens with them, keeping the selection, when it has no unsaved changes; with unsaved changes it says so instead, since saving would write over the other program's change. The editor's own saves are not changes from outside.
- When a prefab's files change, the scene's instances take its new values and keep their own.

## Restarting after a code change

Gameplay code is built into the editor, and the editor never swaps code while it runs. After a change to C++, **Build → Rebuild and Restart Editor** (Ctrl Alt R) builds the editor in its own configuration; when the build succeeds, the new editor starts and this one closes. **Restart Editor** starts it again without building, as after a build in another tool. Either way the new editor reopens what this one showed: the scene, the prefab tabs and the active one, the selection, and the viewport's panes and views.

Both need everything saved and the game stopped, since the new editor reads the files from disk. Before it starts, the editor writes the session to `Engine/Sessions/<Project>Editor.toml` in the user's data folder; `-RestoreSession` on the command line reads it once and removes it.

## Two worlds

| | Stopped | Playing |
| --- | --- | --- |
| The shown world | the **edit world**, the editor's own | the **play world**: the game's world |
| What fills it | the open [scene](Scenes.md), and what you add, change and delete | a copy of the edit world, then the game's code in its `OnStart`, as when it runs alone |
| The viewport's camera | the editor's: from above, or from the front for a side-view scene; pan and zoom | the world's own camera, with the game's backdrop and overlay |
| When it ends | when another scene opens or the editor closes; **Save All** keeps it | at **Stop**: the play world is thrown away |

**Play** gives the game a fresh world with a copy of the edit world's entities, as the scene would load, creates the game with the project's `CreateGame` and calls its `OnStart`. While it plays, the editor passes the frame callbacks to the game, and the application steps the play world. **Pause** stops both; **Step** runs one fixed step of both; **Stop** calls the game's `OnShutdown`, throws the play world away and clears the input actions the game added, so the next Play starts clean. The edit world stays as it was through all of it.

A game runs in the editor without changes. It needs only to undo in `OnShutdown` what it registered in `OnStart` (panels, console commands, settings), as a game should anyway.

## The viewport

The viewport follows the Main board. Along its top: the open scene, with how the view sees it ("top-down · ortho"), and **+**, which opens another scene. Below: the tools, the snaps, the view modes and **Show**.

| Part | Does |
| --- | --- |
| **Select**, **Move**, **Rotate**, **Scale** (Q, W, E, R) | the tool for the selection: Move shows an arrow along each world axis, Rotate a ring around the axis the view looks along, Scale a box at the end of each of the entity's own axes and one in the middle for all three. Drag a handle; the change is one undoable transaction with the `property.set` lines of the new transform. While play is paused, ejected or simulating, the gizmo moves the play world's entity, without history |
| Snaps **16**, **15°**, **0.25** | moves land on a 16 cm grid, turns on 15 degrees, scales on quarters; click to switch each one on or off |
| **Lit**, **Unlit**, **Wireframe**, **Lighting**, **Complexity** | how sprites draw: their pictures (Lit and Unlit are the same until lights exist), their edges, flat grey, or colored by how many sprites lie under each one, with a legend |
| **Show** | the grid, the sprites, the icons (a marker per entity, a camera shape for cameras), camera frames, the selection's bounds; then every [debug drawing](DebugDraw.md) category by group, such as the physics' colliders and contacts, kept in `debug.Show`. The choice lasts between runs |
| Navigation gizmo (bottom left) | the three axes as the view sees them; click a ball to look along that axis |
| View menu (beside it) | **Perspective** (5), **Top** (7), **Bottom** (Ctrl 7), **Front** (1), **Back** (Ctrl 1), **Right** (3), **Left** (Ctrl 3); beside the view's name, how to move |
| Dropping assets | while an asset that can be placed is dragged from the Content Browser, each pane is outlined; over one, a pill says what letting go does, such as **Place Ore.png**, and letting go places it there as one undo step and selects it. The game's camera takes no drops |
| Mouse | right or middle drag pans the orthographic views; in perspective, right drag orbits and middle drag pans; the wheel zooms toward the mouse (in perspective, toward the middle of the view); a click selects the sprite under it, or the nearest marker; Ctrl and a click adds it to the selection or takes it out |

Top looks down the world's Z axis with +X up and +Y to the right, as the 2D plane of a top-down scene; the grid lines lie a meter apart (ten when zoomed out), the axes in their colors (X red, Y green, Z blue). A camera's frame is drawn dashed, with its name and the size it shows. While the game plays, the viewport shows it through its own camera, in an amber frame, with a banner ("Playing in editor · changes are discarded on Stop") and the play stats: frames per second, the fixed step, the frame, the entities and the sprites drawn.

## Details

Details follows the Main board. While the game plays, a banner says that changes go to the play world and are gone at Stop.

| Part | Does |
| --- | --- |
| Name, **Active**, Id | the name; the switch that turns the entity off (it and its children are not drawn, and their behaviours do not run; it shows faintly in the editor's view); the lasting id, with a button that copies it, and where the entity is: its parent, its world and its folder |
| The PREFAB bar | for an entity of a [prefab](Prefabs.md) instance: the prefab, and **Select Asset**, **Revert**, **Apply** and **Unpack**; for a scene placed as an instance, the bar says SCENE and has no Apply. Its values then compare with the prefab's, not with the defaults: the changed marks and the arrow back are about the prefab's values. The root's Transform compares with the defaults, as each instance keeps its own place |
| Search, **Changed**, **Add** | the search keeps the properties whose names or categories hold the text; **Changed** keeps the values that differ from their defaults; **Add** offers every registered component and behaviour the entity does not have |
| **How Fields Map ›** | a table of how markers in code become fields: `EditAnywhere`, `VisibleAnywhere`, `Transient`, `Category`, the clamps, and each kind of value |
| A component or behaviour | a header that folds it, with the changed mark when any of its values differs, and **×** to remove it; then its properties, those with a `Category` under a CATEGORY · NAME header |
| A property | the changed mark, and a brighter label, when the value differs from its default, and an arrow at the end that sets it back. The field follows the [kind](Reflection.md#what-a-property-may-hold): vectors with red, green and blue edges for X, Y and Z; a slider for a number limited on both sides; a menu for an enum, an asset or an entity, with a pink edge when the asset or entity is missing. An asset's field shows the asset's small picture, and its menu lists only the assets of the property's kind (`AssetType`), by name, each with its picture and kind; resting on one shows its picture large. While an asset of its kind is dragged from the Content Browser, the field is outlined, and letting go on it sets it; a swatch and hex text for a color. A read-only value shows behind a lock, with "not saved" when it is transient |

Edits apply at once; a moved entity jumps to its new place instead of sliding there. Components that are not reflected are listed by name. **Delete Entity** destroys the entity and its children. A selected Outliner folder shows its name, which **Rename Folder** changes for every entity in it, and how many entities it holds.

In the edit world, each edit is one undoable transaction, from the press on a field to its release, with the command line that makes the same change (`property.set`, `property.reset`, `prefab.revert` on an instance, or `entity.rename`). The play world keeps no history; Stop throws its changes away.

## Many entities at once

The selection can hold several entities. The one picked last is the **primary**: the gizmo stands on it, and a single-entity action, such as Rename or Make Prefab, uses it.

| Where | Does |
| --- | --- |
| Outliner | a click selects the row alone; **Ctrl** and a click adds the row or takes it out; **Shift** and a click selects the rows from the primary one to the clicked one, in the order they show. A right click on a selected row keeps the selection, and its menu (Duplicate, Copy, Move to Folder, Delete) acts on all of it, with "N selected" at its top; the other items act on the clicked row |
| Viewport | **Ctrl** and a click adds the entity under the mouse or takes it out. The Move tool carries every selected entity by the same distance, in one undo step; an entity whose parent is selected moves with its parent. Rotate and Scale turn and size the primary one. **Focus on Selection** (F) looks at the middle of them all |
| Details | "N entities", their names, then the components that every one of them has. A value that differs between them shows **Multiple Values**; a click opens its field, with the primary entity's value. An edit sets the value on all of them, as one undo step with a `property.set` line for each entity |
| Commands | without `--entities`, `entity.delete`, `entity.move` and `edit.copy` take every selected entity, and so does `entity.duplicate` without `--entity`; **Del**, **Ctrl C** and **Ctrl D** work on the whole selection |

The console's `select Rock, Ship` selects entities by name or `#` and number; the last one is the primary.

## Scenes

The editor opens the project's startup scene, or the one `-Scene=Scenes/Arena` names, or an untitled scene. **Ctrl S** saves the objects that changed; an untitled scene asks for a name first, and becomes `Content/Scenes/<Name>`. Before New Scene, another scene or quitting would lose unsaved objects, the editor asks **Save changes before closing?** with Save All, Don't Save and Cancel. [Scenes](Scenes.md) describes the files.

## Prefab tabs

A prefab opens in a tab of its own above the viewport, beside the scene's: double-click it in the Content Browser, choose **Edit Prefab** on its right-click menu, or run `prefab.edit --prefab=Prefabs/Ship`. The tab shows the prefab alone, "prefab · isolated", with no scene around it; the view fits it, and a marker shows its pivot, the origin where an instance's place is.

- Each tab has its own world and its own undo history. The Outliner, Details, the viewport and History follow the active tab, and the selection starts empty when the tab changes; the Outliner and Details name the world "Prefab".
- The strip under the tabs names the prefab and its id, with **Browse**, which shows it in the Content Browser, and the **Collision** and **Pivot** switches.
- **Ctrl S** (Save All) writes every open document. A saved prefab's instances in the scene take its new values at once, keeping what they override.
- A tab with unsaved changes shows the changed mark; its **×** asks **Close without saving?** first. Quitting asks about every open document.
- **Play** always plays the scene: its tab comes forward first.

## The Instances panel

The Instances panel (Scene > Instances) lists the instances of the prefab in the active tab, or of the selected instance's prefab: the open scene's first, by name, then the other scenes that hold some, with how many. A row of the open scene opens to show each value the instance overrides, as the prefab's value → the instance's, with **Revert** (`prefab.revert --path`) and **Apply to Prefab** (`prefab.apply --path`), which every instance that did not override the value follows. **Select** shows the scene's tab with the instance selected. [What an instance overrides](Prefabs.md#what-an-instance-overrides) describes the list.

## Undo, the palette and History

**Ctrl Z** undoes the last change to the edit world and **Ctrl Y** makes it again; the Edit menu names what they take back. **Ctrl K**, or **Run a command…** in the menu bar, opens the command palette: type part of a command's title or id, choose it with the arrows, type its inputs if it needs them, and press Enter. The History panel lists each change with who made it (You, or the Console), how many commands it ran and when; a click shows the commands. [Commands and Undo](Commands.md) lists every command and shortcut.

## Play options

The arrow beside **Play** opens the play options:

- **Play in Viewport**: the game, through its own camera, with its controls.
- **Simulate**: the game's world runs, but the game gets no controls: its input actions are muted, and the view stays the editor's, to watch, select and move entities in the play world.
- **Play from Here**: the game is asked to start its player in the middle of the view, through `Application.GetPlayStart()`; Moon Miner starts its ship there.
- **Eject** (F8), while the game plays: the view leaves the game's camera where it was and moves freely, with picking and the gizmo on the play world, and the game's controls are muted. **Possess** (F8 again) gives the game its view and controls back.
- **Time Scale**: 0.1× to 2× game time, the setting `p.TimeScale`, for this run of the editor; the play stats show it as speed.

## Panes and bookmarks

The grid button at the end of the viewport's tool bar, or `view.layout --panes=2`, splits the viewport into one, two side by side, or four panes. Each pane has a camera of its own: new panes look from Front, Right and in perspective, at what the first one looks at. The pane last pressed in is the active one, outlined: the tools, keys and commands act on it. While the game plays through its camera, it takes the whole panel. The layout is kept between runs.

**Ctrl Shift 1** to **9** keeps the active pane's view in a bookmark of the open scene, and **Shift 1** to **9** goes back to it; the right-click menu has Bookmark This View and Go to Bookmark. Bookmarks belong to the user, in the setting `editor.ViewBookmarks`, not to the scene file, so they never show as unsaved changes; an untitled scene has none until it is saved.

## Piloting a camera

**Pilot** on the viewport's right-click menu, with a camera entity selected, or `view.pilot --entity=Camera`, looks through the camera: the view takes its place and fits its View Size to the picture's shorter side. Moving or zooming the view then moves the camera, through `property.set`, once each drag or turn of the wheel ends, so each move undoes. The strip above the tools says which camera moves, with **Stop Piloting**.

## The changed mark

A row whose value changed, or that is not saved yet, has one mark: a blue dot over the row's left edge, always the same few pixels in from the panel's edge, so the marks of every panel line up. It takes no room of its own: in the Outliner, whose rows reach the panel's edges, it lies over the start of the row; in Details, the strip between the panel's edge and the rows takes the row's stripe, selection and hover colors, and the mark lies on it. Outliner rows show it for entities with unsaved changes; Details shows it for each property that differs from its default (or from its prefab, for an instance) and for each component that has such a property; Project Settings and Console Variables show it for each setting a layer changed. It never moves the row's content, and no count or badge repeats it. `SUI::MarkRowChanged()` draws it ([UI](UI.md#tables-properties-logs-tabs)).

## The Content Browser

The project's `Content` folder, as the Assets board draws it, in a panel along the bottom. Bars between its three columns resize them with a drag; the gear before **Import…** sets how tall the folder rows are (Compact or Comfortable) and how big the tiles are (Small, Medium or Large). The widths and the choices are kept between runs (`editor.ContentBrowser.*` [settings](Settings.md)).

| Part | Does |
| --- | --- |
| The bar | the folder as a breadcrumb (a click goes up), the search by name or id, the view options (⚙), and **Import…**, which copies a file into the shown folder as a new asset |
| The filter row | with ⚙ → **Show Filters** on, a chip for each kind of asset chosen under **Filter Chips**, in the kind's color: bordered while off, filled while it filters; several filter together, and **Clear** turns them off. With the row hidden, only filters that are on show. Each kind keeps its color everywhere: Scene blue, Prefab cyan, Texture green, Flipbook teal, Sound violet, Font grey, Data amber, Input orange, Widget pink, Style sand |
| The folders | Content and every folder that holds assets, as a striped tree with a line down each level, with how many assets are in it and under it; a scene's folder is the scene, so it is not listed |
| The tiles | the assets of the folder and the folders under it, each with a picture of what it is, on its kind's tint: a texture itself, a flipbook playing, a prefab's sprites as it places them, a sound's waveform, and the kind's icon for the others (a map for a scene, Aa for a font, braces for data, a gamepad for input, a panel for a widget, a palette for a style). **Double-click a texture** to place it as a sprite in the middle of the view, one centimeter per pixel (one undoable change of four commands), and a flipbook as a sprite that plays it; **drag a tile** into the view to place it where it is let go (a texture, a flipbook, a prefab, or another scene as an instance), or onto an asset field in Details that takes its kind; **double-click a scene** to open it; **double-click a sound** to hear it |
| The selected asset | its kind and a line about it (a texture's size, a scene's number of object files), its path, its id with a copy button, and the `.meta` file that keeps the id. **Rename**, **Duplicate**, **Move…** (to a folder, or a new one) and **Delete**. **Referenced by** lists what points at it: the open scene's entities as they are now, the other scenes' objects, data and input files, and the project file, each with the field. **Depends on** lists what it points at |

Rename and Move keep the asset's id, so nothing that points at it breaks. A delete asks first; when references would break, it lists them and offers **Delete Anyway**. The files go to the project's `Saved/Deleted` folder, from where they can be put back by hand: asset changes are file changes, which the undo history does not hold. The open scene cannot be renamed, moved or deleted. Each action runs an [asset command](Commands.md#the-asset-commands), so the console and the palette can do the same. `content.browse --asset=Sprites/Ship.png` shows an asset here.

## Right-click menus

A right-click opens a menu of what is under the mouse, built from [commands](Commands.md) as the ContextMenus board asks: each item shows its command's title and shortcut, greys out with the reason when it cannot run (such as while the game plays), and its tooltip names the command. Main actions come first, then editing, creating and viewing, and deletes last, in red. Items for systems that are not built yet, such as lights, Snap to Floor, reimport, and sprite sheets, tilesets and materials, stay visible, greyed, with why.

| Where | Items |
| --- | --- |
| An entity in the Outliner | Rename (F2, in place), Duplicate, Copy, Paste as Child; Create Child (an empty entity, a sprite, or an instance of a prefab), Move to Folder (a folder of the scene, out of its folder, or a new one), Prefab (Make Prefab from This, or for an instance: Select Prefab Asset, Revert Overrides, Apply Overrides to Prefab, Unpack; a scene placed as an instance has no Apply); Focus in Viewport, Show References, Switch Off or On; Delete |
| A folder in the Outliner | Rename Folder… (in Details), Fold or Unfold, **Remove Folder, Keep Entities** |
| The Outliner's empty space | Create Entity, Create Sprite, Paste, Show Folders, Unfold All |
| The viewport | what is under the mouse is selected first. Place Here (an empty entity, a sprite, a camera or a prefab at the clicked spot); Align to Grid, Reset Rotation, Snap to Floor; Group into Folder, Make Prefab from Selection; Focus on Selection, Pilot (with a camera selected), Bookmark This View, Go to Bookmark |
| An asset in the Content Browser | Open Scene or Edit Prefab, Place in Scene, Play Sound, or Open in Default App; Show in Folder, Rename, Duplicate; Reimport, Reimport with New File…, Create; Show References, Copy GUID; Delete |
| A property's label in Details | Reset to Default (with the default), Copy Value, Paste Value (from the clipboard's text), Copy Property Path; Show in C++ Source, which opens the file where the member is declared and names the line; Revert to Prefab Value (with the prefab's value), for an entity of a prefab instance |

## Project Settings

**Edit → Project Settings…** (or **Editor Preferences…**) opens the window of the ProjectSettings board as a tab beside the viewport; `settings.open --section=rendering` opens it on a section.

| Part | Does |
| --- | --- |
| The sections | **General** (the project's name, version and description) and **Maps & Startup** (the startup scene and data) from the project file; then a section for each area of registered [settings](Settings.md), such as Logging (`log`), Physics (`p`) and Rendering (`r`); under Editor Preferences, **Appearance** (`ui`), **Editor** (`editor`) and **Keyboard Shortcuts** |
| The bar | a search over every section, **Modified** for only the values that a layer changed, and **Write to**: the project's file, the platform's file or the user's own. Editor Preferences always go to the user's file |
| A setting | its value (a checkbox, a choice of options, or a field that applies on Enter), the layer it comes from as a chip, an arrow that takes the target layer's value away, and an arrow that unfolds what each layer holds, the one in use bright. A read-only value shows behind a lock and applies at the next start |
| Keyboard Shortcuts | every command with keys, its id and its keys. Click the keys, then press new ones; Esc cancels, Backspace takes the keys away. Keys that two commands share show red, with the other command's name |

## Commands

Every [command](Commands.md#the-editors-commands) runs from the console by its id, with `--name=value` arguments, and from `-Exec`, for example `-Exec="play.start;play.pause;play.step"` or `-Exec="entity.create --name=Rock;component.add --component=Sprite"`. The play controls:

| Command | Keys | Does |
| --- | --- | --- |
| `play.start` | Alt P | Play |
| `play.pause` | | Pause, or let the game run again |
| `play.step` | | while paused, one fixed step |
| `play.stop` | Esc | Stop; Esc works even while the game has the keyboard |
| `play.start --simulate`, `play.start --here` | | Simulate; Play from Here |
| `play.eject` | F8 | Eject from the game's camera, or Possess it again |
| `play.timeScale --scale=0.5` | | how fast game time runs |

`select <name>` selects the first entity of the shown world with that name, and `select Rock, Ship` several, the last one primary; selecting changes nothing, so it is a console command only.

## How it is built

| Part | Where |
| --- | --- |
| `RunEditorProgram` | `EditorProgram.h`: reads the project as the game does (`MakeProjectApplicationDesc`), then opens the application with the editor's settings |
| `MEditor` | the [application client](EngineModule.md#mapplicationclient-and-mgame) that owns the edit world, its history and the commands, the game while it plays, the selection and the panels |
| Tool folders | every tool is a [tool folder](CodingStandard.md#module-layout) in the editor module: an `S` class in `Private/<Tool>/UI/` only draws; an `F` library of static functions (header in `Public/<Tool>/Library/`, code in `Private/<Tool>/Library/`) does every step; and `F` data in `Public/<Tool>/Data/` is the tool's state, which only the library writes. The tools are listed below |
| `OutlinerPanel/` | `SOutlinerPanel`, `FOutliner`, `FOutlinerData`: gathering and filtering the rows, Ctrl and Shift clicks, folding, renaming, folders and the row menus |
| `DetailsPanel/` | `SDetailsPanel`, `FDetails`, `FDetailsData`: the selection's components, edits of one or many entities, Changed, Add and the property menus |
| `ViewportPanel/` | `SViewportPanel`, `FViewport`, `FViewportData`: the camera and its seven views, picking, the gizmo's drags, the sprites, grid and overlays as views, the navigation gizmo and the viewport's menus. `MEditorViewCamera` is the editor's camera, and `FViewBookmarks` the saved views. The panel keeps only the picture it renders into |
| `ContentBrowserPanel/` | `SContentBrowserPanel`, `FContentBrowser`, `FContentBrowserData`: folders, filters, tiles and the asset menu |
| `HistoryPanel/`, `CommandsPanel/`, `ProblemsPanel/`, `AgentPanel/`, `PrefabInstancesPanel/` | the undo history, the recent commands, the problems list, the agent session and a prefab's instances, each with its `S` panel, `F` library and data |
| `CommandPalette/`, `SceneDialogs/`, `ProjectSettingsPanel/` | the palette, the scene dialogs (open, save, unsaved work) and the Project Settings pages |
| `Documents/`, `Restart/` | `MEditorDocument`, an open scene or prefab tab; `FEditorSessions`, what the editor keeps across a restart |
| `MainWindow/` | `SEditorToolbar`, `SEditorStatusBar`, `FMainWindow`, `FMainWindowData`: the menu bar and the status bar |
| `Common/` | what several tools share: menus as items (`FMenuItem`, `FMenus`, drawn by `SMenuList`), the property grid (`FProperties`, drawn by `SPropertyGrid`), pictures of assets for tiles and pickers (`FAssetThumbnails` with `FAssetThumbnailData`, drawn by `SAssetThumbnail`), placing assets in the world (`FAssetPlacement`, which also names the drag that carries an asset) and `FEditorText` |
| `MTransactions`, `MCommands`, `FWorldCommands` | the [undo history and the commands](Commands.md), in the Authoring module; the editor owns one of each for the edit world |
| `MSceneDocument`, `FSceneCommands`, `SSceneDialogs` | the open [scene](Scenes.md), its commands, and the dialogs that open, save and ask before work is lost |
| `<Project>Editor` | made by [`engine_project`](BuildSystem.md#engine_project) from a generated `main()`, EditorProgram and the project's modules |

The application gives an editor what it needs: `FApplicationDesc::DeveloperTools = EDeveloperTools::Docked` keeps the developer panels without the overlay's menu bar, `DefaultLayout` picks the starting layout, `bDrawWorld = false` lets the client draw the world itself, and `SetWorldRunning`, `StepWorld` and `ResetWorld` pause, step and replace the game's world ([Engine Module](EngineModule.md#while-running)). The viewport draws into a [render target](EngineModule.md#mrenderer) and shows it with `SUI::Image`.

## What comes next

Later: mouse input for games in the viewport, several scenes in tabs, reimport and crash recovery.
