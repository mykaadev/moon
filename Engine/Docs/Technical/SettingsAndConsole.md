# Settings and Console

A setting is a value with a name that you can change without a new build, such as `r.VSync`. You change it in a file, on the command line, or in the command bar while the game runs. The command bar also runs commands, such as `slomo 0.5`.

## Change a setting

### In the command bar

1. Run the game and press the grave accent key, below Escape. In the editor, click **Search or run** in the top bar.
2. Type the name of the setting and a value, then press Enter. A list shows the names that fit: `Tab` takes the chosen one, and `Up` and `Down` choose another.

```text
r.VSync false
```

The change ends when the game closes. The command bar is in Debug and Development builds only. What a line prints also goes to the **Output Log**.

| Type this | To do this |
| --- | --- |
| `r.VSync` | Show the value, the default and where the value comes from |
| `r.VSync false` | Change the value |
| `reset r.VSync` | Remove the change |
| `cvars r.` | List the settings that start with `r.` |
| `help` | List the commands |
| `setting.list --search=vsync` | List the settings that have these words in their name or description |

Tab completes a name. In an empty bar, the up arrow brings back the last line, and the list shows the lines you ran lately.

To see all settings in a table, open **Window > Debug > Console Variables** in the editor. Its button **Save Changes to User** keeps your changes from the command bar for the next run.

### In a file

Make `Config/Project.ini` in your project. Settings files end in `.ini` and hold TOML. The part before the dot is the table, and the part after the dot is the key:

```toml
[r]
VSync = false

[audio]
MusicVolume = 0.5
```

In the editor, **Edit > Settings** writes these files for you: the project file for the game, your own file for the editor. A platform file you edit by hand.

### On the command line

Write a dash, the name, an equals sign and the value:

```sh
Playground -r.VSync=false -audio.Volume=0.2
```

A setting without a value gets `true`.

### From code

```cpp
Application.SetUserSetting("audio.MusicVolume", "0.5");
```

This changes the value and saves it for the next start: in your user file while you develop, and in the player's own file in a released game. If the file cannot be written, a message says why, and the change lasts until the game closes.

## Which value wins

A setting can have a value in many places. The last one in this table wins:

| Layer | Where | Who uses it |
| --- | --- | --- |
| Default | Your code | All |
| Project | `Config/Project.ini` | The whole team |
| Platform | `Config/Platforms/Windows.ini` | All who run on this system |
| User | A file on your computer | You only. In a released game, the options of the player. Automated runs do not read it |
| Command line | `-r.VSync=false` | This run only |
| Console | Typed in the console | This run only |

The file of the user layer is in `%APPDATA%\Engine\Settings\`. The game and its editor have different files, such as `Playground.ini` and `PlaygroundEditor.ini`.

A Shipping build of the game reads and writes `%APPDATA%\<Project>\Settings.ini`, beside the [save games](SaveGames.md). `<Project>` is the name of the `.project` file, not the title: two games with the same project name use the same file. The file is not in the folder of the game, so a zip of the game never holds your options, and a new version of the game keeps those of the player.

If the player's file is damaged, the game starts without it. It says so in the log, and renames the file to `Settings.damaged.ini`.

## Make an options menu

These settings of the engine are made for the options of a game. Change them with `SetUserSetting`, and each one holds at once and at the next start:

| Setting | Offer the player |
| --- | --- |
| `window.Mode` | `Windowed` or `BorderlessFullScreen` |
| `window.Width`, `window.Height` | The size of the window while it is not full screen |
| `window.PauseWithoutFocus` | The game waits while the player is in another window |
| `r.VSync` | Wait for the display, or draw as fast as possible |
| `r.MaxFrameRate` | The most frames in a second, to save power. `0` is no limit |
| `r.AntiAliasing`, `r.FastClouds` | Smooth edges, and simpler clouds for slower computers |
| `audio.Volume` | The volume of all sounds, from `0` to `1` |
| `audio.MusicVolume`, `audio.EffectsVolume`, `audio.UIVolume` | The volume of one type of sound |
| `audio.Headphones` | On for a player with headphones. Sounds then come from around the head, not from two speakers |
| `text.Language` | The language. See [Let the player pick a language](Localization.md#let-the-player-pick-a-language) |

```cpp
void MMyGame::SetFullScreen(MApplication& Application, bool bFullScreen)
{
    Application.SetUserSetting("window.Mode", bFullScreen ? "BorderlessFullScreen" : "Windowed");
}

