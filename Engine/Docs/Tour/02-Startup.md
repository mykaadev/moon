# Startup

<!-- route {"id": "boot", "family": "start"} -->

*From main() to the first frame.*

A game opens its window, finds its assets, loads its first scene, and then runs frames until it stops.

## main() of the game

<!-- stop {"id": "main-game", "file": "Engine/Source/Programs/MoonBuild/Programs.cs", "from": "static Unit AddGame(", "to": 6, "mark": ["GetCreateFunction(", "RunGameProgram("], "checked": "cd728e9fc85b"} -->

The build writes the main() function of a game. Its one call names the function that makes the project's game, so the engine can run it and does not need to know its class.

[`Engine/Source/Programs/MoonBuild/Programs.cs`](../../Source/Programs/MoonBuild/Programs.cs)

## RunGameProgram

<!-- stop {"id": "run-game", "file": "Engine/Source/Programs/Game/Private/Game/GameProgram.cpp", "from": "int RunGameProgram(", "to": null, "mark": ["MakeProjectApplicationDesc", "MApplication::Create", "CreateGameFunction();", "Run(*Game)"], "checked": "84f8aa70a99e"} -->

A game starts in four steps: read the project, create the application, create the game, and run it.

[`Engine/Source/Programs/Game/Private/Game/GameProgram.cpp`](../../Source/Programs/Game/Private/Game/GameProgram.cpp)

## The description of a run

<!-- stop {"id": "desc", "file": "Engine/Source/Programs/Game/Private/Game/GameProgram.cpp", "from": "TResult<FApplicationDesc> MakeProjectApplicationDesc", "to": null, "mark": ["LProjectsLibrary::LoadDescriptor", "ContentDirectory =", "StartupScene =", "LApplicationCommandLineLibrary::Apply"], "checked": "8a446024a5c8"} -->

A shared game has its content in packed files, so this function mounts them first. Then it turns the project file into settings: the title, the content folder, the first scene, the file with the keys, and the folder for saved games. In a released game, the options of the player are in a file beside them. The command line comes last, so it can change some of them, such as the first scene and the size of the window.

[`Engine/Source/Programs/Game/Private/Game/GameProgram.cpp`](../../Source/Programs/Game/Private/Game/GameProgram.cpp)

## MApplication::Create

<!-- stop {"id": "create", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "TResult<TUniquePtr<MApplication>> MApplication::Create(", "to": null, "mark": ["StartModules", "StartPlatform", "StartProject", "StartUI"], "checked": "258048096a16"} -->

The editor shows a splash first, which stays until its window has a picture. Then the modules register what they add, and startup has three parts, always in this order: the platform, the project, and the interface. If one part fails, startup stops and returns the error.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## StartModules

<!-- stop {"id": "modules-start", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "void MApplication::StartModules()", "to": null, "mark": ["CreateLinked", "RegisterAll("], "checked": "084678c24fae"} -->

The application makes the modules and calls each of them once, to register what they add, such as their types, subsystems, settings and debug categories. Then the registries freeze. This comes first, before the window and the assets, so everything later finds the full lists.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## StartPlatform

<!-- stop {"id": "platform", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "TResult<void> MApplication::StartPlatform()", "to": null, "mark": ["MWindow::Create", "MRenderer::Create", "MUIContext::Create", "MJobSystem>"], "checked": "028efd0de68f"} -->

The engine opens the window, in a game with the mode and the size of the window settings, starts the Vulkan renderer and the interface, and starts the worker threads. The renderer takes its settings, such as r.VSync, and follows their changes. It also takes the post processes and the [detail rules](../Technical/DetailRules.md) that the modules registered.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## StartProject

<!-- stop {"id": "project", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "TResult<void> MApplication::StartProject()", "to": null, "mark": ["MAssetRegistry::Create", "WatchFiles", "StartSession();", "ResetWorld();"], "checked": "afd8726db9c6"} -->

The engine finds the assets of the project and of its modules, and starts the session. StartSession seeds the session with the application's own objects, such as the jobs and the assets. Then the session makes its registered subsystems, such as the audio, and initializes them, and they find those objects through the session. The world comes after them because it uses the registered types and the session.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## StartUI

<!-- stop {"id": "ui", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "TResult<void> MApplication::StartUI()", "to": null, "mark": ["ListenTo(*Window", "LoadLayouts", "WDeveloperToolsWidget::Create"], "checked": "f84884036303"} -->

The engine lets the input hear the window, after the interface, and loads the saved layouts. The panels of the developer tools, such as Stats, Output Log and Insights, are already there: session subsystems added them when the session started. WDeveloperToolsWidget brings the command bar, which opens in a game with the key below Escape. Shipping builds do not contain the developer tools.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## MApplication::Run

<!-- stop {"id": "run", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "int32 MApplication::Run(", "to": null, "mark": ["StartRun(Client)", "while", "RunFrame(Client)"], "checked": "90901ac8c7b8"} -->

This is the life of the program: start, run frames until something asks to exit, and shut down. The client is the game or the editor.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## StartRun

<!-- stop {"id": "start-run", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "void MApplication::StartRun(", "to": null, "mark": ["AddProjectInputActions", "LoadScene(Desc.StartupScene)", "Client.OnStart(*this)"], "checked": "23995c1557fc"} -->

The application adds the input actions of the project, loads the first scene, and then calls OnStart. When a game starts, its keys and its scene are already there.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## LoadScene

<!-- stop {"id": "load-scene", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp", "from": "TResult<int32> MApplication::LoadScene(", "to": null, "mark": ["FindFile", "GetEntitiesDirectory", "LSceneLibrary::Load"], "checked": "b51a07ac693d"} -->

A scene has an id, not a fixed path. The asset registry finds the scene for the id, and the engine loads its entity files into the world.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplication.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplication.cpp)

## The game starts

<!-- stop {"id": "game-start", "file": "Engine/Source/Programs/ReadyGame/Private/ReadyGame/ReadyGame.cpp", "from": "void MReadyGame::OnStart(", "to": null, "mark": ["::OnStart(", "StartPlayer("], "checked": "8ab4029ee82b"} -->

This is the game class of a project that writes none. It has the same functions in the game and in the editor. When you select Play from Here in the editor, it moves the player to that place. A project with its own class names it with IMPLEMENT_GAME.

[`Engine/Source/Programs/ReadyGame/Private/ReadyGame/ReadyGame.cpp`](../../Source/Programs/ReadyGame/Private/ReadyGame/ReadyGame.cpp)

## RunFrame

<!-- stop {"id": "frame", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "void MApplication::RunFrame(", "to": null, "mark": ["PumpEvents(", "RunPhase(EFramePhase::BeginFrame", "RunFixedSteps(Client", "UpdateFrame(Client", "RenderFrame(Client", "Renderer->EndFrame"], "checked": "49c4b446c3f9"} -->

One frame reads the input, runs the fixed steps, updates the game, and draws the picture. Session subsystems with a frame phase run at three points of it, with real time. The input updates its actions in the first. If there is a frame limit, the frame first waits for its turn. While the program is away, such as a minimized window, the engine draws nothing and waits for the system. It tells the game, the world and the session when that begins and ends, so the game can save and the sounds hold. A new size or mode from the window settings comes between two frames. At the end of the first frame the window shows. If there is a splash, it closes one frame later. When the graphics driver stops, no more frames can come, so the program ends in the usual way.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)
