# 9. Settings and the Console

**Guide 9 of 18** · Previous: [8. Adding a Third-Party Library](08-AddingAThirdPartyLibrary.md) · Next: [10. Input Actions](10-InputActions.md) · [All guides](../README.md#guides)

Settings are values that people change without rebuilding: VSync, the log level, a debug view. The console is where you change them while the game runs, and where you run debug commands. In this guide you use both, then add a setting and a command to your own game.

You need: a game that builds and runs in Debug or Development, as in [guide 3](03-WritingGameCode.md).

## Step 1: Open the console

Run your game and press **`** (the key left of 1). A strip opens at the top of the window. Type, and press **Enter**:

```text
help                 lists the commands
stat fps             shows the frame rate in the corner; again to hide it
stat unit            shows the frame, game, render and UI times
r.VSync              shows the setting: its value, its default, where the value comes from
r.VSync false        changes it until the game quits
cvars r.             lists the settings whose names start with "r."
reset r.VSync        undoes the console's change
slomo 0.5            runs the game at half speed; slomo 1 goes back
```

- While you type, suggestions show the commands and settings that match, with their type and value. **Tab** completes the first one; **Up** and **Down** choose another.
- Without suggestions, **Up** and **Down** walk back through what you typed before.
- **Escape** or **`** closes the console. Keys you type into it do not reach the game.

Shipping builds have no console, and keep cheats such as `slomo` off.

## Step 2: Look at every setting

Press **F1**, then choose **Window → Console Variables**. The panel lists every setting with its value, its default, the layer it comes from (Default, Project, Platform, User, Command line or Console), and whether it is a cheat or read at start. Change a value in the table: it goes into the console layer, like a typed change.

Console changes last until the game quits. To keep them, press **Save Changes to User**: they move into your user settings file, `~/.local/share/Engine/Settings/<Game>.toml`, which the game reads at every start.

The **View** menu writes your UI density and scale there too, so they stay as you left them.

## Step 3: Set values without the console

The same settings come from files and the command line ([layers](../Reference/Settings.md#layers)):

```toml
# <YourProject>/Config/Project.toml: shared with the team, in version control
[log]
Level = "Warning"
```

```sh
Projects/MyGame/Binaries/Debug/MyGame -r.VSync=false -log.Level=Verbose
```

A value from the command line beats the files, and a console change beats both. A broken value is reported in the log and skipped, so the game still starts.

## Step 4: Add a setting to your game

Register the setting in `OnStart`, keep the handle, and read it where you need it:

```cpp
#include "Settings/MSettings.h"

void MMyGame::OnStart(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    ShowPaths = Application.GetSettings().Register<bool>({
        .Name = "MyGame.ShowPaths",
        .Description = "Draw the paths the enemies follow",
    }, false);
#endif
}

void MMyGame::OnRender(MRenderer& Renderer)
{
#if !ENGINE_BUILD_SHIPPING
    if (ShowPaths.Get())
    {
        DrawPaths(Renderer);
    }
#endif
}

void MMyGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetSettings().Unregister("MyGame.ShowPaths");
#endif
}
```

```cpp
// In the class
#if !ENGINE_BUILD_SHIPPING
    /** MyGame.ShowPaths: draw the enemies' paths */
    TSetting<bool> ShowPaths;
#endif
```

- Name it `YourGame.Name`, like your panel ids. Type `MyGame.ShowPaths true` in the console, or put `[MyGame] ShowPaths = true` in a settings file.
- A setting holds a `bool`, an `int32`, a `float` or an `FString`; text can list its `Options`. Set `bCheat` for a cheat and `bReadOnly` for a value read once at start.
- To react to a change, give the setting an `OnChanged` function rather than checking the value every frame.
- Settings are switches and preferences. A gameplay tuning value, such as a speed, belongs in your data instead ([coding standard](../Reference/CodingStandard.md#code-and-data)).

## Step 5: Add a console command

A command runs code with the words typed after its name:

```cpp
#if !ENGINE_BUILD_SHIPPING
Application.GetConsole().RegisterCommand({
    .Name = "toggle paths",
    .Description = "Show or hide the enemies' paths: MyGame.ShowPaths",
    .Run = [this, &Settings = Application.GetSettings()](MConsole& Console, TArrayView<const FString>)
    {
        (void)Settings.SetValue("MyGame.ShowPaths", ShowPaths.Get() ? "false" : "true", ESettingLayer::Console);
        Console.Print(FString::Format("Paths {}.", ShowPaths.Get() ? "on" : "off"), EConsoleTone::Success);
    },
});
#endif
```

Remove it in `OnShutdown` with `Application.GetConsole().UnregisterCommand("toggle paths")`, inside the same `#if`, since the setting it uses exists only outside Shipping. A name can have several words, such as `give ore`; the console picks the longest name that the typed words start with, and passes the rest as arguments. Pick names the engine does not use: `help` lists them. The engine's `slomo`, which sets `p.TimeScale`, is a complete example.

To draw something on demand, such as the paths themselves, a [debug drawing](../Reference/DebugDraw.md) category is often simpler than a command: the engine's `show` switches it, and the editor's viewport lists it.

## Step 6: Run commands at start

`-Exec` runs console commands after your game's `OnStart`, which helps scripts and screenshots:

```sh
Projects/MyGame/Binaries/Debug/MyGame -Exec="stat unit;show paths" -ExitAfterFrames=120 -Screenshot=Paths.png
```

Each command and its answer also go to the log.

## Next

[10. Input Actions](10-InputActions.md): read actions instead of keys, with gamepad support and controls in data. [Settings](../Reference/Settings.md) and [the console](../Reference/EngineModule.md#the-console) have the details of this guide.