void MMyGame::SetWindowSize(MApplication& Application, int32 Width, int32 Height)
{
    Application.SetUserSetting("window.Width", FString::Format("{}", Width));
    Application.SetUserSetting("window.Height", FString::Format("{}", Height));
}
```

To show the current values, read the settings structs:

```cpp
#include "Platform/Types/FWindowSettings.h"

const FWindowSettings& Window = Application.GetSubsystem<MSettingRegistry>().GetSettings<FWindowSettings>();
const bool bFullScreen = Window.Mode == EWindowMode::BorderlessFullScreen;
```

To go back to the value of your project, use `Application.ResetSetting("window.Mode", ESettingLayer::User)`. For the first start of a game, set the values in **Edit > Settings > Window**.

The window settings work like this:

- The size does not include the title bar and the borders. If the display has less room, the window gets smaller, but the setting keeps its value.
- A window that leaves full screen gets the size and the place that it had before.
- A size that you set during full screen waits until the window leaves it.
- If the player drags the window to a different size, the settings do not change. The window then ignores the size that the settings already have, until you set a different one.
- They are for the window of the game only. The editor, runs with `-Offscreen` and automated runs do not follow them. With `-Size`, the window has that size and follows no window setting.

## Add your own setting

Put the settings of a module in one struct, and mark each one with `Setting`. Give the struct a `Prefix` and a `Section`, and register it in `Register` of the module. Each member becomes a setting with the name `<Prefix>.<Member>`, and its `Tooltip` is its description. A `bool` member keeps its `b` out of the name, so `bVSync` is `r.VSync`:

```cpp
// In a header, such as FSpawnSettings.h
#include "Core/CoreMinimal.h"

struct FSpawnSettings final
{
    static constexpr FStringView Prefix = "game";
    static constexpr FStringView Section = "Game";

    MPROPERTY(Setting, Tooltip("Enemies for each minute"))
    float SpawnRate = 10.0f;
};

// In the .cpp file of the module
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

void Register(MRegistries& Registries) override
{
    Registries.GetRegistry<MSettingRegistry>().Register<FSpawnSettings>();
}
```

The settings keep the values of the struct up to date. A session subsystem reads them in its `Initialize`, and again in `OnSettingsChanged`, which runs after each change:

```cpp
#include "World/Objects/MSession.h"

void BSpawnerBehavior::Initialize(MSession& Session)
{
    Settings = &Session.GetSubsystem<MSettingRegistry>().GetSettings<FSpawnSettings>();
}

void BSpawnerBehavior::OnSettingsChanged(const FStructInfo& Struct)
{
    if (&Struct == &LReflectionLibrary::GetStruct<FSpawnSettings>())
    {
        // Settings has the new values here
    }
}
```

A world subsystem gets no `OnSettingsChanged`. It keeps a pointer to the struct, which the settings keep up to date.

A setting can be a `bool`, an `int32`, a `float`, an `FString` or an enum. `Section` is the section of **Edit > Settings** that shows them. These specifiers describe a member:

| Specifier | Meaning |
| --- | --- |
| `Setting` | The member is a setting |
| `Tooltip("...")` | One line of help. Each setting needs one |
| `ClampMin(0.0f)`, `ClampMax(1.0f)` | The smallest and the largest number that the setting takes |
| `Units("cm")` | The unit that **Edit > Settings** shows after the number |
| `Advanced` | **Edit > Settings** hides the setting under a **More** row while it has its default |
| `ReadAtStart` | Read the value one time, at the start. The console cannot change it |
| `Cheat` | Shipping builds always use the default |
| `Preference` | A person's own choice. **Edit > Settings** shows it in the Editor group and saves it in the user file. The settings of one section are all preferences, or none are |

For one value that only the console uses, register a single setting. It gives a `TSetting` handle. Read it with `Get()`:

```cpp
FSettingDesc Desc;
Desc.Name = "game.Debug";
Desc.Section = "Game";
TSetting<float> Debug = Settings.Register<float>(Desc, 0.0f);
```

A single setting with `bPreference` set to true is a person's own choice, such as the look of the editor. **Edit > Settings** shows its section in the Editor group and saves it in the user file.

## Add your own command

Register a command when the game starts, and remove it when the game stops. The editor starts and stops your game each time that you play, and two commands cannot have the same name.

```cpp
#include "Core/Commands/Registries/MCommandRegistry.h"

