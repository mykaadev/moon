# 12. Driving the Editor from a Script

**Guide 12 of 13** · Previous: [11. Adding a Test Bench Scene](11-AddingATestBenchScene.md) · Next: [13. Learning Selene](13-LearningSelene.md)

You will write a command file, run the editor hidden on it, read its report and its pictures, and keep it as a test. Agents and build scripts use the editor this way.

You need: the engine and the Sandbox built (guide 1).

## 1. Write a command file

Every editor action is a command, and a command file is console lines, one a line. `#` starts a comment:

```text
# Projects/Sandbox/Tests/Editor/EditScene.commands
scene.open --scene=Scenes/Lights/LocalLights
entity.create --name=Probe --location=[0, 150, 0]
component.add --entity=Probe --component=PointLight
property.set --entity=Probe --path=PointLight.Intensity --value=400.0
prefab.place --prefab=Prefabs/Editor/Marker --location=[0, 0, 200]
entity.rename --entity=Marker --name=Crate
edit.undo
script.expect --entity=Marker
script.expect --entity=Crate --missing
script.wait --frames=5
capture.screenshot --file=EditScene/Viewport.png
capture.screenshot --file=EditScene/History.png --panel=Scene.History
```

`help` in the console, or `SandboxCLI help`, lists every command and its inputs. `script.expect` fails unless an entity of that name is there (or, with `--missing`, is not), so a file checks what its lines did; `--menu=Edit --item=Delete` checks a menu item the same way, and `--menu=Details` reads Details' ⋯ menu. `script.key --key=Return` and `script.type --text=Probe` press keys and type as a hand would. `file.saveAll` saves; a test leaves it out, so the project stays as it was. A line that starts a background task, such as `build.build`, returns at once: `script.wait --tasks` holds the next line until every task has ended, and fails when one failed; `task.list` prints them.

## 2. Run the editor hidden

```sh
SDL_VIDEO_DRIVER=offscreen Projects/Sandbox/Binaries/Development/SandboxEditor \
    -RunFile=Projects/Sandbox/Tests/Editor/EditScene.commands -RunReport=Report.json
```

The editor opens the project with no window, at 1920 x 1080 with the default layout so pictures look the same on every machine, runs one line a frame, each once the scene has loaded, and closes. The exit code is 0 when every line succeeded and 1 when one failed or the file could not be read. A line fails when the console prints an error while it runs or during the waits it asks for. Pictures and the report go where the paths say, from the folder the editor runs in.

## 3. Read the report

`-RunReport` writes one line of JSON:

```json
{"file":"EditScene.commands","ok":false,
 "lines":[{"line":"entity.create --name=Probe","ok":true,"message":"Created 'Probe'."},
          {"line":"entity.fly","ok":false,"message":"Unknown command: entity.fly. Type help."}],
 "pictures":["EditScene/Viewport.png"],"error":null}
```

`ok` is false when any line failed; `message` is what the console printed for the line; `pictures` are the pictures saved; `error` says why the file could not run at all. An agent reads the pictures to see what it did.

## 4. Keep it as a test

A `.commands` file in a project's `Tests/Editor/` folder becomes a test, `<Project>Editor.Script.<Name>`, which fails with the first failed line:

```sh
ctest --test-dir Projects/Sandbox/Intermediate/Development -R Editor.Script
```

Its pictures and report go to `Intermediate/Development/EditorScripts/<Name>/`, and a failure prints the report. The editor draws with the GPU even hidden, so these tests carry the label `Gpu`: `ctest -LE Gpu` skips them on a machine without one. Each has 120 s to finish.

When `Tests/Editor/Baselines/<Name>.json` exists, the report must also equal it, leaving out the `file` path, or the test fails with the first line that differs. Each run saves its report in that form as `EditorScripts/<Name>/Baseline.json`; when a change means to alter a report, copy that file over the baseline.

## Next

- Commands, the palette and the history: [Editor](../Technical/Editor.md#command-files-and-pictures).
- The same commands without a window: [the command-line tool](../Technical/Editor.md#the-command-line-tool).
