# Play in the editor

<!-- route {"id": "play", "family": "editor"} -->

*What happens between Play and Stop.*

Play copies the scene into a second world and runs the game there. Stop throws that world away.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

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

The button runs a command by name. The shortcut, the command palette and scripts run the same command.

[`Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp`](../../Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp)

## MCommands::Run

<!-- stop {"id": "run-command", "file": "Engine/Source/Engine/Core/Private/Commands/MCommands.cpp", "from": "TResult<FCommandResult> MCommands::Run(FStringView Id, const", "to": null, "mark": ["Find(Id)", "CanRun()", "History->Begin", "Function(Arguments)"], "checked": "62346c2532ef"} -->

Every action in the editor goes through here. It checks the inputs and whether the command may run now, then runs it. Undoable commands run between Begin and End of the undo history, as one undo step.

[`Engine/Source/Engine/Core/Private/Commands/MCommands.cpp`](../../Source/Engine/Core/Private/Commands/MCommands.cpp)

## The play.start command

<!-- stop {"id": "play-command", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": ".Id = \"play.start\"", "to": 21, "mark": [".Id =", ".Shortcut", "Play(bSimulate"], "checked": "605ce82b29e8"} -->

A command is data: an id, a title, a shortcut, its inputs, and the function to run.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## MEditor::Play

<!-- stop {"id": "play", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::Play(", "to": null, "mark": ["CopyIntoPlayWorld", "Game = CreateGame();", "Game->OnStart"], "checked": "c1442d8bdccc"} -->

Copies the scene into a second world, makes the game, and starts it. The function that makes the game is the one main() passed in.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## Copying the world

<!-- stop {"id": "copy-world", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::CopyIntoPlayWorld(", "to": null, "mark": ["ResetWorld()", "WriteObject", "ReadObjects"], "checked": "a65b5ab354fd"} -->

Every entity is written out as text, as if saving, and read into an empty world, as if loading. The edit world is never touched, so stopping always restores the scene.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## [The game starts](02-Startup.md#the-game-starts)

<!-- stop {"id": "game-start"} -->

## Stepping the game

<!-- stop {"id": "ed-fixed", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::OnFixedUpdate(", "to": null, "mark": ["IsWorldSteppingNow()", "Game->OnFixedUpdate"], "checked": "98188a9b9e69"} -->

The application steps the editor, and the editor steps the game. Pausing stops the world's steps, and stepping once allows a single one.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## [The viewport](07-TheEditor.md#the-viewport)

<!-- stop {"id": "ed-view"} -->

## Drawing the game in the viewport

<!-- stop {"id": "render-game", "file": "Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp", "from": "void SViewportPanel::RenderGame(", "to": null, "mark": ["FGameDrawing::Draw"], "checked": "ca7ebe7332ff"} -->

The viewport uses the same FGameDrawing::Draw as a standalone game, so the game looks the same in both.

[`Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp`](../../Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp)

## MEditor::Stop

<!-- stop {"id": "stop", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::Stop()", "to": null, "mark": ["Game->OnShutdown", "ResetWorld();", "Game.Reset();"], "checked": "7cc86baf7a2c"} -->

Ends the game, removes its world, then destroys the game object. The game outlives its world because behaviors may still use it as they shut down.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)