void MMyGame::OnStart(MApplication& Application)
{
    FCommandDesc GiveOre("give ore", "Give Ore");
    GiveOre.Category = "My Game";
    GiveOre.Description = "Puts ore in the hold of the ship.";
    GiveOre.Inputs = {FCommandInput::MakeRequired("count", "number", "How much ore")};
    GiveOre.bCheat = true;
    GiveOre.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TOptional<int32> Count = Arguments.GetArgument("count").ToInt32();
        if (!Count.IsSet())
        {
            return MakeError("The ore is a whole number, such as give ore 5.");
        }
        AddOre(*Count);
        return FCommandResult("Done.");
    };
    Application.GetRegistries().GetRegistry<MCommandRegistry>().Register(MoveTemp(GiveOre));
}

void MMyGame::OnShutdown(MApplication& Application)
{
    Application.GetRegistries().GetRegistry<MCommandRegistry>().Unregister("give ore");
}
```

- The id can have more than one word. Type `give ore 5`: the first input needs no name. Type `give ore --count=5` to name it.
- The engine checks the inputs before your function runs: a required one must be there, and a `number` must be a number.
- Return an error when the command fails. The console shows it in red.
- A Shipping build does not run a command with `bCheat`.
- Your command also shows in the command bar, and an [AI program](../Toolkit/AIAssistants.md) can find and run it.

## Add your own command-line argument

Use an argument for something that only the start of the game reads, such as a seed. An argument has the form `-Name` or `-Name=Value`:

```cpp
const FCommandLine& CommandLine = Application.GetCommandLine();
const bool bAutopilot = CommandLine.HasFlag("Autopilot");
const TOptional<int64> Seed = CommandLine.GetInt("Seed");
const TOptional<FString> Open = CommandLine.GetValue("Open");
```

## Add game settings that designers change

Settings are for single values. For the values that make your game, such as its prefabs and its speeds, use one struct in a data file. The editor shows it as a form. For many values of one kind, such as items, make [a data type](Assets.md#make-your-own-data-type).

1. Write a struct with [properties](Reflection.md).
2. Register it in `Register` of your module: `Registries.GetRegistry<MComponentRegistry>().RegisterStruct<FMyGameSettings>();`
3. Build the project and open the editor.
4. Open **Edit > Settings > Scenes & Startup**.
5. Select **Create My Game Settings**. This makes the file and names it in the project.
6. Read it when the game starts:

```cpp
const TResult<FMyGameSettings> Settings = Application.ReadGameSettings<FMyGameSettings>();
if (Settings.IsError())
{
    LLogLibrary::Error(LogGame, "{}", Settings.GetError().Message);
    return;
}
```

## Reference

### Engine settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `window.Mode` | `Windowed` | How the window of the game stands on the screen: `Windowed` or `BorderlessFullScreen` |
| `window.Width`, `window.Height` | `1280`, `720` | The size of the window while it is not full screen. At least `320` and `240` |
| `r.VSync` | `true` | Wait for the display between frames |
| `r.DetailError` | `1` | How far a mesh may stray from its full shape, in pixels. `0` draws every triangle. See [Selene](Selene.md) |
| `r.OcclusionCulling` | `true` | Do not draw meshes that other things hide |
| `r.MostClusters` | `16777216` | The most clusters that one view may keep room for, its shadows included. The room grows when meshes need it. Those that do not fit draw whole |
| `r.VisibilityBuffer` | `true` | Work out the light of each pixel once, after all meshes are drawn. See [Inside the Renderer](Renderer.md#how-a-pixel-gets-its-light) |
| `r.ShadowCache` | `true` | Keep shadows from frame to frame |
| `r.AntiAliasing` | `true` | [Smooth the edges](AntiAliasing.md) of 3D views with perspective |
| `r.FastClouds` | `false` | Draw the clouds with fewer steps, for slower computers |
| `p.FixedStepRate` | `60` | Fixed steps in each second, at least `1`. Read at the start |
| `p.MaxStepsPerFrame` | `5` | The most fixed steps in one frame |
| `p.TimeScale` | `1` | The speed of the game, from `0` to `10`. A cheat |
| `audio.Volume` | `1` | The volume of all sounds, from `0` to `1` |
| `audio.MusicVolume`, `audio.EffectsVolume`, `audio.UIVolume` | `1` | The volume of one type of sound |
| `audio.Headphones` | `false` | Sounds come from around the head, for a player with headphones |
| `audio.MostVoices` | `64` | How many sounds are heard at once. Of more, the quietest go on without being heard |
| `audio.Rays` | `40` | How many lines a frame looks for walls with. More follow quick changes sooner, and cost more |
| `assets.ReadCooked` | `true` | Read models from their cooked data when it is there. Read at the start |
| `text.Language` | empty | The language that players see, such as `fr`. Empty is the language of the system. See [Localization](Localization.md#settings) |
| `text.SourceLanguage` | `en` | The language that the texts of the project are written in |
| `log.Level` | `Info` | The least important message in the log: `Verbose`, `Info`, `Warning` or `Error`. `-Verbose` sets `Verbose` |
| `debug.Show` | empty | The debug drawing that is on, such as `colliders,contacts` |
| `ui.Scale` | `1` | The size of the tool panels, from `0.5` to `3` |

The colors of the tool panels are not settings: each person picks them under **Settings › Appearance › Colors**. See [Tool UI](ToolUI.md#colors).

Each area is a settings struct of the module that owns it: `FWindowSettings`, `FRenderSettings`, `FTimeSettings`, `FAudioSettings`, `FAssetSettings`, `FTextSettings`, `FLogSettings` and `FWorldDebugSettings`. The editor adds its own settings, which start with `editor.` and `keys.`.

### Console commands

| Command | Effect |
| --- | --- |
| `help`, `cvars <prefix>`, `reset <setting>`, `clear` | Help with the console |
| `stat fps`, `stat unit`, `stat none` | Show the frame rate, show the times of a frame, or hide both. Refer to [Profiling](Profiling.md) |
| `show <name>` | Turn on or off a [view](Views.md), such as `colliders`. Alone, it lists them |
| `flows` | Show or hide each [flow](Flows.md#see-all-flows) that runs, with the steps where it is |
| `slomo <scale>` | Change the speed of the game. `0.5` is half speed |
| `camera <name>` | Look through a different camera. Alone, it lists them |
| `exposure auto`, `exposure <value>` | Change the exposure of the camera |
| `trace.save`, `trace.open`, `trace.export`, `trace.live` | Save and show [profiling](Profiling.md) traces |

`slomo`, `camera` and `exposure` are cheats.

### Command-line arguments

| Argument | Effect |
| --- | --- |
| `-area.Name=Value` | Set a setting |
| `-Project=File` | Use this `.project` file |
| `-Scene=Arena` | Start in this scene. Give a name, a path or an id |
| `-Exec="stat fps;show colliders"` | Run console commands at the start, with `;` between them |
| `-Verbose` | Write more to the log |
| `-ExitAfterFrames=60` | Stop after this number of frames |
| `-Screenshot=File.png` | Save the last frame. Needs `-ExitAfterFrames` |
| `-Offscreen` | Run without a window |
| `-NoSound` | Run without sound. The game works the same, but you hear nothing |
| `-Size=1920x1080` | Open the window with this width and height, and do not follow the `window` settings |
| `-Benchmark=30` | Measure the game for this number of seconds. Without a number, 30. Refer to [Profiling](Profiling.md) |
| `-BenchmarkReport=File` | Write the result of the benchmark to this file. Needs `-Benchmark` |
| `-Golden=File` | Do a picture test. `-GoldenOutput=Folder` selects where the pictures go |
| `-Validation` | Check the calls to the graphics card. Debug builds always do this |
| `-GpuBase` | Use only the graphics features that 2D scenes need, to see how a game runs on a card that cannot draw 3D |
| `-ShowPanels=Id,Id` | Open these tool panels |
| `-Layout=Name` | Start with this panel layout |
| `-Trace=File` | Open a profiling trace |
| `-Click=40:1200,300` | Click at frame 40, at this point. Needs `-ExitAfterFrames` |

Capital letters in an argument name are not important, and `--Name` is the same as `-Name`.

## Limits

- A value of the wrong type, or outside `ClampMin` and `ClampMax`, gives a warning in the log. The layer below it counts.
- If you write a wrong name in a file, the game gives no message. Use `cvars` to check the name.
- `p.FixedStepRate` and other read-only settings change only when the game starts again.
- Register each setting one time. If you register it in `OnStart` of your game, the second play in the editor stops with an error.

## Source

| Type | Responsibility |
| --- | --- |
| `MSettingRegistry`, `TSetting` | Hold the layers and give the values |
| `MConsole` | Runs commands and changes settings |
| `FCommandLine` | Reads the arguments of the program |
| `LApplicationSettingsLibrary` | Registers the engine settings and loads the files |
| `LApplicationCommandLineLibrary` | Applies the arguments of the engine |

`MSettingRegistry` and `FCommandLine` are in `Engine/Source/Engine/Core`. The others are in `Engine/Source/Engine/Application`.
