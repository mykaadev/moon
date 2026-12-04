# Editor

Each project has its own editor, `<Project>Editor`, built from the same gameplay code as the game. It opens the project's scenes, edits entities, components and behaviors, lists the assets, and plays the game inside its viewport. Every change is a command, so every change can be undone.

![The editor playing Moon Miner: the Outliner lists the play world, and the game's own Moon Miner panel shows the run](../Images/Reference-Editor.png)

## Two worlds

| | Stopped | Playing |
| --- | --- | --- |
| The world shown | the **edit world**: the open scene, as you change it | the **play world**: a copy of the edit world, running the game's code |
| The camera | the editor's own: Top, Front, Right… or perspective | the game's camera, in an amber frame |
| Changes | saved with **Save All** (Ctrl S); undo with Ctrl Z | gone at **Stop** |

**Play** (Alt P) copies the edit world into a fresh play world and starts the game in it, as if it ran alone. The arrow beside it offers **Simulate** (the world runs, the game gets no controls, the view stays the editor's), **Play from Here**, and the time scale. **Eject** (F8) frees the view while the game plays; **Stop** (Esc) throws the play world away.

## The panels

| Panel | Shows |
| --- | --- |
| **Viewport** | the shown world: tools Q W E R (select, move, rotate, scale), snaps, **Unlit** or **Wireframe**, **Show** for the grid and debug drawings, up to four panes |
| **Outliner** | the entities as a tree, with folders, search and filters |
| **Details** | the selected entity: name, **Active**, id, its components, then its behaviors in the order they run; **Add** offers both |
| **World Settings** | the open scene's own settings: its 2D plane, background, gravity, and each scene subsystem's settings |
| **Scenes** | the project's scenes; a click opens one |
| **Content Browser** | the assets by folder (Ctrl Space). Drag one into the viewport: it follows the mouse and lands where you let go |
| **Commands**, **History** | the latest commands with who ran them; the undo history of the edit world |
| **Problems** | references to missing assets or entities, with a fix |
| **Instances** | where a prefab is used and what each instance overrides |
| **Output Log**, **Insights**, **Stats**, **Console Variables**, **Input** | the engine's [tool panels](ToolUI.md) |

A blue dot at a row's left edge marks an unsaved entity or a changed value. **Window** reopens closed panels and switches layouts. Files changed by other programs reload by themselves.

Prefabs open in tabs of their own above the viewport, each with its own world and undo history; **Simulate** in the tab's strip runs the prefab alone. See [Scenes and Prefabs](ScenesAndPrefabs.md).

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

A transaction keeps each touched entity's saved values before and after; undo puts the "before" back. An entity that undo brings back keeps its id, so references to it still work. The play world keeps no history.

**Ctrl K** opens the command palette: type part of a command's name, fill its inputs, press Enter. The palette shows the same line for the console, so anything you click can be typed or scripted.

| Keys | Does |
| --- | --- |
| Ctrl Z, Ctrl Y | undo, redo |
| Ctrl S | save everything that changed |
| Ctrl D, Del, Ctrl C, Ctrl V | duplicate, delete, copy, paste the selection |
| Ctrl B, Ctrl Shift B | build and run the game; build only |
| Ctrl Alt R | rebuild the editor and restart it where you were |

## The command-line tool

`<Project>CLI`, such as `MoonMinerCLI`, runs the same commands without a window, for scripts and agents:

```sh
MoonMinerCLI -Scene=Scenes/Moon -Save "entity.create --name=Rock" "component.add --component=Sprite"
```

`-Session` reads commands one per line from standard input, `-Json` answers in JSON, `-Save` saves at the end, and `help` lists every command. It exits with 1 when a command fails.

## Next

[Guide 5](../Guides/05-UsingTheEditor.md) builds a small scene in the editor and plays it.
