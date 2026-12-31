# Command Line

You can start and control `moon` from a terminal. Give arguments to the game or the editor, or change scenes with the command-line program of your project. You can also write a script that operates the editor.

Run the examples on this page from the folder of your project.

## Start a game with arguments

An argument starts with `-`. Most have a value after `=`.

```text
Binaries/Development/MyGame -Scene=Arena -r.VSync=false
```

| To do this | Use |
| --- | --- |
| Start in a different scene | `-Scene=Arena` |
| Change a setting for this run | `-p.TimeScale=0.5` |
| Run console commands at the start | `-Exec="stat fps;show colliders"` |
| Get more messages in the log | `-Verbose` |
| Save a picture and stop | `-Offscreen -ExitAfterFrames=60 -Screenshot=Arena.png` |
| Run without sound, such as for a test | `-NoSound` |
| Measure the speed | `-Benchmark=30`. See [Profiling](Profiling.md) |

Capital letters make no difference in the name of an argument. If you give an argument two times, the last one wins. Put quotes around a value that contains a space.

[Settings and Console](SettingsAndConsole.md) lists all arguments and shows how to add your own.

## Start the editor with arguments

The editor accepts the arguments of a game, and these:

| Argument | Effect |
| --- | --- |
| `-Play` | Start the game immediately |
| `-RunFile=File` | Run an [editor script](#write-an-editor-script), then stop |
| `-RunReport=File` | Write the result of the script to this JSON file |
| `-McpAccess=Read` | What [AI programs](../Toolkit/AIAssistants.md) can do in this run: `Off`, `Read` or `Full`. It does not change your choice in the window |

```text
Binaries/Development/MyGameEditor -Scene=Arena -Play
```

## Change a scene without the editor

Each project has a command-line program, `MyGameCLI`. It opens no window. It runs the commands for scenes, entities, prefabs and assets, and those that your modules add. The commands for panels, for play and for scripts are only in the editor. Use it in scripts, such as one that adds a hundred entities.

### 1. Run commands

Put each command in quotes. This example adds an entity, gives it a light, and saves the scene:

```text
Binaries/Development/MyGameCLI -Scene=Arena "entity.create Lamp" "component.add PointLight" "file.saveAll"
```

The commands run in order. The program stops at the first one that fails.

`component.add` does not name an entity here, so it uses the last one.

### 2. Run many commands

Write the commands in a file, one on each line:

```text
# Lights.txt
entity.create Lamp --location=[0, 0, 300]
component.add PointLight
property.set PointLight.Color --value="#FF8000FF"
file.saveAll
```

Give the file to a session:

```text
Binaries/Development/MyGameCLI -Scene=Arena -Session < Lights.txt
```

A session continues after a failure. It ends at the end of the file, or at `quit`.

### Arguments of the CLI

| Argument | Effect |
| --- | --- |
| `-Scene=Arena` | Open this scene by name, path or id. A missing or ambiguous scene stops the program before any commands run. Without it, the program opens the project's startup scene, or a new scene if there is none |
| `-Session` | Read commands from the input, one on each line |
| `-Save` | Save all changes at the end |
| `-Json` | Write each result as one line of JSON |
| `-Project=File` | Use this `.project` file |
| `-Verbose` | Show all log messages, not only problems |
| `-Mcp` | Connect an AI program to the open editor. See below |

The exit code is `0` if all commands succeeded, and `1` if one failed.

CAUTION: The program does not save your changes unless you run `file.saveAll` or use `-Save`.

### Connect an AI program

With `-Mcp`, the program runs no commands itself. It is a server for the *Model Context Protocol* on its input and output, and it sends each request to the editor that has the project open. The AI program starts it. You do not start it yourself: [AI Assistants](../Toolkit/AIAssistants.md) shows how to set it up.

The server has three tools:

| Tool | What it does |
| --- | --- |
| `find_commands` | Finds commands by words, or tells everything about one of them |
| `read` | Runs commands that change nothing |
| `change` | Runs all commands. It needs **Full** |

The commands of your own modules are in the lists too. Set `bReadsOnly` on a command that changes nothing, so that `read` can run it.

## Write a command

A command has a name, and can have inputs:

```text
entity.create Lamp --location=[0, 0, 300]
```

| Rule | Example |
| --- | --- |
| The main input needs no name, and comes first | `entity.create Lamp` |
| All other inputs have `--` and a name | `--location=[0, 0, 300]` |
| A value can contain spaces | `entity.create Big Lamp` |
| The id of an asset has quotes | `property.set Sprite.Texture --value="0e2daea7-39db-4002-912b-105ae83a6c5b"` |
| An input with no value is true | `asset.delete Rock --force` |
| Use `#` and a number for an entity that shares its name | `entity.show --entity=#12` |
| Use the id of an entity to find it again after you open the scene another time | `entity.show --entity=4c1f0c9e-2a55-4d0a-9a43-6f2f7f3f4d11` |

To list all commands, use `help`. To see the inputs of one command, add its name:

```text
Binaries/Development/MyGameCLI "help property.set"
```

### Commands that answer with a list

Some commands give a list, such as `entity.list`. Each of them has three more inputs:

| Input | Effect |
| --- | --- |
| `--search=<words>` | Give only the rows that have each of these words |
| `--count=<number>` | Give at most this many rows |
| `--first=<number>` | Start at this row, from 1 |

```text
entity.list --count=3
Rows 1 to 3 of 15.
Name    Number  Components                      Parent  Folder     Instance  Id
Camera  #6      Transform, Camera, Free Camera          Setup                7469dcdb-dc04-5a2d-9091-649350c8c318
Chart   #7      Transform, Static Mesh                  Reference            78479bb6-249f-582f-b068-2f5dda989836
Crate   #4      Transform, Static Mesh                  Reference            57534743-f90b-56cc-b686-d5e1f585c369
```

With `-Json`, the answer has a `rows` field with an object for each row, and a `total` field with the number of all rows.

### Commands for scenes

| Command | Effect |
| --- | --- |
| `scene.new` | Start an empty scene |
| `scene.open <scene>` | Open a scene. With `--discard`, it loses unsaved changes |
| `scene.saveAs <name>` | Save as a new scene |
| `file.saveAll` | Save all changes. Refer to [Save when the files changed](#save-when-the-files-changed) |
| `entity.list` | List the entities |
| `entity.show --entity=Lamp` | Show the components of an entity, and the values that differ from the defaults |
| `property.get <path> --entity=Lamp` | Show one value, such as `Transform.Local.Location`, or all values of a component, such as `Transform` |
| `scene.problems` | List what is wrong in the scene, and the command that fixes it |
| `entity.create <name>` | Add an entity. Inputs: `--location`, `--parent` |
| `entity.rename <name> --entity=Lamp` | Change the name of an entity |
| `entity.duplicate <entity>` | Copy an entity |
| `entity.delete <entities>` | Remove entities, such as `Lamp,Rock`, and what is under them. With `--keep`, children that you do not name stay where they are |
| `entity.group <entities>`, `entity.ungroup <entity>` | Put entities under a new one so that they move together, or take them out |
| `entity.setActive <true or false>` | Turn an entity on or off |
| `component.add <component>`, `component.remove <component>` | Add or remove a component |
| `property.set <path> --value=<value>` | Change a value, such as `Transform.Local.Location` |
| `property.reset <path>` | Go back to the default value |

### Commands for prefabs and assets

| Command | Effect |
| --- | --- |
| `prefab.create <entity>` | Make a prefab from an entity |
| `prefab.place <prefab>` | Add a prefab to the scene. Inputs: `--location`, `--parent` |
| `prefab.edit <prefab>` | Open a prefab to change it |
| `prefab.apply <entity>`, `prefab.revert <entity>` | Copy the changes of an entity to its prefab, or remove them. An undo in the editor also takes back the prefab |
| `prefab.unpack <entity>` | Make the entity independent of its prefab |
| `asset.list` | List the assets with their type, path and id. Input: `--type=Material` for one type |
| `asset.create <name> --type=Material` | Make a new asset. Input: `--folder` |
| `asset.import <file>` | Copy a file into `Content/`. Put a vertical bar between several. `--replace` gives a file with the same name the new contents, and it keeps its id |
| `asset.reimport <asset>` | Import the asset again from the file it was imported from. It keeps its id and settings |
| `asset.rename Rock --name=Stone`, `asset.move <asset>`, `asset.delete <asset>` | Change the file of an asset. References stay correct |
| `asset.duplicate <asset>` | Copy an asset. The copy gets `_2` after its name. Input: `--folder` |
| `table.make --folder=Rules/Items` | Put the data files of a folder into one [table](../Toolkit/DataFiles.md). `--asset` takes single files, with commas between them. References stay correct |
| `table.split Items` | Turn the rows of a table into files again, in a folder with the name of the table |
| `table.show Items` | Show the rows of a table with their values |
| `table.paste Items --file=Items.txt` | Change and add rows from a text file as a spreadsheet saves it: a tab between cells, a line for each row, and the names of the columns in the first line |
| `asset.cook` | Prepare models so that they load faster, and make the shaders of material graphs |
| `asset.show Crystal` | Show the values in a data asset. Input: `--path=Price` for one of them |
| `asset.set Crystal --path=Price --value=120` | Change one value in a data asset. The path can go into a list, such as `OnUse[0].Volume` |
| `asset.add Crystal --path=OnUse` | Add an element to a list in a data asset. Inputs: `--value` for what is in it, `--at` for its place |
| `asset.remove Crystal --path=OnUse[1]` | Take an element out of a list in a data asset |
| `text.check` | List the texts that are not [translated](Localization.md) in each language. Input: `--language=fr` for one language. With `--strict`, the command fails if a text has a problem or a translation is not complete, so an automated build can stop there. A language such as `pt-BR` also has the translations of `pt`, as in the game |

**Graphs.** These commands change the assets that hold a [graph](Graphs.md), such as a skill tree.

| Command | Use |
| --- | --- |
| `graph.kinds`, `graph.types SandboxSkillTree` | List the kinds of graphs, and the types of nodes that one kind can have |
| `graph.show Hero` | List the nodes, links, groups and comments of the graph `Hero`. Inputs: `--part=dash` for the values of a node or another part, `--path=Cost` for one of them |
| `graph.check Hero` | List what is wrong in a graph |
| `graph.add Hero --type=SandboxActiveSkill` | Add a node. Inputs: `--values={ Cost = 2 }`, `--from` for a node that links to it, `--id` for its name in the graph, `--at`, `--inside` |
| `graph.link Hero --from=dash --to=roll` | Link two nodes. Give a pin with a dot, such as `dash.Opens` |
| `graph.set Hero --part=dash --path=Cost --value=2` | Change one value of a node, a link, a comment or a group |
| `graph.remove Hero --parts=dash,roll` | Remove nodes, links, comments or groups |
| `graph.move Hero --parts=dash --by=[0, 100]`, `graph.tidy Hero` | Move nodes, or put them in columns along the links |
| `graph.comment Hero --text=Moves --around=dash,roll`, `graph.note Hero --node=dash --text=Test this` | Put a titled box around nodes, or a note below one node |
| `graph.group Hero --parts=dash,roll --text=Moves`, `graph.ungroup Hero --group=<id>` | Put nodes in a group, or take the group away |
| `graph.bend Hero --link=<id> --points=[[100, 40]]` | Give a link the points that it passes |
| `graph.copy Hero --parts=dash,roll`, `graph.paste Hero` | Copy nodes with the links between them, also to another graph of the same kind |

Your modules can add commands. The CLI and the editor then show them in the same lists. See [Modules](Modules.md).

### Save when the files changed

`file.saveAll` and `-Save` fail if another program changed the files of the scene after it was opened. They write nothing, show the names of the objects, and the exit code is `1`. Then use one of these:

- `file.saveAll --force` saves the objects that you changed over the files. The scene takes all other changes from the disk. If the scene file was deleted, it writes the complete scene again.
- `scene.open <scene> --discard` opens the files again and loses your changes.

A command file in the editor works in the same way.

## Write an editor script

A script is a list of console commands for the editor. It can open panels, play the game, take pictures, and test the result. Use one to test your game or to make pictures of it.

### 1. Write the script

Make `Shots.commands`:

```text
# Place a rock and take a picture of it
scene.open Arena
prefab.place Rock --location=[0, 0, 200]
script.expect --entity=Rock
script.wait --frames=10
capture.screenshot --file=Saved/Rock.png
```

The editor runs one line in each frame. Before each line, it waits for the scenes and assets to load.

### 2. Run the script

```text
Binaries/Development/MyGameEditor -RunFile=Shots.commands -RunReport=Shots.json
```

The editor closes at the end. Its exit code is `1` if a line failed, and the report tells you which one. If the editor is already open, type `> script.run Shots.commands` in its top bar.

### Commands for scripts

| Command | Effect |
| --- | --- |
| `script.wait --frames=10` | Wait for this number of frames |
| `script.wait --seconds=2` | Wait for this number of seconds of the game. A script can run faster than a real clock |
| `script.wait --tasks` | Wait until the work in the background ends |
| `script.expect --entity=Rock` | Fail if there is no entity with this name. While the game plays, this looks in the world of the game |
| `script.expect --entity=Rock --missing` | Fail if there is one |
| `script.expect --entity=Rock --path=Transform.Local.Location.Z --below=5` | Fail if this value is not below 5. Use `--above` for the other side, or `--value` for the exact value |
| `script.expect --entity=Rock --missing --within=10` | Wait until it is so, and fail after 10 seconds. `--within` works with every check |
| `script.expect --selected=Rock` | Fail if this entity is not selected |
| `script.expect --entity=Camera --moved` | While playing, fail if the entity has not moved from its place in the scene |
| `script.expect --action=Fire` | While playing, fail if this input action of the game does not fire in this frame. Hold a button with `script.mouse --do=down` to check it |
| `script.expect --sound` | Fail if no sound plays |
| `script.expect --vsync` | Fail unless frames wait for the display, as `r.VSync` asks |
| `script.key --key=W` | Press a key and let go, through the window events. `--down` or `--up` does one half |
| `script.mouse --at=120,60` | Click there. `--panel` counts from the corner of that panel. In place of a point, `--on=Button/Tidy` clicks the middle of a widget with that name, and `--on=wait` a node of a graph. `--do` picks another button, or `down`, `move` and `up` for a drag, with `--button=right` for another button. `--wheel` turns the wheel |
| `script.touch --at=120,60` | Tap there with a finger. `--on` and `--panel` name the place as for the mouse. `--do=down`, `--do=move` and `--do=up` make a swipe or a drag over several lines, and `--finger=2` is a second finger at the same time |
| `script.type --text=Probe` | Type text into the field you edit |
| `script.drop --file=A.png` | Drop a file on the window. The path starts at the folder of the script |
| `script.expect --asset=Ship --path=Scale --value=1.0` | Fail if this import setting of the asset is different |
| `script.expect --asset=Play --holds=Keyboard.E` | Fail if the file of the asset does not have this text |
| `capture.screenshot --file=A.png` | Save a picture of the viewport |
| `capture.screenshot --file=A.png --panel=window` | Save a picture of the full window |
| `capture.screenshot --file=A.png --area=0,40,640,360` | Save only a part: its corner, then its width and height, in pixels. It counts from the corner of the panel, or of the window |
| `capture.screenshot --file=A.png --panel=Asset.Hero --around=dash,roll --margin=40` | Save only what is around the widgets with these names, with 40 pixels of space on each side |
| `capture.screenshot --file=A.png --matches=Pictures/A.png` | Save a picture, then fail if it does not look like the stored one. The path of the stored picture starts at the folder of the script |
| `play.start`, `play.stop` | Start or stop the game |
| `play.pause --on=true`, `play.step` | Pause the game, then go one frame on, or more with `--frames=30`. `--on=false` lets it run again |
| `play.set --entity=Rock --path=Transform.Local.Scale --value=[2, 2, 2]` | Change a value of the game that plays. The scene keeps its own value |
| `editor.state` | Show what is open, selected, playing and not saved |
| `log.list --count=20` | Show the newest lines of the Output Log. `--level=warning` gives only problems, and `--since=120` only the lines after number 120 |
| `setting.list --search=vsync`, `setting.set r.VSync --value=false` | Show settings, or change one until the editor closes |
| `edit.undo --title=Rename Entity` | Undo the last change of the tab in front, but only if it has this title |
| `asset.view Sounds/Hit`, `asset.play` | Open a sound in its own tab and play it |
| `asset.editTogether Rock,Tree` | Show the properties that several assets share, to change them at once |
| `asset.open Rock`, `asset.references Rock` | Open an asset in its own tab, or show what uses it |
| `graph.view --kind=References --about=Rock` | List what uses an asset and what it uses, as text. `graph.views` lists the graphs that the editor makes |
| `test.run`, `test.stop` | Run the tests of the project. `--failed` runs only those that failed |
| `build.share` | Make the zip for a friend |
| `entity.select Rock,Tree` | Select entities |
| `panel.show --panel=Scene.Viewport` | Show a panel. Add `--dock=Bottom` to dock it, or `--dock=Floating` |
| `layout.check` | Fail when one of the editor's layout presets names a panel that no panel has (other programs' presets are not checked) |
| `view.mode wireframe` | Change the [view](Views.md) |

### Test your project with a script

Put the script in `Tests/Editor/` of your project. When you build with tests, the build runs it, and the test fails if a line fails.

To test how something looks, store a picture and compare with it. A script draws at a fixed size, so the picture is the same size on every computer. When a picture is different, a second file, `A.png.difference.png`, shows where. If the new picture is correct, copy it over the stored one.

## Create a project

The project browser can make a project from a terminal. Run this from the folder that contains `Engine`:

```text
Engine/Binaries/Development/Launcher -NewProject=MyGame -Location=Projects
```

| Option | Effect |
| --- | --- |
| `-Template=Name` | Use this template. The default is `Blank` |

## Source

| Type | Responsibility |
| --- | --- |
| `FCommandLine` | Reads the arguments of a program |
| `MCommandRegistry` | Holds the commands, and runs a line of text |
| `LWorldCommandsLibrary`, `LAssetCommandsLibrary`, `LSceneCommandsLibrary`, `LPrefabCommandsLibrary`, `LTextCommandsLibrary` | Register the commands for entities, assets, scenes, prefabs and translations |
| `MScriptsTool` | Runs editor scripts |

`FCommandLine` and `MCommandRegistry` are in `Engine/Source/Engine/Core`. The commands are in `Engine/Source/Editor/Authoring`, and the programs are in `Engine/Source/Programs`.
