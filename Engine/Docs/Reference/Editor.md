# Editor

Each project has its own editor, `<Project>Editor`, built next to the game from the same gameplay modules. It shows a world from above, lists its entities, edits their components, lists the project's assets, and plays the game inside its viewport. Every change to the edit world is a [command](Commands.md) and can be undone. [Guide 12](../Guides/12-UsingTheEditor.md) walks through it, and the [editor shell design](../Design/EditorShell.md) explains the decisions.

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
| Menu bar | **Moon** and the project's name, then the menus: **File** (New Level, Open Level, Save All, Save Level As…, Set as Startup Level, Quit), **Edit** (Undo, Redo, Duplicate, Delete, Run a Command…, History), **Window** (every panel, and the [layouts](UI.md#layouts)), **View** (density, UI scale, the drawer), **Entity** (create, duplicate, delete, add and remove components), **Build** (Build & Run, Build, Cancel Build, the configuration), **Tools** (Run a Command…, History, Agent Session, Insights, Console Variables, Input) and **Help** (Documentation, Engine Guide, Keyboard Shortcuts, About Moon). The play controls sit in the middle of the free room. At the end: **Run a command…**, the **Agent** chip, **Insights**, the build configuration (**Development ▾**), **Save** with the number of unsaved objects, **Build & Run**, and the layout in use. Menu items show their commands' shortcuts and grey out while a command cannot run |
| **Viewport** (`Level.Viewport`) | the shown world, drawn into a picture |
| **Outliner** (`Level.Outliner`) | the level's name, then the shown world's entities, children under their parents, with a search |
| **Details** (`Level.Details`) | the selected entity: its name and each of its components, with their properties |
| **History** (`Level.History`) | the edit world's changes, the newest first, with Undo and Redo; opened from **Edit → History** |
| **Agent Session** (`Tools.Agent`) | whether an AI agent is connected, and what it may do without asking: Ask every time, Ask for deletes or Allow all. No agent can connect until the CLI's session mode exists (roadmap step 5) |
| The drawer | along the bottom, with four tabs: **Content** (the project's assets), **Output** (the log), **Commands** (the latest commands, with when, who and what they did, and the way to the full History) and **Problems** (references that point at nothing, and sprites without a transform, each with Select and a fix). A count beside a tab tells how many are new or waiting. **Ctrl Space** hides it to its tabs and shows it again |
| The status bar | what the editor does (Ready, Playing, Paused, Building with its progress, Build failed), the level and its number of entities, the editor's own configuration and compiler, and the branch of the project's repository |
| **Content Browser** (`Assets.ContentBrowser`), **Output Log**, **Stats**, **Insights**, **Console Variables**, **Input** | panels that **Window** opens; the drawer already shows the Content Browser and the Output Log. The console opens with **`** as in a game |

The editor starts with the "Level design" layout: the viewport in the middle, the Outliner over the Details on the right, the drawer below. **Window → Reset to Level design** brings it back. The editor keeps its own layout and settings, apart from the game's (`<Project>Editor.toml` in the user's folder).

## Building and running the game

**Build & Run** (Ctrl B) builds the project's game with the configuration chosen in the menu bar (**Development ▾**, or **Build → Configuration**), then starts it in its own window. **Build** (Ctrl Shift B) builds without starting it. Only the game is built, never the editor that runs, so the editor keeps going; play in the editor still runs the game it was built with. While a build runs, the status bar shows its progress and the button becomes **Cancel Build**; the compiler's errors and warnings go to the Output. A failed build opens a dialog with its first errors and **Show output**.

## Two worlds

| | Stopped | Playing |
| --- | --- | --- |
| The shown world | the **edit world**, the editor's own | the **play world**: the game's world |
| What fills it | the open [level](Levels.md), and what you add, change and delete | a copy of the edit world, then the game's code in its `OnStart`, as when it runs alone |
| The viewport's camera | the editor's: from above, pan and zoom | the world's own camera, with the game's backdrop and overlay |
| When it ends | when another level opens or the editor closes; **Save All** keeps it | at **Stop**: the play world is thrown away |

**Play** gives the game a fresh world with a copy of the edit world's entities, as the level would load, creates the game with the project's `CreateGame` and calls its `OnStart`. While it plays, the editor passes the frame callbacks to the game, and the application steps the play world. **Pause** stops both; **Step** runs one fixed step of both; **Stop** calls the game's `OnShutdown`, throws the play world away and clears the input actions the game added, so the next Play starts clean. The edit world stays as it was through all of it.

A game runs in the editor without changes. It needs only to undo in `OnShutdown` what it registered in `OnStart` (panels, console commands, settings), as a game should anyway.

## The viewport

| Do | To |
| --- | --- |
| drag with the right or middle button | pan (stopped) |
| turn the wheel | zoom toward the mouse (stopped) |
| click | select the entity under the mouse: a sprite, or the marker of an entity without one |
| click in it, then use the keys | play: while the viewport has focus, keys go to the game |

The viewport shows the 2D plane from above, as the [world renderer](World.md#drawing-sprites-and-cameras) draws it: world +X up and +Y right, a line every meter (every ten when zoomed out), brighter lines on the axes. Every entity shows as a small circle; the selected one is larger, in the accent color, with a second circle as large as its sprite. While playing, the viewport has an amber frame and only the selected entity is marked. The corner says which world it shows.

## Details

Details shows the selected entity's name, then each of its [reflected](Reflection.md) components, in the order they were registered, with a row for each visible property: a checkbox, number fields, roll, pitch and yaw for a rotation, a color picker, or a menu of assets for an asset id. Read-only properties are greyed; a value that differs from its default has an arrow that sets it back. Edits apply at once; a moved entity jumps to its new place instead of sliding there. Components that are not reflected are listed by name. The **×** beside a component's name removes it; **Add Component** offers every registered component the entity does not have; **Delete Entity** destroys the entity and its children.

In the edit world, each edit is one undoable transaction, from the press on a field to its release, with the command line that makes the same change (`property.set`, `property.reset` or `entity.rename`). The play world keeps no history; Stop throws its changes away.

## Levels

The editor opens the project's startup level, or the one `-Level=Levels/Arena` names, or an untitled level. **Ctrl S** saves the objects that changed; an untitled level asks for a name first, and becomes `Content/Levels/<Name>`. Before New Level, another level or quitting would lose unsaved objects, the editor asks **Save changes before closing?** with Save all, Don't save and Cancel. [Levels](Levels.md) describes the files.

## Undo, the palette and History

**Ctrl Z** undoes the last change to the edit world and **Ctrl Y** makes it again; the Edit menu names what they take back. **Ctrl K**, or **Run a command…** in the menu bar, opens the command palette: type part of a command's title or id, choose it with the arrows, type its inputs if it needs them, and press Enter. The History panel lists each change with who made it (You, or the Console), how many commands it ran and when; a click shows the commands. [Commands and Undo](Commands.md) lists every command and shortcut.

## The Content Browser

Every asset of the project's `Content` folder, as tiles: a picture for each texture, the kind of asset for the others, with the name and the kind below. Type in the search to filter by path; hover a tile for its path. **Double-click a texture** to place it as a sprite in the middle of the view, one centimeter per pixel; in the edit world this is one undoable change made of four commands. **Double-click a level** to open it.

## Commands

Every [command](Commands.md#the-editors-commands) runs from the console by its id, with `--name=value` arguments, and from `-Exec`, for example `-Exec="play.start;play.pause;play.step"` or `-Exec="entity.create --name=Rock;component.add --component=Sprite"`. The play controls:

| Command | Keys | Does |
| --- | --- | --- |
| `play.start` | Alt P | Play |
| `play.pause` | | Pause, or let the game run again |
| `play.step` | | while paused, one fixed step |
| `play.stop` | Esc | Stop; Esc works even while the game has the keyboard |

`select <name>` selects the first entity of the shown world with that name; selecting changes nothing, so it is a console command only.

## How it is built

| Part | Where |
| --- | --- |
| `RunEditorProgram` | `Engine/Source/Programs/Editor/Public/EditorProgram.h`: reads the project as the game does (`MakeProjectApplicationDesc`), then opens the application with the editor's settings |
| `MEditor` | the [application client](EngineModule.md#mapplicationclient-and-mgame) that owns the edit world, its history and the commands, the game while it plays, the selection and the panels |
| `SEditorToolbar`, `SViewportPanel`, `SOutlinerPanel`, `SDetailsPanel`, `SContentBrowserPanel`, `SHistoryPanel`, `SCommandPalette` | the menu bar, the panels and the palette, each in `Programs/Editor/Private` |
| `MTransactions`, `MCommands`, `FWorldCommands` | the [undo history and the commands](Commands.md), in the Authoring module; the editor owns one of each for the edit world |
| `MLevelDocument`, `FLevelCommands`, `SLevelDialogs` | the open [level](Levels.md), its commands, and the dialogs that open, save and ask before work is lost |
| `<Project>Editor` | made by [`engine_project`](BuildSystem.md#engine_project) from a generated `main()`, EditorProgram and the project's modules |

The application gives an editor what it needs: `FApplicationDesc::DeveloperTools = EDeveloperTools::Docked` keeps the developer panels without the overlay's menu bar, `DefaultLayout` picks the starting layout, `bDrawWorld = false` lets the client draw the world itself, and `SetWorldRunning`, `StepWorld` and `ResetWorld` pause, step and replace the game's world ([Engine Module](EngineModule.md#while-running)). The viewport draws into a [render target](EngineModule.md#mrenderer) and shows it with `SUI::Image`.

## What comes next

Later: transform gizmos and snapping, view modes, the Show menu and the navigation gizmo, mouse input for games in the viewport, several levels in tabs, and Build & Run from the editor.
