# Commands and Undo

Every change to the edit world is a command: something with an id, typed inputs and a title, that a person, the console or a tool runs the same way, and that lands in the undo history. The command registry and the history live in the Authoring module (`Engine/Source/Developer/Authoring`), which only tools link. [Guide 14](../Guides/14-CommandsAndUndo.md) builds a small scene with commands and undoes it; the [design notes](../Design/CommandsAndUndo.md) explain the choices.

## How it works

Every change to the edit world goes down one path:

```
Details field ─┐
menu, shortcut ├─▶ command (id + inputs) ─▶ checked ─▶ transaction ─▶ the world changes ─▶ History
console line  ─┤                                       before: each touched entity as text
tool, script  ─┘                                       after:  the same entities as text
```

- **A command is the only way in.** Dragging a field in Details, choosing a menu item and typing a line in the console all run the same command with the same inputs. What a person can do, a line of text can do, so scripts and tools change scenes exactly as people do.
- **Undo keeps snapshots, not undo code.** Before a change, the transaction writes each entity it will touch as text, the same text a scene file holds; after, it writes them again. Undo reads the "before" texts back, redo the "after" texts. A command never says how to undo itself, so every command can be undone as soon as it exists.

| Gives | Because |
| --- | --- |
| **Everything undoes** | a snapshot holds the whole entity, whatever the command did to it |
| **One behavior everywhere** | a person, the console and a tool all go through the same checks, so none of them can do what another cannot |
| **A readable history** | each transaction keeps the command lines that made it, which History shows and the console can run again |

| Costs | So |
| --- | --- |
| **Say what you touch** | code that changes entities inside a transaction calls `Modify` on each before changing it, or `Created` after making one. An entity it was not told about is not in the snapshot, and its change does not undo |
| **Large changes keep large snapshots** | a transaction over thousands of entities writes each one as text twice; the history keeps the last 100 |
| **Only saved data comes back** | a snapshot holds what a scene file holds: transient properties and unregistered components or behaviours are not restored by undo |
| **The play world has no history** | while the game plays, changes apply at once, and Stop throws them away |

