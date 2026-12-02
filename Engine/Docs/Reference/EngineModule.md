# Engine Module

The Engine module turns Core into a running program: a window, a frame loop, input, drawing, assets, debug UI, and access to the operating system. It wraps SDL3; no SDL type appears in its public headers.

[Guide 3](../Guides/03-WritingGameCode.md) uses most of this page in a game; [guide 4](../Guides/04-AddingContent.md) loads and draws assets.

## `MApplication`

Owns the platform layer, the window, input, the renderer, the asset manager, the ImGui context and the [UI layer](UI.md), and runs [the frame loop](Architecture.md#the-frame-loop).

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

Games never write this: the game program does it for them ([how a game is built](Architecture.md#how-a-game-is-built)). Tools such as the [Launcher](ProjectsAndLauncher.md#the-launcher) do.

### `FApplicationDesc`

| Field | Default | Meaning |
| --- | --- | --- |
| `Title` | `"Application"` | window title |
| `WindowWidth`, `WindowHeight` | 1280 × 720 | requested size in screen points; a tiling window manager may choose another |
| `bVSync` | `true` | wait for the display between frames; the default of the setting `r.VSync` |
| `FixedUpdateRate` | 60 | fixed steps per second; the default of `p.FixedStepRate` |
| `MaxFixedStepsPerFrame` | 5 | beyond this, simulation time is dropped instead of piling up; the default of `p.MaxStepsPerFrame` |
| `ExitAfterFrames` | unset | quit by itself after N frames |
| `ScreenshotPath` | empty | with `ExitAfterFrames`, save the last frame as PNG |
| `ContentDirectory` | empty | the folder with the project's assets; empty means no assets |
| `ConfigDirectory` | empty | the folder with the project's [settings files](Settings.md#layers); empty means none |
| `StartupData` | invalid | the data asset to read at startup; see [Assets](Assets.md) |
| `StartupScene` | invalid | the scene whose entities are in the world before the client's `OnStart`; see [Scenes](Scenes.md#the-startup-scene) |
| `CommandLine` | empty | the command line, for the client's own options |
| `DeveloperTools` | `Overlay` | how Debug and Development builds show the [developer tools](#the-developer-overlay): `Overlay` (a menu bar and panels over the game, toggled with the developer key), `Docked` (the panels only, always shown, for a client with its own menu bar, such as the [editor](Editor.md)), or `None` (the Launcher) |
| `DeveloperKey` | `EKey::F1` | the key that shows the developer overlay; empty for none |
| `DefaultLayout` | `"Default"` | the [layout](UI.md#layouts) that the panels start with, and that **Reset to** brings back; the editor uses `"Level design"` |
| `bDrawWorld` | `true` | false when the client draws the world itself, as the editor's viewport does: the application then only clears the frame and calls the client's render callbacks |
| `ConsoleKey` | `EKey::Grave` | the key that opens [the console](#the-console) in Debug and Development builds; empty for none |
| `UserFileName` | empty | the base name of the user's files: the [panel layout](UI.md#layouts) and the [settings](Settings.md); the title when empty |

`Desc.ApplyCommandLine(CommandLine)` keeps the command line and fills `ExitAfterFrames` and `ScreenshotPath` from `-ExitAfterFrames=N` and `-Screenshot=File`, so every program supports them the same way.

`Create` fails with a readable error when the content folder has broken `.meta` files, or when the startup data is missing or cannot be read. The game program fills `ContentDirectory`, `ConfigDirectory`, `StartupData` and `StartupScene` from the project file. `Create` reads the settings files before it opens the window, and fails when `p.FixedStepRate` is not above 0.

### While running

| Call | Gives |
| --- | --- |
| `GetInput()` | the [input](Input.md): actions, contexts, and the keys, mouse and gamepad of this frame |
| `AddInputActions(Id)` | loads an `.input` asset and adds its contexts and actions to the input |
| `GetRenderer()` | the renderer |
| `GetAssets()` | the asset manager: textures, fonts, sounds and data by asset id |
| `GetAudio()` | the [audio](Audio.md), which plays sounds; `audio.Volume` is its master volume |
| `GetUI()` | the [UI context](UI.md#the-context): style, fonts, notifications |
| `SetUserSetting(Name, Value)` | change a setting in the user's layer and save the user's file, as a menu choice does; `SViewMenu::DrawItems(Application)` draws the density and UI scale choices of a View menu |
| `GetSettings()` | the [settings](Settings.md): the engine's, such as `r.VSync`, and the game's own |
| `GetConsole()` | [the console](#the-console): its commands and output |
| `GetWorld()` | the game's [world](World.md), with the [2D physics](Physics2D.md) in it; the application steps it after `OnFixedUpdate` and `OnUpdate`, and draws its sprites |
| `GetSession()` | the [session](World.md#subsystems): subsystems that every world of the application runs, and that outlive each world |
| `GetComponentTypes()` | the [component types](Reflection.md#components-and-behaviours-in-tools) that tools can show, edit and save; a game registers its own in a static `RegisterComponents` |
| `SetWorldRunning(bRunning)`, `IsWorldRunning()` | stop or resume stepping the game's world; the client's callbacks still run. The editor pauses a game this way |
| `StepWorld()`, `IsWorldSteppingNow()` | while stopped, one fixed step of the world at the next fixed step; whether the world steps in the fixed step that runs now |
| `ResetWorld()` | replace the game's world with an empty one; the old world's behaviours (with their `OnDestroy`) and scene subsystems end at once; the session's subsystems stay. The editor starts and ends play this way |
| `LoadScene(SceneAsset)` | add the entities of a [scene](Scenes.md) to the game's world; returns how many |
| `GetStartupData()` | the values of the project's startup data, or null when it has none |
| `GetCommandLine()` | the command line, an [`MCommandLine`](CoreUtilities.md#command-line-mcommandline), for options of your own (`-Play`, `-Seed=3`) |
| `GetTitle()` | the program's name, as in its window title |
| `GetFrameCount()` | frames completed |
| `GetRunSeconds()` | real seconds since `Run` started, for what moves in tools, such as a thumbnail that plays |
| `GetFrameRate()` | frames per second, measured over the last half second (0 before that) |
| `GetFixedDeltaTime()` | seconds per fixed step |
| `GetFixedStepAlpha()` | 0..1, progress towards the next fixed step, for smooth drawing |
| `GetTimeScale()` | game time for each second of real time, the setting `p.TimeScale` |
| `SetPlayStart(Location)`, `GetPlayStart()` | where the game is asked to start its player, such as by the editor's Play from Here; unset for the game's own start. A game with a player reads it in `OnStart`, as Moon Miner starts its ship there |
| `RequestExit(ExitCode = 0)` | finish this frame, then leave `Run`. A nonzero code reports a failure: `Run` returns the first one, so [smoke tests](../Guides/06-WritingTests.md#smoke-tests) catch it |
| `GetPlatformWindow()` | the SDL window, for platform code inside the engine |

## `MApplicationClient` and `MGame`

`MApplicationClient` is whatever the application runs. Its callbacks, in order:

```text
(the startup scene loads)
OnStart(Application)
every frame:
    OnFixedUpdate(Application, FixedDeltaTime)   0..N times, each followed by the world's fixed step
    OnUpdate(Application, DeltaTime)             once, followed by the world's update
    OnRenderBackground(Renderer)                 once, under the world's sprites, with the world's camera
    OnRender(Renderer)                           once, on top of the world's sprites
OnShutdown(Application)
```

When the user closes the window, `OnCloseRequested(Application)` answers first: true quits, false keeps running, as the editor does to ask about unsaved work. `RequestExit` does not ask.

`MGame` is the client base class for game projects ([guide 3](../Guides/03-WritingGameCode.md#the-callbacks) explains which callback to use for what). A project declares its game class with `IMPLEMENT_GAME(MMyGame)`, which defines `CreateGame()` and `RegisterGameComponents()`; the generated `main()` passes both to the game program. `RegisterGameComponents` calls the game class's static `RegisterComponents(MComponentRegistry&)` when it has one, before the startup scene loads:

```cpp
static void RegisterComponents(MComponentRegistry& Types) { Types.Register<FShipComponent>(); }
```

## `MInput`

Gameplay reads actions, which [Input](Input.md) explains: `FindAction`, `IsActionActive`, `WasActionPressed`, `GetAxis`, `GetAxis2D`, and contexts. The raw devices are there for tools and quick tests:

| Call | True when |
| --- | --- |
| `IsKeyDown(Key)` | the key is held |
| `WasKeyPressed(Key)` | it went down this frame |
| `WasKeyReleased(Key)` | it went up this frame |
| `IsMouseButtonDown(Button)`, `WasMouseButtonPressed(Button)` | the mouse button is held, or went down this frame |

`MInput::GetKeyName(Key)` gives a key's name as a US keyboard shows it, such as `"F1"` or `"Space"`, for menus and hints.

`EKey` names physical key positions (US layout names): letters `A`–`Z`, `Num0`–`Num9`, `F1`–`F12`, `Escape`, `Enter`, `Space`, `Tab`, `Backspace`, `Grave` (left of 1), arrows, and left/right Shift, Control and Alt.

Details:

- Operating-system key repeat is ignored.
- When the window loses focus, every key and mouse button is released, so nothing stays "stuck".
- While ImGui has keyboard focus, key presses go to ImGui, not to `MInput`; the developer and console keys still reach the tools. Clicks on a tool panel do not reach `MInput`.
- The first gamepad connected is used, read once a frame.
- Adding a key to `EKey` without mapping it to a platform scancode is a compile error.

## `MRenderer`

Draws each frame in two coordinate spaces:

| Space | Units | Origin and axes | Used for |
| --- | --- | --- | --- |
| Screen | pixels | top-left corner, Y down | HUD, menus, text |
| World | centimeters | wherever the camera looks, Y **up** | the game world |

Rotations are in radians, counterclockwise as you see them on the screen, in both spaces.

| Call | Does |
| --- | --- |
| `SetClearColor(Color)`, `GetClearColor()` | color each frame starts with |
| `CreateRenderTarget(Size)` | a texture that drawing can go into, Size pixels large, such as the picture of the editor's viewport |
| `SetRenderTarget(Target)` | draw into Target, or into the window again when it is null; positions and `GetOutputSize()` are then the target's |
| `Clear(Color)` | fill whatever is drawn into now, the window or a render target |
| `GetOutputSize()` | drawable size in pixels: the game's part of the window, which the overlay's docked panels make smaller (changes on resize) |
| `FillRect(Position, Size, Color)` | screen space: filled rectangle; Position is its top-left corner; alpha blends |
| `DrawTexture(Texture, Position, Size, Rotation, Tint)` | screen space: an image that turns around its center; Tint multiplies its colors (white leaves them as they are) |
| `DrawText(Font, Text, Position, Color)` | screen space: text; Position is the top-left corner of the first line; `\n` starts a new line |
| `MeasureText(Font, Text)` | the width and height that `DrawText` would cover |
| `SetCamera(Camera)`, `GetCamera()` | the camera that world-space drawing uses |
| `DrawSprite(Texture, Center, WorldSize, Rotation, Tint)` | world space: an image centered on Center, WorldSize centimeters large |
| `DrawWorldCircle(Center, Radius, Color)` | world space: the outline of a circle |
| `DrawTriangles(Texture, Vertices, Indices)` | screen space: triangles of `FRenderVertex` corners (position, color, texture coordinate), textured or plain; the editor draws sprites seen from any side this way |
| `DrawLine(From, To, Color, Thickness)` | screen space: a line |

It uses SDL's 2D renderer (OpenGL, Vulkan or Direct3D, chosen by SDL). A 3D renderer comes later.

### `FCamera2D`

A plain struct: `Center` (the world point in the middle of the screen, in cm) and `PixelsPerCentimeter` (the zoom).

```cpp
FCamera2D Camera;
Camera.Center = ShipPosition;                            // follow the ship
Camera.PixelsPerCentimeter = Viewport.Y / 1500.0f;       // show 15 m of world, top to bottom
Renderer.SetCamera(Camera);
```

`WorldToScreen` and `ScreenToWorld` convert points; `GetVisibleWorldSize` tells how much world fits on the screen. Pass `Renderer.GetOutputSize()` as the viewport.

### `MTexture` and `MFont`

- `MTexture` is an image in GPU memory. `GetSize()` is its size in pixels; `GetUITextureId()` is the handle that [`SUI::Image`](UI.md#text) draws it with.
- `MFont` is a TrueType font rendered once, at one pixel height, into a texture of glyphs. It covers the printable ASCII characters; other characters draw as `?`. `GetLineHeight()` is the distance between lines.

Game code does not create them: it asks the asset manager, which loads each one once.

## `MAssetManager`

Loads the project's assets by asset id. `Application.GetAssets()` returns it.

| Call | Gives |
| --- | --- |
| `LoadTexture(Id)` | `TResult<TSharedPtr<MTexture>>`, loaded now; the same object again while anything holds it |
| `RequestTexture(Id)`, `FindTexture(Id)` | starts loading a texture on a [worker](CoreUtilities.md#jobs-mjobsystem) and returns at once; the texture, once it is loaded, else null. A failed texture is logged once and not tried again |
| `LoadFont(Id, PixelHeight)` | `TResult<TSharedPtr<MFont>>`; one font object per id and pixel height |
| `LoadSound(Id)` | `TResult<TSharedPtr<MSound>>`, a `.wav` file's samples; the same object again while anything holds it ([Audio](Audio.md)) |
| `LoadData(Id)` | `TResult<MDataAsset>`, read from the file each time |
| `GetRegistry()` | the index of every asset of the project |
| `GetChangedFiles()` | the content files that other programs changed in this frame; outside Shipping builds, textures reload in place and the rest loads fresh ([Assets](Assets.md#files-changed-while-the-program-runs)) |

Loading by request is how the world's sprites load: the world renderer asks for a texture it does not have yet and draws the sprite a frame or two later. A worker reads and decodes the file into an `FImage` (`FImageFile::LoadPng`); once per frame, on the main thread, the application's call to `Update` turns finished images into textures (`MRenderer::CreateTexture`). Nothing waits on a file in the middle of a frame.

Each call fails with a message that names the id, the file and what is wrong: no asset has the id, or the asset is a font where a texture was asked for. [Assets](Assets.md) explains ids, `.meta` files and data files; [Adding Content](../Guides/04-AddingContent.md) shows the whole workflow.

## The UI layer and ImGui

Every application has a Dear ImGui context and the engine's [UI layer](UI.md) on top of it, already set up:

- The UI context brings the fonts and the style, scaled for the display, and draws notifications above everything.
- Panels built in `OnUpdate` or `OnRender` are drawn on top of the frame.
- Docking is on, so panels can be docked into each other. Where the panels are is saved per user as a [layout](UI.md#layouts).

Draw with the `SUI` widgets (`#include "UI/Widgets/SUI.h"`); [guide 5](../Guides/05-BuildingToolUI.md) shows how. Debug panels go inside `#if !ENGINE_BUILD_SHIPPING`. ImGui's own API still works for a widget the layer does not have yet, but new tools use the layer.

## The developer overlay

In Debug and Development builds, the developer key (F1 unless `FApplicationDesc::DeveloperKey` says otherwise) shows and hides the developer overlay:

- a menu bar, with "Moon" at its start: **Window** lists every panel by group, then the layouts (the presets, the user's saved layouts, **Save Layout as…** and **Reset to Default**); **View** switches between compact and comfortable density and the UI scale (100, 125 or 150%); at its end, the layout in use, with "· modified" after a change;
- the panels, docked around the game: the engine's **Stats** (frame rate, frame time, frame count, fixed step, window size, UI scale, build), **Output Log** (`Debug.Output`: the recent log lines, with the time, the category and the message, filtered by level and text), **Insights** (closed at first; see below), **Console Variables** ([the console](#the-console)) and **Input** (the contexts and actions, live; see [Input](Input.md#the-input-panel)), and the panels the game registers. Right-click a tab to close it, move it to another side or float it.

While the overlay shows, the game draws in the area between the menu bar and the docked panels, so no panel hides the HUD; the renderer's output size is that area.

**Insights** is the profiler of the overlay: the frame graph with the 60 and 120 fps budget lines, the timeline of the selected frame with its [trace zones](CoreUtilities.md#profiling-ftrace) on each thread, and the time per zone name. Times show in milliseconds, or in microseconds under one millisecond. Click a frame bar to look at it (recording pauses), **Next Hitch** jumps to the next frame slower than 16.7 ms (after the last, back to the first), **Stop Recording** keeps the frames still, and **Record** follows the newest frame again. The loop records `PollEvents`, `FixedUpdate`, `World.FixedUpdate`, `Update`, `World.Update`, `Render`, `UI` and `Present`; games add their own zones with `ENGINE_TRACE_SCOPE`. **◀** and **▶** step a frame at a time.

**Save** keeps the shown frames as an `.mtrace` file in the traces folder (`Engine/Traces` in the user's data folder, named by its frames, such as `Frames-1200-1799.mtrace`), **Open** shows a saved one instead of the live trace, with its name in a tag and **Live** to go back, and **Export** writes a Chrome trace JSON file beside it. The console has the same as `trace.save`, `trace.open <file>`, `trace.export` and `trace.live`, and `-Trace=<file>` opens one at start. The **Insights viewer**, `Engine/Binaries/<Configuration>/Insights -Trace=<file>`, is a program of its own that shows a trace over the whole window, without running the game; the layout preset **Insights** puts the panel there in any program.

`-ShowPanels=Debug.Insights,MyGame.Player` shows the overlay at start with those panels open and in front, and `-Layout=Debug` with that layout, for scripts and screenshots.

The overlay's code is the Engine module's `DeveloperTools` area, laid out as tools are ([Module layout](CodingStandard.md#module-layout)): `SDeveloperTools`, `SDeveloperConsole` and `SDeveloperInput` only draw; the `FDeveloperTools`, `FDeveloperConsole` and `FDeveloperInput` libraries do the work over their `Data/` structs; and `MLogHistory` keeps the newest log lines for the Output Log, taking lines from any thread.

The overlay starts hidden; a game can show it with `Application.GetUI().SetPanelsVisible(true)`. Shipping builds have no overlay. The Launcher turns it off, because its whole window is UI. [Guide 5](../Guides/05-BuildingToolUI.md#step-1-a-debug-panel) adds a panel to it.

## The console

In Debug and Development builds, the console key (**`**, the key left of 1) opens a see-through strip over the top half of the window. Type a setting's name to see its value, its default and the layer it comes from; type its name and a value to change it until the program quits; type a command to run it. While you type, suggestions show matching commands and settings: **Tab** completes, **Up** and **Down** choose a suggestion or, without suggestions, walk the history. **Escape** closes it. Keys typed into the console do not reach the game. [Guide 9](../Guides/09-SettingsAndConsole.md) walks through it.

| Command | Does |
| --- | --- |
| `help` | lists the commands |
| `cvars <prefix>` | lists the settings, or those whose names start with the prefix |
| `reset <setting>` | undoes the console's change to a setting |
| `clear` | removes the output |
| `stat fps`, `stat unit`, `stat none` | show or hide the frame rate, the frame, game, render and UI times and the fixed steps of the last frame against `p.MaxStepsPerFrame`, or neither, in the top-right corner of the game |
| `slomo <scale>` | sets the cheat `p.TimeScale`: 0.5 is half speed, 0 pauses |
| `show [category \| all \| none]` | switches a kind of [debug drawing](DebugDraw.md) on or off, such as `show colliders`; alone, lists them. Not in Shipping builds |

The overlay's **Console Variables** panel (`Debug.ConsoleVariables`) lists every setting with its value (with the changed mark when it differs from the default), default, layer and flags, and edits values in the console layer. **Save Changes to User** moves the console's changes into the user's settings file; it is off when the run keeps no user settings, as in automated runs.

`-Exec="stat unit;show colliders"` runs commands after the game's `OnStart`, and logs each answer.

A game adds commands through `Application.GetConsole()`:

```cpp
Application.GetConsole().RegisterCommand({
    .Name = "show colliders",                  // one or more words
    .Arguments = "",                           // for help, such as "<count>"
    .Description = "Show or hide the collision circles",
    .bCheat = false,                           // Shipping builds refuse cheats
    .Run = [this](MConsole& Console, TArrayView<const FString> Arguments)
    {
        Console.Print("Collision circles on.", EConsoleTone::Success);
    },
});
```

| `MConsole` call | Does |
| --- | --- |
| `RegisterCommand(Desc)`, `UnregisterCommand(Name)` | adds or removes a command; the longest name that the typed words start with wins, and the rest are its arguments |
| `Execute(Line)` | runs a typed line: a setting, a setting and a value, or a command |
| `Print(Text, Tone)`, `Clear()` | output: `Normal`, `Input`, `Muted`, `Success`, `Warning`, `Error` |
| `GetLines()`, `GetHistory()`, `GetSuggestions(Text, MaxCount)`, `GetCommands()` | what the console shows |

The console object exists in every build; Shipping builds have no key to open it and refuse cheats.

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

### `FPlatformShell`: open files and web pages

| Call | Does |
| --- | --- |
| `OpenUrl(Url)` | opens a web address in the default browser |
| `OpenFile(Path)` | opens a file or folder in the application the system uses for it |

Both return a `TResult<void>`; the Launcher's Documentation button uses `OpenFile`.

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
| `-area.Name=Value` | sets a [setting](Settings.md) for this run, such as `-r.VSync=false` or `-log.Level=Verbose` |
| `-Exec="Command;Command"` | runs [console](#the-console) commands after the game starts |
| `-Click=Frame:X,Y[,right\|move\|down\|up];...` | with `-ExitAfterFrames`, moves the mouse to a window point the frame before, clicks the left (or right) button there at that frame, and lets go the next, as a hand would; with `move`, only moves the mouse there at that frame; with `down` and `up`, presses the left button there and lets it go apart, with moves between them for a drag. Automated runs use it to open menus, press buttons, show tooltips and drag before a screenshot |

Programs add their own options; games also accept `-Verbose` and `-Project=File` ([how a game finds its project](ProjectsAndLauncher.md#how-a-game-finds-its-project)). The [Launcher's options](ProjectsAndLauncher.md#command-line) are in its reference. A client reads its own options with `GetCommandLine()`.

## Automated runs

Without a display, set `SDL_VIDEO_DRIVER=dummy`: the program opens an invisible window and renders with SDL's software renderer. The smoke tests run this way, and screenshots work too:

```sh
SDL_VIDEO_DRIVER=dummy Projects/Sandbox/Binaries/Debug/Sandbox -ExitAfterFrames=30 -Screenshot=shot.png
```
