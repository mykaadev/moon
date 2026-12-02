# Settings

Settings are typed values that people change without rebuilding: VSync, the log level, the UI scale, a cheat. Code registers a setting and reads it. People change it in a settings file, on the command line, or in the console. `MSettings` (`Settings/MSettings.h`, in Core) keeps them; `MApplication` owns one, and `Application.GetSettings()` returns it.

Settings are not for gameplay tuning, such as a ship's speed: that is authored data (see the [coding standard](CodingStandard.md#code-and-data)).

## Layers

A setting's value comes from the highest layer that has a valid value for it:

| # | Layer | Where | Notes |
| --- | --- | --- | --- |
| 1 | Default | the code that registers the setting | always there |
| 2 | Project | `<Project>/Config/Project.toml` | in version control; the whole team shares it |
| 3 | Platform | `<Project>/Config/Platforms/<Platform>.toml`, such as `Linux.toml` | values for one platform |
| 4 | User | `~/.local/share/Engine/Settings/<Title>.toml` (Linux) | your own machine; Shipping builds and automated runs (`-ExitAfterFrames`) do not read it |
| 5 | Command line | `-r.VSync=false` | for one run; `-r.VSync` alone means true |
| 6 | Console | typed into the console | lasts until the program quits |

A file that is missing is an empty layer. A file that does not parse is reported with its line, and the layer is skipped. A value that does not fit its setting, such as `maybe` for a bool, is reported once and ignored, so the layers below decide.

| Gives | Costs |
| --- | --- |
| the team shares the project's values, and each person keeps their own on top, without touching the shared file | a value can come from six places; the **Console Variables** panel and Project Settings show which layer it comes from |
| a mistake in a file never stops a program | a wrong value is skipped with one message in the log, so the log is where to look when a change does not take |

## Files

Settings files are TOML. A setting's name is its area, a dot, then the name; in a file, the area is the table:

```toml
# <Project>/Config/Project.toml
[r]
VSync = false

[log]
Level = "Warning"

[MoonMiner.Cheats]   # areas can have dots too
Seed = "Moon"
```

Values for settings that no code has registered yet are kept: a game's setting that registers in `OnStart` still gets the value from a file read before. When the engine writes a file (the user's file, for example), it keeps such values, sorts the names, and writes one table for each area.

## Names and types

- A name is of the form `area.Name`: letters, digits and `_`, with at least one dot, such as `r.VSync` or `MoonMiner.GodMode`. Use the owner's name as the area, as for panel ids. Names are compared without regard to case.
- A setting holds a `bool`, an `int32`, a `float` or an `FString`. Text can list its `Options`; then only those values are allowed, compared without regard to case.
- Bools accept `true`/`false`, `1`/`0`, `on`/`off` and `yes`/`no`.

## Registering and reading

```cpp
#include "Settings/MSettings.h"

// In OnStart. Keep the handle; reading it is as cheap as reading a member
GodMode = Application.GetSettings().Register<bool>({
    .Name = "MoonMiner.GodMode",
    .Description = "Ignore damage and keep the oxygen full",
    .bCheat = true,
}, false);

// Anywhere after that
if (GodMode.Get()) { ... }

// In OnShutdown, when the setting's OnChanged uses the game
Application.GetSettings().Unregister("MoonMiner.GodMode");
```

| `FSettingDesc` field | Meaning |
| --- | --- |
| `Name` | `area.Name`; files, the command line and the console use it, so keep it stable |
| `Description` | one line for the console and the settings panels |
| `Options` | for text: the values allowed |
| `bReadOnly` | read once, when the setting registers; the console cannot change it, and file changes apply at the next start |
| `bCheat` | a cheat: Shipping builds keep the default, whatever the layers say |
| `OnChanged` | runs after the value changes; not when the setting registers. It must not register or unregister settings |

Use `OnChanged` to apply a change, such as turning VSync on in the renderer. Do not poll a setting each frame to see whether it changed.

## The `MSettings` API

