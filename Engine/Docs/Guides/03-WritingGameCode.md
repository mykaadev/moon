# 3. Writing Game Code

**Guide 3 of 18** · Previous: [2. Creating a Project](02-CreatingAProject.md) · Next: [4. Adding Content](04-AddingContent.md) · [All guides](../README.md#guides)

Everything here happens in your game class, the one named in `IMPLEMENT_GAME`.

You need: a project, as in [guide 2](02-CreatingAProject.md).

## The callbacks

```cpp
class MMyGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;                             // once, before the first frame
    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override; // 60 times a second
    void OnUpdate(MApplication& Application, float DeltaTime) override;           // once per frame
    void OnRender(MRenderer& Renderer) override;                                  // once per frame, to draw
    void OnShutdown(MApplication& Application) override;                          // once, at the end
    //~ End MApplicationClient
};
```

Override only what you need. [The frame loop](../Reference/Architecture.md#the-frame-loop) shows when each one runs.

**Which update?**

| Put it in | When | Examples |
| --- | --- | --- |
| `OnFixedUpdate` | it must behave the same at any frame rate | movement, physics, timers that affect gameplay |
| `OnUpdate` | it reacts once per frame | menus, "was a key just pressed", debug UI |

`OnFixedUpdate` runs zero, one or several times per frame so that it always advances exactly `FixedDeltaTime` seconds (1/60 by default).

## Reading input

```cpp
const MInput& Input = Application.GetInput();

if (Input.IsKeyDown(EKey::D))        { /* held this frame */ }
if (Input.WasKeyPressed(EKey::Space)) { /* went down this frame */ }
if (Input.WasKeyReleased(EKey::E))    { /* went up this frame */ }
```

Keys are physical positions named after a US keyboard: `EKey::W` is the key in the W position on every layout, so WASD works on AZERTY keyboards. [`MInput`](../Reference/EngineModule.md#minput) lists every key.

Reading keys is quick for a first try. A game that ships reads **actions** instead, such as Move or Jump, so the controls live in a data file and a gamepad works too: [guide 10](10-InputActions.md) shows how.

Read "held" keys in `OnFixedUpdate` and "pressed"/"released" in `OnUpdate`: a press lasts exactly one frame, and a frame may contain no fixed step.

## Moving things smoothly

Move in `OnFixedUpdate`, remember the previous position, and blend when drawing:

```cpp
void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override
{
    PreviousPosition = Position;
    Position += Velocity * FixedDeltaTime;
}

void OnUpdate(MApplication& Application, float DeltaTime) override
{
    Alpha = Application.GetFixedStepAlpha();   // 0..1: how far between two fixed steps
}

void OnRender(MRenderer& Renderer) override
{
    const FVector2 DrawPosition = PreviousPosition + (Position - PreviousPosition) * Alpha;
    Renderer.FillRect(DrawPosition, Size, FColor::White());
}
```

Without the blend, motion stutters whenever the screen's refresh rate is not a multiple of 60. `FVector2`, `FColor` and the other math types are in [Core Utilities: Math](../Reference/CoreUtilities.md#math).

## Drawing

These coordinates are screen pixels, with (0, 0) at the top-left and Y pointing down.

```cpp
void OnStart(MApplication& Application) override
{
    Application.GetRenderer().SetClearColor(FColor{24, 26, 33});   // background
}

void OnRender(MRenderer& Renderer) override
{
    Renderer.FillRect({100.0f, 100.0f}, {48.0f, 48.0f}, FColor{90, 170, 250});
    const FVector2 ScreenSize = Renderer.GetOutputSize();
}
```

The renderer also draws images and text, and draws the game world in centimeters through a camera. [`MRenderer`](../Reference/EngineModule.md#mrenderer) lists every call; [guide 4](04-AddingContent.md) loads a sprite and a font and draws them.

## Logging

Declare a category once at the top of a `.cpp` file, then log with `{}` placeholders:

```cpp
static constexpr FLogCategory LogMyGame{"MyGame"};

FLog::Info(LogMyGame, "Level {} loaded in {:.2f} seconds.", LevelName, Seconds);
FLog::Warning(LogMyGame, "Health is low: {}.", Health);
FLog::Error(LogMyGame, "Cannot load '{}'.", Path);
```

A wrong number of arguments is a compile error. Engine types such as `FString`, `FVector2` and `FGuid` can be logged directly. Run the game with `-Verbose` to also see `FLog::Verbose` messages. [Logging](../Reference/CoreUtilities.md#logging) has the levels and the output format; [format strings](../Reference/CoreTypes.md#format-strings) has the placeholder options.

## A debug panel

In Debug and Development builds, **F1** shows the developer overlay: a menu bar, a **Stats** panel (frame rate, frame time, window size) and an **Output Log** panel, docked around the game. Add a panel of your own with the [UI layer](../Reference/UI.md#panels-and-layouts):

```cpp
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Register({
        .Id = "MyGame.Stats",
        .Title = "My Game",
        .Draw = [this]()
        {
            if (SUI::BeginProperties("Stats"))
            {
                SUI::Property("Speed");
                SUI::Text(FString::Format("{:.0f} px/s", Speed));
                SUI::EndProperties();
            }
        },
    });
#endif
```

Register it in `OnStart` and unregister it in `OnShutdown`. [Guide 5](05-BuildingToolUI.md) builds panels and tool windows step by step.

A debug panel shows values; it does not change tuning values such as `Speed`. Tuning values are `MPROPERTY` values with defaults, which [reflection](../Reference/Reflection.md) shows in the editor and saves in scenes, and code never changes a setting: people do, through files, the command line or the console. The [Coding Standard](../Reference/CodingStandard.md#code-and-data) explains why.

While the UI has keyboard focus (typing in a text field, for example), key presses do not reach `MInput`.

## When something goes wrong

There are two kinds of problem, handled differently:

| Problem | Example | Use |
| --- | --- | --- |
| A bug in the code | an index past the end of an array | `ENGINE_CHECK(Index < Count);` stops the program with the file and line |
| A situation that can happen | a missing file, bad user input | return a `TResult` with a readable error |

```cpp
TResult<FString> LoadName(FStringView Path)
{
    TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return Text.GetValue().TrimStartAndEnd();
}
```

[Errors and checks](../Reference/CoreUtilities.md#errors-and-checks) explains both, and [`TResult`](../Reference/CoreTypes.md#results-tresultt) shows the type. File access is in [`FFileSystem`](../Reference/CoreUtilities.md#ffilesystem-the-disk).

## Useful command-line options

| Option | Effect |
| --- | --- |
| `-Verbose` | show verbose log messages |
| `-ExitAfterFrames=N` | quit by itself after N frames |
| `-Screenshot=shot.png` | with `-ExitAfterFrames`, save the last frame as a PNG |
| `-Project=File` | the `.project` file, when the executable is not inside its project ([details](../Reference/ProjectsAndLauncher.md#how-a-game-finds-its-project)) |

Your game can read options of its own with `Application.GetCommandLine()`, an [`MCommandLine`](../Reference/CoreUtilities.md#command-line-mcommandline):

```cpp
if (Application.GetCommandLine().HasFlag("Play")) { StartRun(); }
const int64 Seed = Application.GetCommandLine().GetInt("Seed").Get(1);
```

## Ending the game

```cpp
Application.RequestExit();    // finishes the current frame, then quits
Application.RequestExit(1);   // the same, but the program reports a failure
```

Use a nonzero exit code when the game cannot run, for example when an asset fails to load. [Smoke tests](06-WritingTests.md#smoke-tests) and scripts then see the failure.

## Next

[4. Adding Content](04-AddingContent.md): add images, fonts and data files to your game, and draw them.
