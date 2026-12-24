# Commands

Each button and menu item of the editor is a command. You can also search for a command, type one with its values, and get lists that no panel shows.

## Find a command

1. Click **Search or run** in the top bar.
2. Type `>` and a word, such as `>select`. The `>` leaves out assets, entities and settings.
3. Press `Enter` to run the chosen row, or use the arrow keys to choose another one.

<img src="Images/Commands-Search.png" width="640" alt="The search with the word select: the matching commands below it, each with its group and its keys">

The keys on the right run the command without the search. A gray row cannot run now. When you choose it, the editor tells you why:

<img src="Images/Commands-NotNow.png" width="640" alt="The answer below the search: Step One Frame works only while the game is paused">

## Give a command its values

Some commands need a value, such as a new name. When you run one, the search shows its line and waits for the value:

1. Select an entity.
2. Search for `>entity.rename` and press `Enter`.
3. Type the new name after `--name=`, and press `Enter`.

<img src="Images/Commands-Value.png" width="640" alt="The line of entity.rename in the search. It waits for the name">

The gray words behind the line are all its inputs. Those in square brackets can be left out: without `--entity`, the command uses the selected entity.

To see a command's line without running it, choose its row and press `Tab`.

| To do this | Type |
| --- | --- |
| Name an entity that shares its name with others | Its number: `--entity=#12` |
| Give a place or another list of numbers | `--location=[0, 0, 300]` |
| Turn an input on | Its name alone: `--force` |

## Get a list

These commands answer with a list. It goes to the **Output Log**, where you can search and copy it:

| Command | List |
| --- | --- |
| `entity.list` | The entities, with their components, parent and folder |
| `asset.list` | The assets, with their type and path |
| `asset.show Crystal` | The values in a data asset |
| `scene.problems` | What is wrong in the scene, and the command that fixes it |
| `setting.list` | The settings, with their value and where it comes from |
| `log.list` | The lines of the Output Log |

![The Output Log with the entities of the scene, one on each line, with number, components, folder and id](Images/Commands-List.png)

A list can be long. Ask for the part that you need:

```text
> entity.list --search=Lamp
> entity.list --count=20
> entity.list --first=21 --count=20
```

## Look at a value while the game plays

1. Click **Play**.
2. Search for `>property.get --path=Transform.Local.Location --entity=Ship`, with the name of your entity.

The answer is the place of the entity in the running game. With only the component, such as `--path=Transform`, you get all its values.

`entity.list` and `entity.show` also look into the game while it plays. The commands that change the scene are off until you stop the game.

## Try a value while the game plays

`play.set` changes a value of the running game. Your scene keeps its own value, so nothing is lost when you stop:

```text
> play.set --path=Transform.Local.Scale --value=[2, 2, 2] --entity=Ship
```

To look at a fast moment, pause the game and let it run a few steps: `> play.step --frames=10`.

## Run commands from a terminal

The command-line tool of your project runs the same commands without opening the editor:

```text
Binaries/Development/MyGameCLI -Scene=Arena "entity.list --search=Lamp"
```

With `-Json`, each answer is one line that a script can read. [Automating the Editor](../Guides/12-AutomatingTheEditor.md) shows it step by step.

## If something is wrong

| You see | Do this |
| --- | --- |
| *There is no command…* | Search for a part of its name after `>` |
| *Works only while the game is stopped* | Click **Stop**, then run it again |
| *No entity is named…* or several have the name | Use the number that `entity.list` gives, such as `#12` |

## Next

- [Command Line](../Technical/CommandLine.md): the commands with their inputs, and scripts of many commands
- [Settings and Console](../Technical/SettingsAndConsole.md): change a setting with one line
- [Modules](../Technical/Modules.md#commands): add your own command
