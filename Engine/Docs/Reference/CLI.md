# The command-line tool

Every project has `<Project>CLI`, such as `MoonMinerCLI`: the editor's [commands](Commands.md) without a window. It opens a scene and runs commands, one after the other, then quits, or reads them one per line in a session. People use it in scripts; agents use it to build scenes, prefabs and assets through the same commands a person runs in the editor.

```sh
Projects/MoonMiner/Binaries/Debug/MoonMinerCLI "scene.new" "entity.create --name=Ship" "component.add --component=Sprite" "scene.saveAs --name=Field"
```

## Running it

Each argument that does not start with `-` is one command line, quoted as a whole. The commands run in order; the first one that fails stops the run.

| Option | Does |
| --- | --- |
| `-Scene=Scenes/Moon` | opens that scene; without it, the project's startup scene, or a new untitled scene when there is none |
| `-Session` | reads commands from standard input, one per line, until the end, `quit` or `exit`; commands given as arguments are ignored. A failed command does not stop a session |
| `-Json` | writes one JSON object per command, for tools and agents: `{"command":"…","ok":true,"message":"…","entity":"Ship"}` |
| `-Save` | saves the scene's changes at the end, as `file.saveAll` does |
| `-Project=File` | the project file, when the executable is not inside its project |
| `-Verbose` | shows the whole log, with its info lines on standard output among the results; otherwise only warnings and errors show, on standard error, so standard output holds only the results |

`help` lists every command by category; `help entity.create` describes one, with its inputs. Lines that start with `#` are comments, so a file of commands can explain itself:

```sh
MoonMinerCLI -Scene=Scenes/Field -Session -Save < BuildField.txt
```

The exit code is 0 when every command worked, and 1 otherwise. Changes that are not saved at the end are named in a warning: run `file.saveAll`, or add `-Save`.

## What it works on

The tool finds its project as the game does, imports new content files, registers the game's components, and opens the scene with the project's prefabs, so it reads and writes the same files as the editor: one file per object, prefab instances as differences. A command without `--entity` acts on the last entity it made or named, as the editor's commands act on the selection.

`prefab.edit --prefab=Prefabs/Ship` opens a prefab in the scene's place, so the same commands change it and `file.saveAll` writes it as a prefab ([Editing a prefab on its own](Prefabs.md#editing-a-prefab-on-its-own)).

Two commands help to look before changing anything: `entity.list` lists the world's entities, with their numbers, ids, components, parents and folders, and `entity.show --entity=Ship` shows an entity as its object file would hold it.

## How it is built

[`engine_project`](BuildSystem.md#engine_project) makes `<Name>CLI` next to `<Name>Editor`, from a generated `main()` and the `CliProgram` module (`Engine/Source/Programs/CLI`), which calls `RunCliProgram`. Shipping builds have neither. The project's tests include `<Name>CLI.Smoke`, which runs `help entity.list`.
