# Play in the editor

<!-- route {"id": "play", "family": "editor"} -->

*From the Play button to the Stop button.*

Play copies the scene into a second world and runs the game there. Stop removes that world, so your scene stays the same.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [StartRun](02-Startup.md#startrun)

<!-- stop {"id": "start-run"} -->

## [MEditor::OnStart](03-Modules.md#meditoronstart)

<!-- stop {"id": "ed-start"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [MEditor::OnUpdate](07-TheEditor.md#meditoronupdate)

<!-- stop {"id": "ed-update"} -->

## The Play button

<!-- stop {"id": "press-play", "file": "Engine/Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp", "from": "void MMainWindowTool::PressPlay(", "to": null, "mark": ["play.start"], "checked": "6cd0884da070"} -->

The button only runs a command. The keyboard shortcut and the command bar run the same command.

[`Engine/Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp`](../../Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp)

## MCommandRegistry::Run

<!-- stop {"id": "run-command", "file": "Engine/Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp", "from": "TResult<FCommandResult> MCommandRegistry::Run(FStringView Id, const", "to": null, "mark": ["FindCommand(Id)", "CanRun()", "Changed->Begin", "Function(Arguments)"], "checked": "5ae65c46907a"} -->

All editor commands run through this function. It checks the inputs, checks that the command can run now, and records an undo step if the command needs one.

[`Engine/Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp`](../../Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp)

## The play.start command

<!-- stop {"id": "play-command", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlayCommands.cpp", "from": "FCommandDesc PlayCommand(\"play.start\"", "to": 18, "mark": ["\"play.start\"", ".Shortcut", "RunPlay("], "checked": "ca627674370d"} -->

A command is a block of data: an id, a title, a shortcut, its inputs, and the function to run.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlayCommands.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorPlayCommands.cpp)

## MEditorPlay::Start

<!-- stop {"id": "play", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp", "from": "void MEditorPlay::Start(", "to": null, "mark": ["CopyIntoPlayWorld", "Game = Editor.MakeGame();", "Game->OnStart"], "checked": "bfb2d9c94fda"} -->

The editor first keeps a copy of your unsaved work, because a game that crashes takes the editor with it. Then it copies the scene into the play world, makes the game, and starts it.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp)

## Copying the world

<!-- stop {"id": "copy-world", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp", "from": "void MEditorPlay::CopyIntoPlayWorld(", "to": null, "mark": ["ResetWorld()", "WriteObject", "ReadObjects"], "checked": "24f4770b011d"} -->

The editor adds the input actions of the project. Then it writes each entity as text and reads it into the play world, the same as a save and a load. The scene that you edit does not change. At the end, the viewport gets the focus, so the keys go to the game.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp)

## [The game starts](02-Startup.md#the-game-starts)

<!-- stop {"id": "game-start"} -->

## Stepping the game

<!-- stop {"id": "ed-fixed", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp", "from": "void MEditor::OnFixedUpdate(", "to": null, "mark": ["IsWorldSteppingNow()", "Game->OnFixedUpdate"], "checked": "b59384a2a625"} -->

The application steps the editor, and the editor steps the game. When you pause, the world does not step, and the game does not either.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp)

## [The viewport](07-TheEditor.md#the-viewport)

<!-- stop {"id": "ed-view"} -->

## Drawing the game in the viewport

<!-- stop {"id": "render-game", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp", "from": "void MViewportTool::RenderGame(", "to": null, "mark": ["LGameDrawingLibrary::Draw"], "checked": "aa99f2f39d73"} -->

The viewport draws the game with the same function as the game program. What you see in the editor is thus what the player sees.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp)

## MEditorPlay::Stop

<!-- stop {"id": "stop", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp", "from": "void MEditorPlay::Stop()", "to": null, "mark": ["Game->OnShutdown", "DropPlayWorld();", "Game.Reset();"], "checked": "9df84c2078ba"} -->

The editor shuts down the game, removes its world and its input actions, gives back a freed mouse, and then deletes the game. The game goes last because behaviors in its world can still use it. A prefab that you simulate has no game, so only its world and its actions go.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorPlay.cpp)

## Your own game class

<!-- stop {"id": "play-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp", "from": "void MPlaygroundGame::OnUpdate(", "to": null, "mark": ["WasActionPressed(QuitAction)", "QuitGame()", "Restart(Application)"], "checked": "250658a154fa"} -->

A game class is for what the whole program does. The class of the Playground game asks in each frame if the player quits, or starts again after the finish. In the editor, QuitGame stops Play. When the game runs alone, the program ends.

To add one, write a class that derives from MGame, and override what you need, such as OnStart, OnUpdate and OnDrawUI. Put `IMPLEMENT_GAME(MMyGame)` in one `.cpp` file of the game module, at the start of a line. Without it, the ready-made game of the engine runs. The world that your class gets is a copy during Play, so it can change everything in it. [Architecture](../Technical/Architecture.md#where-your-code-goes) tells what belongs in this class.

[`Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp)
