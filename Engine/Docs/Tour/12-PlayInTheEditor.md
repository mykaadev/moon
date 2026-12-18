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

<!-- stop {"id": "press-play", "file": "Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp", "from": "void FMainWindow::PressPlay(", "to": null, "mark": ["play.start"], "checked": "31ca6ecc550d"} -->

The button only runs a command. The keyboard shortcut and the command palette run the same command.

[`Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp`](../../Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp)

## MCommands::Run

<!-- stop {"id": "run-command", "file": "Engine/Source/Engine/Core/Private/Commands/MCommands.cpp", "from": "TResult<FCommandResult> MCommands::Run(FStringView Id, const", "to": null, "mark": ["FindCommand(Id)", "CanRun()", "History->Begin", "Function(Arguments)"], "checked": "bc1323a5c662"} -->

All editor commands run through this function. It checks the inputs, checks that the command can run now, and records an undo step if the command needs one.

[`Engine/Source/Engine/Core/Private/Commands/MCommands.cpp`](../../Source/Engine/Core/Private/Commands/MCommands.cpp)

## The play.start command

<!-- stop {"id": "play-command", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "FCommandDesc PlayCommand(\"play.start\"", "to": 18, "mark": ["\"play.start\"", ".Shortcut", "RunPlay("], "checked": "4b9438c1e84e"} -->

A command is a block of data: an id, a title, a shortcut, its inputs, and the function to run.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## MEditor::Play

<!-- stop {"id": "play", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::Play(", "to": null, "mark": ["CopyIntoPlayWorld", "Game = CreateGame();", "Game->OnStart"], "checked": "a4bd7b5330c0"} -->

The editor first keeps a copy of your unsaved work, because a game that crashes takes the editor with it. Then it copies the scene into the play world, makes the game, and starts it.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## Copying the world

<!-- stop {"id": "copy-world", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::CopyIntoPlayWorld(", "to": null, "mark": ["ResetWorld()", "WriteObject", "ReadObjects"], "checked": "c4dea454c7d8"} -->

The editor adds the input actions of the project. Then it writes each entity as text and reads it into the play world, the same as a save and a load. The scene that you edit does not change. At the end, the viewport gets the focus, so the keys go to the game.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## [The game starts](02-Startup.md#the-game-starts)

<!-- stop {"id": "game-start"} -->

## Stepping the game

<!-- stop {"id": "ed-fixed", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::OnFixedUpdate(", "to": null, "mark": ["IsWorldSteppingNow()", "Game->OnFixedUpdate"], "checked": "98188a9b9e69"} -->

The application steps the editor, and the editor steps the game. When you pause, the world does not step, and the game does not either.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## [The viewport](07-TheEditor.md#the-viewport)

<!-- stop {"id": "ed-view"} -->

## Drawing the game in the viewport

<!-- stop {"id": "render-game", "file": "Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp", "from": "void SViewportPanel::RenderGame(", "to": null, "mark": ["FGameDrawing::Draw"], "checked": "2900b4d273fa"} -->

The viewport draws the game with the same function as the game program. What you see in the editor is thus what the player sees.

[`Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp`](../../Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp)

## MEditor::Stop

<!-- stop {"id": "stop", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::Stop()", "to": null, "mark": ["Game->OnShutdown", "ResetWorld();", "Game.Reset();"], "checked": "29a207dbfa28"} -->

The editor shuts down the game, removes its world and its input actions, gives back a freed mouse, and then deletes the game. The game goes last because behaviors in its world can still use it.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)
