# Engine Module

The Engine module turns Core into a running program: a window, a frame loop, input, drawing, debug UI, and access to the operating system. It wraps SDL3; no SDL type appears in its public headers.

## `MApplication`

Owns the platform layer, the window, input, the renderer and the ImGui context, and runs the frame loop.

```cpp
FApplicationDesc Desc;
Desc.Title = "My Tool";
Desc.WindowWidth = 1280;
Desc.WindowHeight = 720;

TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
if (Application.IsError()) { /* no display, no GPU... */ }

MMyClient Client;
return Application.GetValue()->Run(Client);
```

Games never write this: the game program does it for them. Tools such as the Launcher do.

### `FApplicationDesc`

| Field | Default | Meaning |
| --- | --- | --- |
| `Title` | `"Application"` | window title |
| `WindowWidth`, `WindowHeight` | 1280 × 720 | requested size in screen points; a tiling window manager may choose another |
| `bVSync` | `true` | wait for the display between frames |
| `FixedUpdateRate` | 60 | fixed steps per second |
| `MaxFixedStepsPerFrame` | 5 | beyond this, simulation time is dropped instead of piling up |
| `ExitAfterFrames` | unset | quit by itself after N frames |
| `ScreenshotPath` | empty | with `ExitAfterFrames`, save the last frame as PNG |

`Desc.ApplyCommandLine(CommandLine)` fills `ExitAfterFrames` and `ScreenshotPath` from `-ExitAfterFrames=N` and `-Screenshot=File`, so every program supports them the same way.

### While running

| Call | Gives |
| --- | --- |
| `GetInput()` | keyboard state for this frame |
| `GetRenderer()` | the renderer |
| `GetFrameCount()` | frames completed |
| `GetFixedDeltaTime()` | seconds per fixed step |
| `GetFixedStepAlpha()` | 0..1, progress towards the next fixed step, for smooth drawing |
| `RequestExit()` | finish this frame, then leave `Run` |
| `GetPlatformWindow()` | the SDL window, for platform code inside the engine |

## `MApplicationClient` and `MGame`

`MApplicationClient` is whatever the application runs. Its callbacks, in order:

```text
OnStart(Application)
every frame:
    OnFixedUpdate(Application, FixedDeltaTime)   0..N times
    OnUpdate(Application, DeltaTime)             once
    OnRender(Renderer)                           once
OnShutdown(Application)
```

`MGame` is the client base class for game projects. A project declares its game class with `IMPLEMENT_GAME(MMyGame)`, which defines `CreateGame()`; the generated `main()` passes that function to the game program.

## `MInput`

| Call | True when |
| --- | --- |
| `IsKeyDown(Key)` | the key is held |
| `WasKeyPressed(Key)` | it went down this frame |
| `WasKeyReleased(Key)` | it went up this frame |

`EKey` names physical key positions (US layout names): letters `A`–`Z`, `Num0`–`Num9`, `F1`–`F12`, `Escape`, `Enter`, `Space`, `Tab`, `Backspace`, arrows, and left/right Shift, Control and Alt.

Details:

- Operating-system key repeat is ignored.
- When the window loses focus, every key is released, so no key stays "stuck".
- While ImGui has keyboard focus, key presses go to ImGui, not to `MInput`.
- Adding a key to `EKey` without mapping it to a platform scancode is a compile error.

## `MRenderer`

Draws in screen pixels: (0, 0) at the top-left, Y down.

| Call | Does |
| --- | --- |
| `SetClearColor(Color)` | color each frame starts with |
| `FillRect(Position, Size, Color)` | filled rectangle; Position is its top-left corner; alpha blends |
| `GetOutputSize()` | drawable size in pixels (changes on resize) |

It uses SDL's 2D renderer (OpenGL, Vulkan or Direct3D, chosen by SDL). Sprites, text and cameras are next in the engine's plan; a 3D renderer comes later.

## ImGui

Every application has a Dear ImGui context, already set up:

- Windows created in `OnUpdate` or `OnRender` are drawn on top of the frame.
- The style is scaled for high-density displays, using a scalable font.
- Window positions are not saved between runs.

Include `<imgui.h>` and use the ImGui API directly.

## Platform services

### `MProcess`: run another program

```cpp
FProcessDesc Desc;
Desc.Arguments = {"cmake", "--version"};
Desc.WorkingDirectory = ProjectFolder;

// Capture output:
TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Desc);
// each frame:
Log += Process.GetValue()->ReadOutput();                 // never waits
if (TOptional<int32> ExitCode = Process.GetValue()->GetExitCode()) { /* finished */ }

// Or start and forget:
MProcess::Launch(Desc);
```

Standard output and standard error arrive together. Destroying an `MProcess` stops tracking the program but does not stop it; call `Kill()` for that.

### `MFileDialog`: native file and folder pickers

```cpp
// once, for example when a button is pressed:
Dialog.OpenFile(Application, "Project files", "project", StartFolder);
Dialog.OpenFolder(Application, StartFolder);

// every frame:
if (TOptional<FString> Chosen = Dialog.TakeResult()) { Use(Chosen.GetValue()); }
if (TOptional<FString> Error = Dialog.TakeError())   { Show(Error.GetValue()); }
```

The dialog never blocks the frame loop. The `MFileDialog` object must outlive the dialog on screen. On Linux this uses the desktop's file chooser portal or zenity; when neither is available, `TakeError()` reports it.

### `FPlatformPaths`

| Call | Gives |
| --- | --- |
| `GetExecutableDirectory()` | folder of the running program |
| `GetUserDataDirectory("Name")` | per-user folder for settings and saves (created if missing); `~/.local/share/Name` on Linux |
| `GetHomeDirectory()` | the user's home folder |

## Command-line options every application understands

| Option | Effect |
| --- | --- |
| `-ExitAfterFrames=N` | quit by itself after N frames |
| `-Screenshot=File.png` | with `-ExitAfterFrames`, save the last frame |

Programs add their own options; games also accept `-Verbose`.

## Automated runs

Without a display, set `SDL_VIDEO_DRIVER=dummy`: the program opens an invisible window and renders with SDL's software renderer. The smoke tests run this way, and screenshots work too:

```sh
SDL_VIDEO_DRIVER=dummy Projects/Sandbox/Binaries/Debug/Sandbox -ExitAfterFrames=30 -Screenshot=shot.png
```
