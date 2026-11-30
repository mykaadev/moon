# Writing Game Code

Everything here happens in your game class, the one named in `IMPLEMENT_GAME`.

## The callbacks

```cpp
class MMyGame final : public MGame
{
public:
    void OnStart(MApplication& Application) override;                         // once, before the first frame
    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override; // 60 times a second
    void OnUpdate(MApplication& Application, float DeltaTime) override;        // once per frame
    void OnRender(MRenderer& Renderer) override;                               // once per frame, to draw
    void OnShutdown(MApplication& Application) override;                       // once, at the end
};
```

Override only what you need.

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

Keys are physical positions named after a US keyboard: `EKey::W` is the key in the W position on every layout, so WASD works on AZERTY keyboards.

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

Without the blend, motion stutters whenever the screen's refresh rate is not a multiple of 60.

## Drawing

Coordinates are pixels, with (0, 0) at the top-left and Y pointing down.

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

Sprites, text and cameras come later in the engine's plan.

## Logging

Declare a category once at the top of a `.cpp` file, then log with `{}` placeholders:

```cpp
static constexpr FLogCategory LogMyGame{"MyGame"};

FLog::Info(LogMyGame, "Level {} loaded in {:.2f} seconds", LevelName, Seconds);
FLog::Warning(LogMyGame, "Health is low: {}", Health);
FLog::Error(LogMyGame, "Could not load '{}'", Path);
```

A wrong number of arguments is a compile error. Engine types such as `FString`, `FVector2` and `FGuid` can be logged directly. Run the game with `-Verbose` to also see `FLog::Verbose` messages.

## A debug panel

Dear ImGui is available in every game. Build windows in `OnUpdate`, inside `#if !ENGINE_BUILD_SHIPPING` so that debug tools never ship:

```cpp
#if !ENGINE_BUILD_SHIPPING
#include <imgui.h>
#endif

void OnUpdate(MApplication& Application, float DeltaTime) override
{
#if !ENGINE_BUILD_SHIPPING
    if (ImGui::Begin("Debug"))
    {
        ImGui::Text("Frame rate: %.0f fps", ImGui::GetIO().Framerate);
        ImGui::Text("Speed: %.0f px/s", Speed);
    }
    ImGui::End();
#endif
}
```

A debug panel shows values; it does not change tuning values such as `Speed`. Tuning values are `static constexpr` members with their unit in the comment, and settings are read-only at runtime.

While ImGui has keyboard focus (typing in a text field, for example), key presses do not reach `MInput`.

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

See [Core Utilities](../Reference/CoreUtilities.md) for the details.

## Useful command-line options

| Option | Effect |
| --- | --- |
| `-Verbose` | show verbose log messages |
| `-ExitAfterFrames=N` | quit by itself after N frames |
| `-Screenshot=shot.png` | with `-ExitAfterFrames`, save the last frame as a PNG |

## Ending the game

```cpp
Application.RequestExit();   // finishes the current frame, then quits
```