**How to use it:** to change the edit world from tool code, run a command rather than changing the entities directly, and group several commands that make one change into one [transaction](#transactions), so they undo together. Write a [new command](#writing-a-command) when a change has no command yet.

## Running a command

A command line is the id, then `--name=value` arguments:

```text
entity.create --name=Rock --location=[0, 120, 0]
property.set --entity=Rock --path=Sprite.Tint --value="#FF8000FF"
entity.delete --entities=Rock,Pebble
```

| Rule | Example |
| --- | --- |
| A value may hold spaces: a word without dashes continues the value before it | `--name=Big Rock` |
| `--name` alone means `true` | `--quiet` |
| An entity is named by its name (the first entity with it) or by `#` and its number | `--entity=Ship`, `--entity=#1048577` |
| Without `--entity`, a command uses the selected entity; without `--entities`, every selected entity | `entity.duplicate`, `entity.delete` |
| Values are written as saved files write them ([property text](Reflection.md#saving-as-text)) | `1.5`, `[0, 120, 0]`, `"#FF8000FF"`, `"Text"` |

The same line runs from the editor's console, from `-Exec` (several lines joined with `;`), from the command palette's inputs field, and from the project's [command-line tool](CLI.md), `<Project>CLI`, without a window. Before a command runs, its arguments are checked: an unknown input or a missing required one fails with the command's usage, and so does a command that cannot run now, such as `entity.create` while the game plays.

## The world's commands

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `entity.create` | Create Entity | `name`, `parent`, `location` | adds an entity with a transform, named "Entity" or the name given, with a number after it when another entity has it |
| `entity.rename` | Rename Entity | `entity`, `name` (required) | changes the name |
| `entity.delete` | Delete Entities | `entities`: names or numbers, separated by commas | removes the entities and their children |
| `entity.duplicate` | Duplicate Entity | `entity` | adds a copy with every registered component, under the same parent, named "Rock 2" after "Rock"; without `entity`, a copy of each selected entity, all in one undo step, and the copies become the selection |
| `entity.move` | Move to Folder | `entities`, `folder` | puts entities in an Outliner folder, or takes them out without `folder`; folders only organise the Outliner |
| `folder.rename` | Rename Folder | `folder`, `name` (required) | renames a folder for every entity in it |
| `entity.setActive` | Set Active | `entity`, `active` (required: `true` or `false`) | switches an entity on or off; one that is off is not drawn, nor are its children, and their behaviours do not run |
| `entity.references` | Show References | `entity` | lists the entities whose components point at an entity (Alt Shift R) |
| `entity.list` | List Entities | | lists the world's entities: name and number, id, components, parent, folder |
| `entity.show` | Show Entity | `entity` | shows an entity as its object file would hold it |
| `edit.copy` | Copy | `entities` | puts entities and their children on the clipboard as object text (Ctrl C) |
| `edit.paste` | Paste | `parent` | makes the copied entities again with new ids, beside the originals or under `parent` (Ctrl V) |
| `component.add` | Add Component | `entity`, `component` (required) | gives the entity a registered component with its default values. A component is named by its key in object files (`Body2D`), its display name (`Body 2D`) or its type (`FBody2DComponent`); so is the first part of a property path |
| `component.remove` | Remove Component | `entity`, `component` (required) | takes it away; every entity keeps its name component |
| `property.set` | Set Property | `entity`, `path`, `value` (required) | writes one property that `EditAnywhere` marks; the value's form and `ClampMin` and `ClampMax` are checked first, and a wrong value leaves the property as it was. An entity reference also takes an entity's name or number, such as `--value=Camera`, and saves its id |
| `property.reset` | Reset to Default | `entity`, `path` (required) | sets the property back to its type's default |

A component is named by its name for people or its type, `Sprite` or `FSpriteComponent`; a path is the component, then property names, such as `Sprite.Tint` or `Transform.Local.Location`. Every one of them is undoable.

## The asset commands

`FAssetCommands` (Authoring, `Commands/Library/FAssetCommands.h`) changes the project's assets as files. An asset is named by its id or by its path in `Content`, such as `Sprites/Ship.png`; a scene also by its folder, `Scenes/Arena`. They change files, not the world, so they have no undo, and they cannot run while the game plays.

| Id | Title | Inputs | Does |
| --- | --- | --- | --- |
| `asset.import` | Import Asset | `file` (required), `folder` | copies a file (`.png`, `.wav`, `.ttf`, `.toml`, `.input`) into a folder of Content and gives it a `.meta` file with a new id; a name that is taken gets `_2` |
| `asset.rename` | Rename Asset | `asset`, `name` (required) | renames the file and its `.meta` file, which keeps the id; a scene's folder and file both take the name |
| `asset.duplicate` | Duplicate Asset | `asset` | copies the asset beside it as `<name>_2`, with a new id; a scene copies its folder and objects |
| `asset.move` | Move Asset | `asset`, `folder` | moves the asset, and its `.meta` file, to a folder of Content (the top without `folder`); it keeps its id |
| `asset.delete` | Delete Asset | `asset`, `force` | moves the files to the project's `Saved/Deleted` folder. While something points at the asset it refuses and names the references; `--force` deletes anyway |

The open scene cannot be renamed, moved or deleted. `FAssetCommands::FindReferences(Id, Context)` returns every place that points at an asset, each with where it is (`Scenes/Arena › Ship`, `GameData.toml`, `MoonMiner.project`) and the field (`Sprite.Texture`); `FindDependencies` returns what an asset points at.

## The prefab commands

`prefab.create`, `prefab.place`, `prefab.apply`, `prefab.revert`, `prefab.unpack` and `prefab.edit` make prefabs, place instances of prefabs and of scenes, move values between an instance and its prefab, and open a prefab to edit it on its own. [Prefabs](Prefabs.md#commands) describes them.

## The editor's commands

| Id | Title | Keys | Does |
| --- | --- | --- | --- |
| `edit.undo` | Undo | Ctrl Z | takes back the last change to the edit world |
| `edit.redo` | Redo | Ctrl Y | makes the last undone change again |
| `palette.open` | Run a Command | Ctrl K | opens the command palette |
| `editor.rebuildRestart` | Rebuild and Restart Editor | Ctrl Alt R | builds the editor, then starts it again with the same scene, tabs, selection and views |
| `editor.restart` | Restart Editor | | starts the editor again with the same scene, tabs, selection and views, without building |
| `play.start` | Play in Editor | Alt P | runs the game in the viewport; `--simulate` runs it without its controls, with the view free; `--here` starts the player in the middle of the view |
| `play.pause` | Pause or Resume | | pauses the game, or lets it run again |
| `play.step` | Step One Frame | | while paused, one fixed step |
| `play.stop` | Stop | Esc | ends the game and throws its world away |
| `play.eject` | Eject or Possess | F8 | leaves the game's camera for the editor's free view, muting the game's controls; again, gives them back |
| `play.timeScale` | Set Time Scale | | `--scale=0.5`: how fast game time runs, for this run of the editor |
| `file.quit` | Quit | | closes the editor, after asking when the scene has unsaved objects |
| `scene.new`, `scene.open`, `scene.saveAs`, `file.saveAll`, `scene.setStartup` | | Ctrl O, Ctrl S | the [scene commands](Scenes.md#commands) |
| `entity.create`, `entity.delete`, `entity.duplicate` | | Ctrl Shift N, Del, Ctrl D | as above, on the selection |
| `outliner.rename` | Rename | F2 | renames the selected entity in place, in the Outliner |
| `view.focus` | Focus on Selection | F | moves the view so the selected entity is in its middle |
| `view.pilot` | Pilot Camera | | `--entity=Camera`, or the selection: the view looks through a camera entity, and moving or zooming the view moves it, through `property.set` |
| `view.stopPiloting` | Stop Piloting | | stops looking through the piloted camera |
| `view.layout` | Viewport Layout | | `--panes=1`, `2` or `4`: how many panes the viewport shows |
| `view.bookmark1` to `view.bookmark9` | Set Bookmark 1 to 9 | Ctrl Shift 1 to 9 | keeps the view in a bookmark of the open scene |
| `view.goToBookmark1` to `view.goToBookmark9` | Go to Bookmark 1 to 9 | Shift 1 to 9 | moves the view to the bookmark |
| `build.run` | Build & Run | Ctrl B | builds the game with the chosen configuration and starts it |
| `build.build` | Build | Ctrl Shift B | builds the game without starting it |
| `build.cancel` | Cancel Build | | stops the running build |
| `content.toggle` | Show or Hide Content | Ctrl Space | brings the Content Browser to the front, or closes it when it is in front already |
| `panel.show` | Show Panel | | opens a panel and brings it to the front: `--panel=Scene.WorldSettings` |
| `content.browse` | Browse to Asset | | shows an asset in the Content Browser, selected: `--asset=Sprites/Ship.png` |
| `settings.open` | Project Settings | | opens [Project Settings](Editor.md#project-settings) on a section: `--section=physics` |
| `tool.select`, `tool.move`, `tool.rotate`, `tool.scale` | Select Tool … | Q, W, E, R | the viewport's tool |
| `view.perspective`, `view.top`, `view.bottom`, `view.front`, `view.back`, `view.right`, `view.left` | Perspective View … | 5, 7, Ctrl 7, 1, Ctrl 1, 3, Ctrl 3 | where the viewport looks from |
| `view.mode` | View Mode | | `--mode=Lit`, `Unlit`, `Wireframe`, `Lighting` or `Complexity` |

Shortcuts are written as the names of their keys, modifiers first: `Ctrl Shift N`, `Del`, `F2`, `Alt P`. They do nothing while a text field has the keyboard; while the game has it, only the play controls listen, so Esc still stops the game.

## Writing a command

```cpp
Commands.Register({
    .Id = "entity.hide",
    .Title = "Hide Entity",
    .Category = "Entity",
    .Description = "Makes the entity's sprite invisible.",
    .Inputs = {{.Name = "entity", .Type = "entity", .bRequired = true}},
    .bUndoable = true,
    .Run = [&Commands](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        MWorld& World = Commands.GetTransactions().GetWorld();
        const TResult<MEntity> Entity = FWorldCommands::FindEntity(World, *Arguments.Find("entity"));
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        Commands.GetTransactions().Modify(*Entity);   // before the change
        Entity->Get<FSpriteComponent>().bVisible = false;
        return FCommandResult{.Message = "Hidden.", .Entity = *Entity};
    },
});
```

| `FCommandDesc` field | Is |
| --- | --- |
| `Id` | an area and a verb: `entity.create` |
| `Title`, `Category`, `Description` | for people: the palette, menus and History |
| `Shortcut` | the keys that run it, or empty |
| `Inputs` | `FCommandInput`s: `Name`, `Type` (for people and tools), `bRequired`, `Description` |
| `bUndoable` | it changes the document, so it runs inside a transaction titled with its `Title`, and its line goes into History |
| `bDestructive` | it removes things; the palette marks it "deletes" |
| `CanRun` | false while it cannot run; null when it always can |
| `Run` | the work; its inputs are checked first, and it checks their values |

| `MCommands` | Does |
| --- | --- |
| `Register(Command)`, `Unregister(Id)` | adds or removes a command; an id is registered once |
| `Run(Id, Arguments, Source)`, `RunLine(Line, Source)` | checks, then runs; returns the `FCommandResult` or the error |
| `CanRun(Id)`, `Find(Id)`, `GetCommands()` | for menus, the palette and tools |
| `GetUsage(Command)` | the line to type, such as `entity.rename [--entity=<entity>] --name=<FString>` |

## Transactions

`MTransactions` is the undo history of one world. A change happens inside a transaction: `Begin` it, call `Modify` on each entity before changing it, or `Created` after making one, make the change, and `End` it. `MScopedTransaction` ends it at the end of a scope. Transactions nest: a command run while one is open joins it, so several commands undo as one, as when the Content Browser places a texture.

```cpp
const MScopedTransaction Transaction(Transactions, "Place Ship.png", EChangeSource::Editor);
Commands.Run("entity.create", MCommandArguments().Set("name", "Ship"), EChangeSource::Editor);
Commands.Run("component.add", MCommandArguments().Set("component", "Sprite"), EChangeSource::Editor);
```

| What a transaction keeps | |
| --- | --- |
| for each entity it was told about, and its children | whether it exists, its name, its parent, and the text of each registered component, before and after |
| what it does not keep | transient properties, and components that are not registered: undoing a deletion brings back the registered components only |
| when it is kept | at the outermost `End`, when an entity changed; a transaction that changed nothing is dropped, and a new one forgets the undone ones |
| how many | the last 100 |

`Undo` sets every entity back as it was before the last transaction, and `Redo` as it was after; an entity that was deleted comes back with the number it had ([`MWorld::RestoreEntity`](World.md#worlds-in-tools)), so later transactions and commands still find it. `GetInfo(Index)` gives History its `FTransactionInfo`: the title, the source (`Editor` or `Console`), the time and the command lines; `GetDoneCount()` says how many are done.

## In the editor

| Part | Does |
| --- | --- |
| **Edit** menu | Undo and Redo with the title of what they take back, Duplicate, Delete, Run a Command…, History |
| **Run a command…** in the menu bar, or Ctrl K | the command palette: a search over titles, ids and categories; the chosen command's description, its inputs as a schema, an inputs field, and the same line for the console; Enter, Run or a double click runs it |
| **History** (`Scene.History`) | the transactions, the newest first, with who made each one, how many commands and when; a click shows the command lines; undone ones are struck through above a line that marks where the world is |
| **Details** | each edit is a transaction from the press on a field to its release, with the `property.set`, `property.reset` or `entity.rename` line that makes the same change |

The play world keeps no history: while the game plays, Details changes it at once, and Stop throws the changes away.
