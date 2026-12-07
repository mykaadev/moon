# Settings and the Console

A **setting** is a typed value that people change without rebuilding: VSync, the log level, the UI scale, the volume. Code registers it once and reads it; people change it in a file, on the command line, in the console or in Project Settings. The **console** is the line where people type a setting's name to see or change it, or run a command.

Settings are for options and developer switches. Gameplay numbers, such as a ship's speed, are authored data on behaviors and scene settings instead.

## Layers

A setting's value comes from the highest layer that holds a valid value for it:

```
6  Console        typed while the program runs; gone when it quits
5  Command line   -r.VSync=false
4  User           <user data>/Engine/Settings/<Program>.toml   your machine only
3  Platform       <Project>/Config/Platforms/Linux.toml
2  Project        <Project>/Config/Project.toml                shared by the team
1  Default        the code that registers it
```

Shipping builds and automated runs (`-ExitAfterFrames`, `-Benchmark`) do not read the user's file. A file that does not parse, or a value that does not fit, is reported once in the log and skipped, so the layers below decide.

Files are TOML; the part of the name before the last dot is the table:

```toml
# Config/Project.toml
[r]
VSync = false

[log]
Level = "Warning"
```

## Registering and reading

```cpp
// In OnStart. Keep the handle: reading it is as cheap as reading a member
GodMode = Application.GetSettings().Register<bool>({
    .Name = "game.GodMode",
    .Description = "Ignore damage and keep the oxygen full",
    .bCheat = true,
}, false);

if (GodMode.Get()) { ... }
```

A setting holds a `bool`, `int32`, `float` or `FString`. Its name is `area.Name`, compared without regard to case.

| `FSettingDesc` field | Means |
| --- | --- |
| `Description` | one line for the console and Project Settings |
| `Options` | for text: the only values allowed |
| `bReadOnly` | read once at registration; changes apply at the next start |
| `bCheat` | Shipping builds keep the default, whatever the layers say |
| `OnChanged` | runs after the value changes; use it to apply the change rather than checking every frame |

## The console

Press **`** in a Debug or Development build. Type a setting's name to see its value, its default and the layer it comes from; type the name and a value to change it for this run.

```text
r.VSync false
slomo 0.5
show colliders
```

| Command | Does |
| --- | --- |
| `help`, `cvars` | lists the commands; lists the settings with their values |
| `reset <setting>` | drops the console's value |
| `clear` | empties the output |
| `stat fps`, `stat unit`, `stat none` | the frame-time overlay |
| `show <category>` | turns a debug drawing on or off, such as `colliders`; a [view mode](Rendering3D.md#views) such as `show unlit` replaces the one on, and `show lit` goes back |
| `slomo <scale>` | sets `p.TimeScale` |
| `exposure auto`, `exposure <EV>` | makes the view camera's exposure automatic, or fixes it at an exposure value from -10 to 25 (cheat) |
| `camera [name]` | views the world through the camera with that name; alone, lists the cameras (cheat) |
| `trace.save`, `trace.open`, `trace.export`, `trace.live` | [Insights](Profiling.md) |

A game adds its own:

```cpp
Application.GetConsole().RegisterCommand({
    .Name = "give ore",
    .Arguments = "<count>",
    .Description = "Add ore to the ship",
    .bCheat = true,
    .Run = [this](MConsole& Console, TArrayView<const FString> Arguments) { ... },
});
```

`-Exec="stat fps;show colliders"` on the command line runs console lines once the game has started. In the editor, the console also runs [editor commands](Editor.md#commands-and-undo).

## The engine's settings

| Setting | Default | Does |
| --- | --- | --- |
| `r.VSync` | true | waits for the display between frames |
| `r.ShadowCache` | true | keeps the farthest shadow cascade over frames, drawing again only where its casters changed |
| `r.OcclusionCulling` | true | skips meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass |
| `r.LodError` | 1 | the most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes |
| `p.FixedStepRate` | 60 | fixed steps per second (read-only) |
| `p.MaxStepsPerFrame` | 5 | the most fixed steps one frame runs to catch up |
| `p.TimeScale` | 1 | game speed; 0 pauses (cheat) |
| `log.Level` | Info | the least important log lines written |
| `ui.Density`, `ui.Scale` | Compact, 1 | the size of tool panels |
| `audio.Volume`, `audio.MusicVolume`, `audio.EffectsVolume`, `audio.UIVolume` | 1 | loudness, overall and per bus |
| `debug.Show` | empty | the debug drawings that are on; the view mode is never saved |

## Project Settings

In the editor, **Edit → Project Settings…** shows every setting by section, with the layer its value comes from, and saves a change to the layer you pick: the project's file, the platform's or your own. **Editor Preferences…** holds the editor's own settings, such as **Keyboard Shortcuts**: each editor command's keys are a setting, `keys.<command>`. A session subsystem's settings show here too.

Code writes a layer the same way:

```cpp
Application.SetSetting("r.Bloom", "false", ESettingLayer::Project);   // sets it and saves Config/Project.toml
Application.ResetSetting("r.Bloom", ESettingLayer::Project);          // takes it out and saves the file
Application.SetUserSetting("editor.Grid", "true");                     // the user's file; a failure is a notice
```

A layer without a file, such as the user's in an automated run, keeps the change for this run only.

The **Console Variables** panel lists every setting with what each layer holds.

## How it works inside

`MSettings` keeps two things: the registered settings, each in an entry of its own, and six layers of text values, each a map from the lower-case name to the text.

```
Layers (text, by lower-case name)          Entries (one block each, never moved)
  Console       r.vsync = "false"   ─┐       r.vsync ─► Desc, Type, DefaultText
  Command line                       │                  BoolValue = false ◄── TSetting<bool>
  User          r.vsync = "maybe"    ├─ Resolve:        Source = Console
  Platform                           │   highest layer
  Project       r.vsync = "true"     │   whose text fits
  Default       (the code's value)  ─┘
```

**Resolving.** When a layer changes (a file loads, the command line is read, the console sets or resets a value), the setting is resolved again: the layers are read from the top down, and the first text that is a valid value of the setting's type wins; text that does not fit, such as `"maybe"` for a bool, is passed over, so a lower layer decides. The winner is turned into the typed value, stored in the entry, and the layer it came from is kept for the console and Project Settings. When the value's text changed, `OnChanged` runs. A read-only setting resolves only as it registers; a cheat in a Shipping build never reads the layers.

**Values before the setting.** Files and the command line are read as the program starts, before most code has registered its settings. Their values are kept by name anyway; when a setting registers, it reads them at once, and any that does not fit is reported then, once. Its first value does not run `OnChanged`.

**Reading.** Each entry lives in its own block that never moves, so `TSetting` holds a pointer straight at the typed value. `Get` reads it: no lookup, no text, no lock.

| Settings read through a handle | |
| --- | --- |
| What it buys | reading a setting each frame costs as much as reading a member; text is parsed only when a layer changes, not when the value is read |
| The catch | the main thread only; a handle is good until its setting is unregistered, and `Get` on an empty handle stops the program; code that reads a value once keeps an old value, so code that must react uses `OnChanged` |
| How to see it | the **Console Variables** panel shows every setting with what each layer holds; typing a setting's name in the console prints its value, its default and the layer it comes from |

## Next

[Guide 10](../Guides/10-TestingAndProfiling.md) uses `-Exec` and the `stat` commands while profiling.