| Call | Does |
| --- | --- |
| `Register<T>(Desc, Default)` | adds a setting and returns a `TSetting<T>` handle; the name must be new |
| `Unregister(Name)` | removes a setting; its handles become invalid, and its values in the layers stay |
| `LoadFile(Layer, Path)` | replaces a layer with a file's values, and remembers the file |
| `SaveFile(Layer)` | writes a layer back to its file |
| `LoadCommandLine(CommandLine)` | reads the `-area.Name=Value` arguments into the command-line layer |
| `SetValue(Name, Text, Layer)` | sets a value in a layer; fails with a reason for an unknown name, a read-only setting, or a wrong value |
| `ResetValue(Name, Layer)` | removes a value from a layer |
| `MoveValues(From, To)` | moves all values of one layer into another, such as the console's changes into the user's file |
| `FindSetting(Name)`, `GetSettings()` | the state of one setting, or of all of them: value, default, the layer it comes from, flags |
| `HasValues(Layer)`, `GetFile(Layer)`, `GetLayerName(Layer)` | about a layer |

Only the main thread uses the settings.

## Settings changed by people, read by code

The [coding standard](CodingStandard.md#data-and-configuration) says code never changes a setting at runtime. The layers make that concrete: code registers defaults and reads values; the files, the command line, the console and menus such as **View** are how people change them. The **View** menu of the developer overlay writes `ui.Density` and `ui.Scale` to the user layer and saves the user's file, so the choice lasts between runs.

## The engine's settings

| Setting | Type | Default | Does |
| --- | --- | --- | --- |
| `r.VSync` | bool | `FApplicationDesc::bVSync` (true) | wait for the display between frames |
| `p.FixedStepRate` | float, read-only | `FApplicationDesc::FixedUpdateRate` (60) | fixed simulation steps per second; must be above 0 |
| `p.MaxStepsPerFrame` | int | `FApplicationDesc::MaxFixedStepsPerFrame` (5) | the most fixed steps in one frame, to catch up after a slow frame |
| `log.Level` | `Verbose`, `Info`, `Warning`, `Error` | `Info` (`Verbose` with `-Verbose`) | the least important log messages that are written |
| `ui.Density` | `Compact`, `Comfortable` | `Compact` | row height and padding of tool panels |
| `ui.Scale` | float | 1 | the size of tool panels on top of the display scale, from 0.5 to 3 |
| `p.TimeScale` | float, cheat | 1 | game time for each second of real time: 0.5 is half speed, 0 pauses; `slomo` sets it |
| `debug.Show` | text | empty | the [debug drawing](DebugDraw.md) categories that are on, such as `colliders,contacts`; not in Shipping builds |
| `audio.Volume` | float | 1 | how loud every sound plays, from 0 (silent) to 1 ([Audio](Audio.md#in-the-application)) |
| `audio.MusicVolume`, `audio.EffectsVolume`, `audio.UIVolume` | float | 1 | how loud the sounds of each standard bus play ([Audio](Audio.md#buses)) |

The `FApplicationDesc` fields are the defaults a program chooses; the layers override them.

## Seeing and changing settings

[The console](EngineModule.md#the-console) reads and changes settings by name, and its **Console Variables** panel lists them all with their layers. [Guide 9](../Guides/09-SettingsAndConsole.md) walks through both.

The editor's **Project Settings** window (**Edit → Project Settings…** and **Editor Preferences…**, or `settings.open --section=physics`) shows every setting by section, with the layer its value comes from, what each layer holds, and a choice of the layer that changes go to: the project's file, the platform's file, or the user's own. It saves the layer's file after each change. See [the editor](Editor.md#project-settings).

`FSettingInfo::LayerValues` holds what each layer has for a setting, indexed by `ESettingLayer`, the default first.

## The editor's keys

Each editor command that has keys has a setting named `keys.<command>`, such as `keys.entity.duplicate = "Ctrl D"`. Changing it, in the user's file, the console, or Project Settings' **Keyboard Shortcuts**, changes the keys at once. An empty value takes the keys away.
