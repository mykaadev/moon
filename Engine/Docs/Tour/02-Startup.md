# Startup

<!-- route {"id": "boot", "family": "start"} -->

*Everything up to the first frame.*

How a game starts: the window, the project, the interface, then the first scene.

## main() of the game

<!-- stop {"id": "main-game", "file": "Engine/CMake/Templates/GameMain.cpp.in", "from": "int main", "to": 4, "mark": ["RunGameProgram"], "checked": "d25966ad8093"} -->

The game's main() comes from a template too. It passes CreateGame, the function each project provides to make its game, so the engine can run a game without knowing its class.

[`Engine/CMake/Templates/GameMain.cpp.in`](../../CMake/Templates/GameMain.cpp.in)

## RunGameProgram

<!-- stop {"id": "run-game", "file": "Engine/Source/Programs/Game/Private/GameProgram.cpp", "from": "int RunGameProgram(", "to": null, "mark": ["MakeProjectApplicationDesc", "MApplication::Create", "CreateGameFunction();", "Run(*Game)"], "checked": "7646d323e1e7"} -->

Reads the project into a description, creates the application, creates the game, and runs it.

[`Engine/Source/Programs/Game/Private/GameProgram.cpp`](../../Source/Programs/Game/Private/GameProgram.cpp)

## The description of a run

<!-- stop {"id": "desc", "file": "Engine/Source/Programs/Game/Private/GameProgram.cpp", "from": "TResult<FApplicationDesc> MakeProjectApplicationDesc", "to": null, "mark": ["FProjects::LoadDescriptor", "ContentDirectory =", "StartupScene =", "FApplicationCommandLine::Apply"], "checked": "ccfe37c7bfd4"} -->

Turns the project file into plain settings: where the content is, which scene opens first and where saves go. Command-line arguments are applied last, so they win.

[`Engine/Source/Programs/Game/Private/GameProgram.cpp`](../../Source/Programs/Game/Private/GameProgram.cpp)

## MApplication::Create

<!-- stop {"id": "create", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "TResult<TUniquePtr<MApplication>> MApplication::Create(", "to": null, "mark": ["StartPlatform", "StartProject", "StartUI"], "checked": "a5bc935a5285"} -->

Startup runs in three parts, in a fixed order: the platform, the project, then the interface. If one fails, startup stops there and returns its error, which is what ENGINE_RETURN_IF_ERROR does.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## StartPlatform

<!-- stop {"id": "platform", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "TResult<void> MApplication::StartPlatform()", "to": null, "mark": ["MWindow::Create", "MRenderer::Create", "MJobSystem>"], "checked": "cb19c9fc28f1"} -->

Opens the window, starts Vulkan on it, and starts the worker threads. Nothing above these classes knows about Vulkan or the operating system's windows.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## StartProject

<!-- stop {"id": "project", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "TResult<void> MApplication::StartProject()", "to": null, "mark": ["MAssetRegistry::Create", "WatchFiles", "StartModules();", "ResetWorld();"], "checked": "6b117bd89e02"} -->

Starts everything that belongs to the project. Assets are listed first, then modules register their types, and the world is made last, since it has to know every type it may hold.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## StartModules

<!-- stop {"id": "modules-start", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::StartModules()", "to": null, "mark": ["CreateLinked", "RegisterAll(", "RegisterAllTypes", "StartupAll"], "checked": "15beda9bc16f"} -->

Gets the list of modules. Each one registers what it adds into the shared registries, which then freeze; then each registers its types, and then each starts. FModuleContext carries the services a module may use at startup, such as assets, audio and jobs.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## StartUI

<!-- stop {"id": "ui", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "TResult<void> MApplication::StartUI()", "to": null, "mark": ["MUIContext::Create", "MUIPanelRegistry", "Input->ListenTo", "SDeveloperTools::Create"], "checked": "5e3fd7965bb2"} -->

Starts the interface: fonts, style, saved layouts and the developer panels. The interface and then the input listen to the window's events. The panel registry comes from the registries, where the UI module made it. Shipping builds leave the developer panels out.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## MApplication::Run

<!-- stop {"id": "run", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "int32 MApplication::Run(", "to": null, "mark": ["StartRun(Client)", "while", "RunFrame(Client)"], "checked": "8e6a28e31ddc"} -->

The life of the program: start, run frames until something asks to exit, shut down. The client is either the game or the editor.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## StartRun

<!-- stop {"id": "start-run", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::StartRun(", "to": null, "mark": ["bLoadStartupScene", "Client.OnStart(*this)"], "checked": "5369dc648f3c"} -->

Loads the first scene, then calls the client's OnStart. A game therefore finds its scene already in the world.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## LoadScene

<!-- stop {"id": "load-scene", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "TResult<int32> MApplication::LoadScene(", "to": null, "mark": ["FindSourcePath", "FScene::Load"], "checked": "47e264128860"} -->

Finds the file of a scene's id and loads it into the world.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## The game starts

<!-- stop {"id": "game-start", "file": "Engine/Templates/Blank/Source/__ProjectName__/Private/Game/M__ProjectName__Game.cpp", "from": "void M{{ProjectName}}Game::OnStart(", "to": "IMPLEMENT_GAME", "mark": ["::OnStart(", "IMPLEMENT_GAME"], "checked": "e6ad8d704f3d"} -->

The game class that a new project begins with. It cannot tell whether it runs on its own or inside the editor.

[`Engine/Templates/Blank/Source/__ProjectName__/Private/Game/M__ProjectName__Game.cpp`](../../Templates/Blank/Source/__ProjectName__/Private/Game/M__ProjectName__Game.cpp)

## RunFrame

<!-- stop {"id": "frame", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::RunFrame(", "to": null, "mark": ["PumpEvents(", "UpdateActions(", "RunFixedSteps(Client", "UpdateFrame(Client", "RenderFrame(Client", "Renderer->EndFrame"], "checked": "6e5f28ef5b00"} -->

One frame: read the input, turn it into actions, run the fixed steps, update, draw, and show the picture. The remaining branches handle benchmarks and a minimized window.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)
