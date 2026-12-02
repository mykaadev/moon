# A Trip to the Moon

This page follows Moon Miner from its `main()` to the moment its first rule runs, in the order the code runs. Each stop names the file and the function, so you can read them side by side. The parts themselves are explained elsewhere: [Architecture](Architecture.md) for folders and modules, [Engine Module](EngineModule.md) for the application, [World](World.md) for entities, behaviours and subsystems. [Guide 3](../Guides/03-WritingGameCode.md#the-callbacks) and [guide 11](../Guides/11-BuildingOnTheWorld.md) show the same path from the game's side.

## The whole trip

```text
main()                                  <Project>/Intermediate/<Configuration>/Generated/MoonMinerGameMain.cpp
└─ RunGameProgram                       Programs/Game/Private/GameProgram.cpp
   ├─ MCommandLine::Parse, -Verbose
   ├─ FProjects::LoadDescriptor         MoonMiner.project
   ├─ FApplicationDesc, ApplyCommandLine
   ├─ MApplication::Create              Runtime/Engine/Private/Application/Application.cpp
   │  ├─ InitializeSettings             settings files, command line, the engine's settings
   │  ├─ SDL_Init, SDL_CreateWindow
   │  ├─ MRenderer::Create
   │  ├─ MAssetManager::Create          the asset registry
   │  ├─ MAudio::Create                 the audio device
   │  ├─ MWorld::Create, MPhysics2D, MWorldRenderer
   │  ├─ the startup data               Content/GameData.toml
   │  └─ InitializeImGui                ImGui, MUIContext, SDeveloperTools
   ├─ RegisterGameComponents            MMoonMinerGame::RegisterComponents
   ├─ CreateGame                        IMPLEMENT_GAME(MMoonMinerGame)
   └─ MApplication::Run
      ├─ LoadScene                      the startup scene, when the project has one
      ├─ MMoonMinerGame::OnStart        content, input actions, subsystems, the session's records, entities
      ├─ -Exec commands
      └─ each frame
         ├─ PollEvents, UpdateActions, BeginImGuiFrame
         ├─ RunFixedSteps               N times: OnFixedUpdate, then MWorld::FixedUpdate
         ├─ OnUpdate, then MWorld::Update, MAudio::Update, then the developer tools
         ├─ clear, camera, OnRenderBackground, sprites, OnRender, tool UI
         └─ present
MWorld::FixedUpdate, MWorld::Update     Runtime/World/Private/World/MWorld.cpp
   ├─ StartNew                          OnStart, once for each new subsystem, then each new behaviour
   └─ RunGroup                          each tick group: its subsystems, then its behaviours
      └─ MMiningClock::OnFixedUpdate    the end of the trip
```

The right column says where each step lives. Source paths are under `Engine/Source/`; `MoonMiner.project` and `Content/` are in the project's folder.

## 1. `main()`

A game has no `main()` in its source. [`engine_project`](BuildSystem.md#engine_project) in `Projects/MoonMiner/CMakeLists.txt` fills the template [GameMain.cpp.in](../../CMake/Templates/GameMain.cpp.in) with the project's name, and writes `Intermediate/<Configuration>/Generated/MoonMinerGameMain.cpp` ([EngineModule.cmake](../../CMake/EngineModule.cmake)). It is one call:

```cpp
int main(int ArgumentCount, char** Arguments)
{
    return RunGameProgram(ArgumentCount, Arguments, "@ENGINE_PROJECT_NAME@", &CreateGame, &RegisterGameComponents);
}
```

`CreateGame` and `RegisterGameComponents` are the functions that [`IMPLEMENT_GAME(MMoonMinerGame)`](EngineModule.md#mapplicationclient-and-mgame) defines, on the last line of [MMoonMinerGame.cpp](../../../Projects/MoonMiner/Source/MoonMiner/Private/Game/MMoonMinerGame.cpp); [MGame.h](../../Source/Runtime/Engine/Public/Application/MGame.h) declares them. `main()` only passes them on.

## 2. The command line and the project file

[`RunGameProgram`](../../Source/Programs/Game/Private/GameProgram.cpp) is the code that every game shares. It first parses the arguments into an [`MCommandLine`](CoreUtilities.md#command-line-mcommandline); `-Verbose` lowers the log level at once, so even the first messages show. Then it [finds the project file](ProjectsAndLauncher.md#how-a-game-finds-its-project): `-Project=File`, or `MoonMiner.project` two folders above the executable. `FProjects::LoadDescriptor` ([FProjects.cpp](../../Source/Runtime/Projects/Private/Projects/Library/FProjects.cpp)) reads and checks it. A missing or broken file ends the program with exit code 1, before any window opens.

The game program then fills an [`FApplicationDesc`](EngineModule.md#fapplicationdesc):

| Field | Moon Miner's value | From |
| --- | --- | --- |
| `Title` | `MoonMiner` | the name in `main()` |
| `ContentDirectory` | `Projects/MoonMiner/Content` | the folder of the `.project` file |
| `ConfigDirectory` | `Projects/MoonMiner/Config` | the same folder; Moon Miner has no settings files yet |
| `StartupData` | the id of `Content/GameData.toml` | `StartupData` in [`MoonMiner.project`](ProjectsAndLauncher.md#the-project-file) |
| `CommandLine`, `ExitAfterFrames`, `ScreenshotPath` | as given | `Desc.ApplyCommandLine(CommandLine)` |

`ApplyCommandLine` ([MApplication.cpp](../../Source/Runtime/Engine/Private/Application/MApplication.cpp)) keeps the whole command line, so the game can read its own options later, and checks `-ExitAfterFrames=N` and `-Screenshot=File`. A bad value also ends the program with exit code 1.

## 3. Creating the application

`MApplication::Create` ([MApplication.cpp](../../Source/Runtime/Engine/Private/Application/MApplication.cpp)) builds the [application](EngineModule.md#mapplication) in this order. A step that fails returns a readable error; `RunGameProgram` logs it and returns 1. After the settings step, an early return is safe: the destructor releases whatever exists.

| # | Step | Code | Fails when |
| --- | --- | --- | --- |
| 1 | the object, with its console and its input | `new MApplication(Desc)` | never |
| 2 | the settings | `InitializeSettings` | `p.FixedStepRate` is not above 0 |
| 3 | the platform layer: video and gamepads | `SDL_Init` | there is no display |
| 4 | the window | `SDL_CreateWindow` | SDL cannot open it |
| 5 | the renderer | `MRenderer::Create` | SDL cannot make a renderer |
| 6 | the asset manager and its registry | `MAssetManager::Create` | a `.meta` file in `Content/` is broken |
| 7 | the game's world and its renderer | `MWorld::Create`, `MWorldRenderer` | never |
| 8 | the startup data | `Assets->LoadData(Desc.StartupData)` | the id is unknown, or the file does not parse |
| 9 | ImGui, the UI layer, the developer tools | `InitializeImGui` | the UI fonts or the ImGui backends cannot start |

The next three sections walk through these steps.

## 4. The console and the settings

Two members exist as soon as the object does: `MConsole Console{Settings}`, whose constructor registers `help`, `cvars`, `reset` and `clear` ([MConsole.cpp](../../Source/Runtime/Engine/Private/Console/MConsole.cpp)), and `MInput Input`, still without actions. Then `InitializeSettings` fills the [settings layers](Settings.md#layers). The files come first, so each setting gets its value the moment it registers:

```cpp
LoadFile(ESettingLayer::Project, FPath::Combine(Desc.ConfigDirectory, "Project.toml"));
LoadFile(ESettingLayer::Platform, FPath::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.toml", SDL_GetPlatform())));
// ... the user's file, except in Shipping builds and automated runs
Settings.LoadCommandLine(Desc.CommandLine);

VSyncSetting = Settings.Register<bool>({
    .Name = "r.VSync",
    // ...
}, Desc.bVSync);
```

The last argument of `Register` is the Default layer, here a field of `FApplicationDesc`. The engine registers [its settings](Settings.md#the-engines-settings) this way, then the `slomo` command. A broken file is reported and skipped. The Console layer stays empty until someone types into [the console](EngineModule.md#the-console). Moon Miner registers its own setting later, in `OnStart`; a value for it in a file read here still applies. `MSettings` lives in Core ([MSettings.cpp](../../Source/Runtime/Core/Private/Settings/MSettings.cpp)).

## 5. The window, the renderer, the assets and the world

`SDL_Init` starts video and gamepads, and `SDL_CreateWindow` opens a resizable 1280 × 720 window titled `MoonMiner`. [`MRenderer::Create`](../../Source/Runtime/Engine/Private/Rendering/MRenderer.cpp) makes SDL's 2D renderer for that window, and turns on vsync when `r.VSync` says so. [`MAssetManager::Create`](../../Source/Runtime/Engine/Private/Assets/MAssetManager.cpp) builds the [asset registry](Assets.md#the-registry-massetregistry) from the `.meta` files in `Content/`; no asset is loaded yet. [`MAudio::Create`](../../Source/Runtime/Engine/Private/Audio/MAudio.cpp) opens the default [audio](Audio.md) device; without one, sounds play silently.

Then the application makes the game's [world](World.md), empty but for its [2D physics](Physics2D.md) subsystem in the `Physics` tick group, and the `MWorldRenderer` that will draw its sprites ([MWorldRenderer.cpp](../../Source/Runtime/Engine/Private/World/MWorldRenderer.cpp)). Last, it reads the [startup data](Assets.md#startup-data): for Moon Miner, `Content/GameData.toml`, which lists the ids of the sprites, the font and the input actions. `Application.GetStartupData()` returns it from now on.

## 6. ImGui, the UI layer and the developer tools

`InitializeImGui` creates the ImGui context with docking on. Then `MUIContext::Create` ([MUIContext.cpp](../../Source/Runtime/UI/Private/UI/MUIContext.cpp)) makes the [UI context](UI.md#the-context), with the style that `ui.Density` and `ui.Scale` ask for, scaled for the display. Unless the run is automated, the UI context reads the user's [panel layout](UI.md#layouts) from `Layouts/MoonMiner.toml` in the user's data folder.

In Debug and Development [builds](BuildSystem.md#build-configurations), it then makes `SDeveloperTools` ([SDeveloperTools.cpp](../../Source/Runtime/Engine/Private/DeveloperTools/UI/SDeveloperTools.cpp)). Its `Start` registers the Stats, Output Log, Insights, Console Variables and Input panels, and the `stat` console commands. The [developer overlay](EngineModule.md#the-developer-overlay) starts hidden, unless `-Layout` or `-ShowPanels` asks for it. The ImGui platform and renderer backends start last, and `Create` logs `Opened 'MoonMiner' (1280x720) ...`.

## 7. The game object

Back in `RunGameProgram`, `RegisterComponentsFunction` runs first: `RegisterGameComponents` calls `MMoonMinerGame::RegisterComponents`, which registers the ship, rock, debris, run and view components in the application's [component registry](Reflection.md#components-and-behaviours-in-tools), so a scene can hold them. Then `CreateGameFunction()` runs. It is `CreateGame()`, so it returns `MakeUnique<MMoonMinerGame>()`. The game is made only after the application exists, and is declared after it, so it is destroyed first ([shutdown](#13-shutdown)).

`MMoonMinerGame` derives from [`MGame`](EngineModule.md#mapplicationclient-and-mgame), which is an `MApplicationClient` ([MApplicationClient.h](../../Source/Runtime/Engine/Public/Application/MApplicationClient.h)): a set of callbacks that the application calls in frame order. The program hands the game to the application, and waits for the exit code: `return Application.GetValue()->Run(*Game);`.

## 8. `Run` and the game's `OnStart`

`MApplication::Run` first loads the project's [startup scene](Scenes.md#the-startup-scene) into the world with `LoadScene`, when the project file names one. Moon Miner's is `Scenes/Moon`, made in the editor: a `Camera`, a `View` whose `FMoonMinerViewComponent` points at the camera with an [entity reference](Scenes.md#entity-ids-and-references) and holds the framing, with a [curve](CoreUtilities.md#fcurve) that widens the view as the ship speeds up, both in the Outliner folder `Setup`, and the scene's [World Settings](Scenes.md#world-settings), whose background the application uses as the clear color. Then it calls `Client.OnStart(*this)` once, before the first frame. This is where a game sets itself up. `MMoonMinerGame::OnStart` does it in this order:

1. `FMoonMinerContents::Load` ([FMoonMinerContents.cpp](../../../Projects/MoonMiner/Source/MoonMiner/Private/Content/Library/FMoonMinerContents.cpp)) reads the sprite and font ids from the startup data, checks each sprite, and loads the fonts.
2. `SetUpInput` calls `Application.AddInputActions` with the id at `Input.Actions`. The asset manager loads the [`.input` file](Input.md#the-input-file), and `MInput` adds its contexts and actions. The game keeps the ids of Quit, Start, Turn, Thrust, Brake and Mine, and activates the `Game` context.
3. It adds its [scene subsystems](World.md#subsystems) to the application's world, finds its session subsystem, and finds the camera through the scene's view:

   ```cpp
   GameWorld = &Application.GetWorld();
   MMiningRun::AddSubsystems(*GameWorld);
   GameWorld->AddSubsystem<MMoonMinerLook>(ETickGroup::PostPhysics, Look);
   GameWorld->AddSubsystem<MMoonMinerSounds>(ETickGroup::PostPhysics, Sounds);
   Run = MakeUnique<MMiningRun>(*GameWorld);
   Look.Run = Run.Get();
   Records = GameWorld->GetSubsystem<MMoonMinerRecords>();
   if (Records == nullptr)
   {
       Records = &Application.GetSession().AddSubsystem<MMoonMinerRecords>(ETickGroup::PostPhysics);
   }
   GameWorld->Each<FMoonMinerViewComponent>([this](MEntity, FMoonMinerViewComponent& View)
   {
       const MEntity Camera = View.Camera.Resolve(*GameWorld);
       ...  // the camera, and the flying and title framing
   });
   ```

   Without a scene, as in the rule tests, it makes its own `Camera` entity and keeps the default framing.

4. `ResetRun` calls `MMiningRun::Reset` ([MMiningRun.cpp](../../../Projects/MoonMiner/Source/MoonMiner/Private/Run/MMiningRun.cpp)), which creates the run's [entities and components](World.md#entities-and-components): `Run`, `Ship`, one `Rock` or `Debris` entity for each piece, and `Base`. The game then gives the rocks, the debris and the base an `FSpriteComponent`, and places [prefab](Prefabs.md) instances with `Application.GetPrefabs().Instantiate`: the `Crystal` prefab under each rock, and the `Ship` prefab under the ship. The `Ship` prefab is the ship's sprite with the `Flame` prefab nested inside it, which the game finds with `FindChild("Flame")`.
5. `LoadScreens` loads the HUD, the title screen and the game-over screen, `.widget` files that the startup data names under `[UI]` ([Game UI](GameUI.md)). `SetState` shows the title screen, whose Start and Quit buttons the `Menu` context's `MenuUp`, `MenuDown` and `Start` actions choose from; `-Play` starts a run at once.
6. In Debug and Development builds, it registers its panel and adds its own [debug drawing](DebugDraw.md) category, `mining.range`, which `show` and the viewport's **Show** menu switch with the engine's.

`AddSubsystems` adds three `PrePhysics` subsystems (clock, ship, field), which steer the bodies, and three `PostPhysics` subsystems (hits, laser, oxygen), which read where the [physics](Physics2D.md) put them, in the order the rules run. The look and the sounds come after them in `PostPhysics`. They are subsystems because, for now, they run the rules over the whole run; per-entity [behaviours](World.md#behaviours-and-tick-groups) take them over later. `Reset` makes the ship a dynamic body, the rocks kinematic bodies, the debris kinematic sensors, and four walls at the world's edge. `MMoonMinerRecords` keeps the best score. It lives in the application's session, not in the world, so in the editor it is already there when Play starts a second time, and the best score carries over. Nothing has stepped yet: `OnStart` only fills the world. When something fails, `OnStart` calls `RequestExit(1)` and returns, and the loop never starts.

[Sandbox](../../../Projects/Sandbox/Source/Sandbox/Private/Game/MSandboxGame.cpp) is the short version: its `OnStart` sets the clear color, registers a panel and shows the overlay. It never touches the world, which stays empty; the application still steps and draws it every frame.

### Adding a subsystem or a behaviour

`World.AddSubsystem<T>(Group, ...)` ([MWorld.h](../../Source/Runtime/World/Public/World/MWorld.h)) makes the subsystem with the arguments after the group, and adds it to the end of the world's list with its group and its type, so `GetSubsystem` finds it. `Entity.AddBehaviour<T>(...)` does the same for a behaviour: the entity keeps it at the end of its own list, so `FindBehaviour` finds it, and the world adds it to the end of its schedule, the order behaviours run in. That is all: `OnStart` is not called here. It waits for the world's next pass ([section 11](#11-starting-subsystems-and-behaviours)).

After the game's `OnStart`, `Run` runs the `-Exec` console commands, so they can use the game's own commands and settings. Then the loop begins.

## 9. One frame

Each turn of the loop in `MApplication::Run`:

| # | Step | Code |
| --- | --- | --- |
| 1 | last frame's device states become the previous ones | `Input.BeginFrame` |
| 2 | platform events go to ImGui, then to `MInput`, unless a panel or a text field took them; closing the window requests exit | `PollEvents` |
| 3 | a minimized window sleeps 10 ms and starts the loop over | |
| 4 | the real time since the last frame, at most 0.25 seconds | `DeltaTime` |
| 5 | the [actions](Input.md#how-actions-get-their-values) are evaluated, in real time | `Input.UpdateActions` |
| 6 | game time is real time × `p.TimeScale` | `GameDeltaTime` |
| 7 | ImGui starts its frame | `BeginImGuiFrame` |
| 8 | the fixed steps | `RunFixedSteps` |
| 9 | the frame's update | `Client.OnUpdate`, `GameWorld->Update`, `DeveloperTools->Update` |
| 10 | the game is drawn | `Renderer->BeginFrame`, then the code below |
| 11 | the panels and notifications, then ImGui's draw data | `RenderImGui` |
| 12 | the frame goes to the screen; with vsync, this waits for the display | `Renderer->EndFrame` |

`RunFixedSteps` adds the game time to an accumulator, and takes whole fixed steps (1/60 second by default) while it holds enough, at most `p.MaxStepsPerFrame`. Time beyond that is dropped. Each step calls the game's `OnFixedUpdate`, then `GameWorld->FixedUpdate`; so Moon Miner sets the ship's controls, and the rules use them in the same step. What is left in the accumulator, as a fraction of one step, is `GetFixedStepAlpha()`.

`Renderer->BeginFrame` clears the window. The game is then drawn in the central area, the part that the menu bar and the docked panels leave free:

```cpp
const FRenderFrame Frame = FRenderFrames::Build(*GameWorld, GetFixedStepAlpha(), Session.GetSubsystem<MDebugDraw>());
WorldRenderer->ApplyCamera(Frame, *Renderer);
Client.OnRenderBackground(*Renderer);
WorldRenderer->DrawSprites(Frame, *Renderer);
WorldRenderer->DrawDebug(Frame, *Renderer);
Client.OnRender(*Renderer);
```

`FRenderFrames::Build` reads the world once and writes what to draw as plain data: the active [camera](World.md#drawing-sprites-and-cameras) with the highest priority, the visible sprites sorted by draw order, and the debug shapes. It blends each entity between its previous and its current world transform with `Alpha`. The world renderer then draws only from that frame, never from the world, so drawing can later run on a thread of its own ([threads](Architecture.md#threads)). Moon Miner draws its stars in `OnRenderBackground`, and its rings, its screens (filling their [bindings](GameUI.md) each frame) and the arrow to the base in `OnRender`.

The overlay's Insights panel shows these steps as [trace zones](CoreUtilities.md#profiling-ftrace): `PollEvents`, `FixedUpdate`, `World.FixedUpdate`, `Update`, `World.Update`, `Render`, `UI` and `Present`.

## 10. Inside a world step

`MWorld::FixedUpdate` ([MWorld.cpp](../../Source/Runtime/World/Private/World/MWorld.cpp)) is one fixed step of the world:

```cpp
bStepping = true;
// ... keep each transform's World as its PreviousWorld
StartNew();
RunGroup(ETickGroup::PrePhysics, true, FixedDeltaTime);
RunGroup(ETickGroup::Physics, true, FixedDeltaTime);
RunGroup(ETickGroup::PostPhysics, true, FixedDeltaTime);
UpdateWorldTransforms();
RunGroup(ETickGroup::Late, true, FixedDeltaTime);
bStepping = false;
ApplyPendingDestroys();
```

`MWorld::Update`, once per frame, runs the same stages with `OnUpdate` and the frame's game time, but does not keep the previous transforms:

| Stage | `FixedUpdate` | `Update` |
| --- | --- | --- |
| keep the previous world transforms, for blending | yes | no |
| `StartNew`: `OnStart` for the new subsystems, then the new behaviours | yes | yes |
| `PrePhysics` subsystems, then behaviours | `OnFixedUpdate` | `OnUpdate` |
| `Physics`: the [2D physics](Physics2D.md#one-step) moves the bodies | `OnFixedUpdate` | nothing |
| `PostPhysics` subsystems, then behaviours | `OnFixedUpdate` | `OnUpdate` |
| `UpdateWorldTransforms`: each `World` from its `Local` and its parents | yes | yes |
| `Late` subsystems, then behaviours | `OnFixedUpdate` | `OnUpdate` |
| `ApplyPendingDestroys`: the entities destroyed during the step, then the behaviours removed in it let go | yes | yes |

In each group, `RunGroup` runs the session's subsystems first, then the world's own, then the behaviours on entities, each list in the order it was added. A behaviour runs only while it is on and its entity is active. While `bStepping` is true, `Destroy` only queues the entity, so nothing sees one vanish in the middle of a loop ([one step](World.md#one-step)). In Moon Miner, a fixed step runs the clock, the ship's controls and the field's rules, then the physics, then the session's records, the hits, the laser, oxygen and time, the look and the sounds. It has nothing in `Late`.

## 11. Starting subsystems and behaviours

`MWorld::StartNew` is the only place that calls `OnStart`, and a behaviour's `OnSetup`, `OnEnable` and `OnDisable`. Subsystems come first:

```cpp
// Subsystems first: the session's, then the world's. One added by an OnStart starts in this same pass
for (TArray<FSubsystemEntry>* const List : Lists)
{
    for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
    {
        if (!(*List)[Index].bStarted)
        {
            (*List)[Index].bStarted = true;
            (*List)[Index].Subsystem->OnStart(*this);
        }
    }
}

// Then the behaviours, in three rounds, repeated while the calls add more
for (int32 Seen = -1; Seen != Scheduled.Num();)
{
    Seen = Scheduled.Num();
    // 1. OnSetup on each new behaviour of an active entity
    // 2. OnEnable or OnDisable on each one whose switch, or its entity's, changed
    // 3. OnStart on each one that runs and has not started
}
```

- It walks each list in the order things were added, and skips what has started.
- It marks each one started before the call, so `OnStart` runs exactly once. A session subsystem starts with the first world that steps, and does not start again in the next one.
- The loops read `Num()` on each turn, and the behaviours' rounds repeat while they grow, so what an `OnSetup` or `OnStart` adds starts in the same pass.
- Nothing has stepped yet in this pass when `OnStart` runs.
- A behaviour that is off, or on an inactive entity, waits: it starts in the first pass after it is on and its entity is active.
- `Scheduled` holds pointers only: each entity owns its behaviours, and the world keeps their order ([who runs what](World.md#who-runs-what)).

`FixedUpdate` and `Update` both begin with `StartNew`, so something starts in the first pass of either kind after it was added. For a subsystem added in the game's `OnStart`, that is usually the first frame's `World.Update`: the clock starts just before the loop, so the first frame holds less time than one fixed step, and `RunFixedSteps` takes none. Moon Miner's subsystems do not override `OnStart`, so nothing visible happens there.

The world's own tests check the order inside a fixed step ([WorldTests.cpp](../../Source/Runtime/World/Tests/WorldTests.cpp)). With behaviours added as `late`, `pre`, `post` and `pre2`, the first `FixedUpdate` logs each start in that order, then `pre`, `pre2`, `post`, `late`.

## 12. The first step

The first fixed step comes on a later frame, once a whole step of time has gathered. `RunGroup(ETickGroup::PrePhysics, true, ...)` then calls `MMiningClock::OnFixedUpdate` ([MMiningRun.cpp](../../../Projects/MoonMiner/Source/MoonMiner/Private/Run/MMiningRun.cpp)), the first rule of the run, and the trip ends there. From then on, every subsystem and behaviour takes part in every pass: `OnFixedUpdate` in each fixed step and `OnUpdate` once per frame.

## 13. Shutdown

The loop ends after the frame in which something called `RequestExit`: the game (the Quit action in Moon Miner), the window closing, or `-ExitAfterFrames`. Then, in order:

1. `Client.OnShutdown`, while the world and everything else still exist. Moon Miner unregisters its panel, its console command and its setting.
2. `Run` returns the exit code, and the locals of `RunGameProgram` go in reverse order: the game first, then the application.
3. `~MApplication` ([MApplication.cpp](../../Source/Runtime/Engine/Private/Application/MApplication.cpp)) releases the world (its behaviours, each with its `OnDisable` and `OnDestroy`, then its subsystems, then the entities), the world renderer, the developer tools, the UI context (which saves the panel layout), ImGui, the assets, the renderer, the window and the gamepad, and calls `SDL_Quit`.
4. `main()` returns the exit code.

Because the game object goes before the world, a behaviour's `OnDestroy` and a subsystem's destructor must not use the game object. The session and its subsystems go after the world.
