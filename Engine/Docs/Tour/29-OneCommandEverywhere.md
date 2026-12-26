# One command everywhere

<!-- route {"id": "command", "family": "editor"} -->

*From one registration to a menu, a key, a script and a terminal.*

A command is a name, some words about it and a function. Menus, shortcuts, the console, editor scripts and the terminal all find it in the same list and run it through the same function. So a thing that the editor can do is written once, and works the same from all of them.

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

## [Module commands](03-Modules.md#module-commands)

<!-- stop {"id": "mod-commands"} -->

## One registration

<!-- stop {"id": "command-one", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Commands/Objects/MWorldCommandRunnerGroups.cpp", "from": "void MWorldCommandRunner::RegisterGroupCommands(", "to": null, "mark": ["Group(\"entity.group\", \"Group\")", "Group.Shortcut", "Group.Inputs", "LAuthoringCommandsLibrary::RegisterEdit"], "checked": "2674337f14e4"} -->

Group and Ungroup are described in one place: an id, a title, a category, a description, the keys and the inputs. The function that does the work is the last argument. The search, the console, the shortcuts and the terminal have no line of their own for Group, and a menu names only its id.

RegisterEdit marks both commands as undoable, and lets them run only while the scene can change. The commands that edit the scene share it, so none of them has to repeat these two rules.

[`Engine/Source/Editor/Authoring/Private/Authoring/Commands/Objects/MWorldCommandRunnerGroups.cpp`](../../Source/Editor/Authoring/Private/Authoring/Commands/Objects/MWorldCommandRunnerGroups.cpp)

## Every command is typed too

<!-- stop {"id": "command-console", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp", "from": "void MEditor::RegisterConsoleCommands()", "to": "        ConsoleCommands.Add(Id);", "mark": ["Commands->GetCommands()", "MCommandRegistry::GetUsage(Command)", "RunFromConsole("], "checked": "9b6e952e667d"} -->

Once all commands are there, the editor goes through the list and gives each one a line in the console, under its id. The usage text comes from the inputs of the command, so it is never out of date.

The console command keeps only the id, not the function. It asks the list again when it runs.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [MEditor::OnUpdate](07-TheEditor.md#meditoronupdate)

<!-- stop {"id": "ed-update"} -->

## [Shortcuts](14-Saving.md#shortcuts)

<!-- stop {"id": "shortcuts"} -->

## From a key to a command

<!-- stop {"id": "command-key", "file": "Engine/Source/Engine/UI/Private/UI/Libraries/LUILibraryInput.cpp", "from": "const FCommandDesc* LUILibrary::FindPressedCommand(", "to": null, "mark": ["IsShortcutPressed(", "IsShortcutHeld(", "Commands.CanRun("], "checked": "8b3b89aff398"} -->

There is no table of keys. The keys are a value of the command, and this function looks for a command whose keys were just pressed. It skips a command that cannot run now, so two commands can share keys if only one of them can run at a time.

It also skips keys that a panel holds for itself. This is how `Del` can remove a face in Blockout mode instead of the whole entity. Each shortcut is also a setting, such as `keys.entity.group`, so a person can change it.

[`Engine/Source/Engine/UI/Private/UI/Libraries/LUILibraryInput.cpp`](../../Source/Engine/UI/Private/UI/Libraries/LUILibraryInput.cpp)

## From a menu to a command

<!-- stop {"id": "command-menu", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Menus/Libraries/LMenusLibrary.cpp", "from": "FMenuItem LMenusLibrary::Command(", "to": null, "mark": ["FindCommand(Id)", "Desc->Title", "Desc->Shortcut", "Desc->CanRun()"], "checked": "1e3ca7f0e36b"} -->

A menu gives only the id. The title, the keys and the tooltip come from the command, and an entry is gray when the command cannot run now. If the keys change in the settings, the menu shows the new ones.

An id that no command has gives a gray entry that says so. The menu still opens if a module with some of its commands is missing.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Menus/Libraries/LMenusLibrary.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Menus/Libraries/LMenusLibrary.cpp)

## [MCommandRegistry::Run](12-PlayInTheEditor.md#mcommandsrun)

<!-- stop {"id": "run-command"} -->

## A line of text

<!-- stop {"id": "command-text", "file": "Engine/Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp", "from": "TResult<FCommandArguments> FCommandArguments::Parse(", "to": null, "mark": ["Word.StartsWith(\"--\")", "FString(\"true\")", "FindPositionalInput(Command)", "Value.Append(Word)"], "checked": "679899ef6cec"} -->

All text goes through this one parser. A word with `--` names an input. Without `=` the input is a switch, and its value is `true`. The first words without a name go to the main input. This is the first one that the command requires. If it requires none, it is the first of all, unless that one is a switch.

A word that comes after a value belongs to that value. So `--name=Big Rock` needs no quotes. All spaces between two words become one.

[`Engine/Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp`](../../Source/Engine/Core/Private/Core/Commands/Registries/MCommandRegistry.cpp)

## A file of lines

<!-- stop {"id": "command-script", "file": "Engine/Source/Programs/Editor/Private/Editor/Scripts/Libraries/LEditorScriptsLibrary.cpp", "from": "    // Each line runs on a scene that is all there", "to": "    Data.bInLine = false;", "mark": ["IsLoading()", "HasWaited(Data, MaxLoadSeconds)", "Console.Execute(Line);"], "checked": "02a207159a04"} -->

An editor script is a text file, and each line is what you could type in the console. The editor runs at most one line in each frame, so the panels take in what a line did before the next one runs.

A line waits while the scene still loads, so a picture never shows half a scene. Only a script that holds a mouse button does not wait. If the scene loads for more than a minute, the line fails instead of waiting for ever.

[`Engine/Source/Programs/Editor/Private/Editor/Scripts/Libraries/LEditorScriptsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/Scripts/Libraries/LEditorScriptsLibrary.cpp)

## The same list in a terminal

<!-- stop {"id": "command-terminal", "file": "Engine/Source/Programs/CLI/Private/CLI/Session/Objects/MCliSession.cpp", "from": "bool MCliSession::Run(", "to": null, "mark": ["Trimmed.StartsWith(\"#\")", "Commands.RunLine(Trimmed, EChangeSource::Tool)", "Result->Message"], "checked": "ba719a82983e"} -->

Each project also builds a command-line program. It opens no window, but it registers the same modules and the same scene commands, then runs its lines here. The answer is text, or one JSON object for each line.

Commands of panels, of play and of scripts are missing, because their editor is not there. The program saves only when you ask it to.

[`Engine/Source/Programs/CLI/Private/CLI/Session/Objects/MCliSession.cpp`](../../Source/Programs/CLI/Private/CLI/Session/Objects/MCliSession.cpp)

## Your own command

<!-- stop {"id": "command-own", "file": "Engine/Source/Engine/Core/Tests/CommandsTests.cpp", "from": "class MTestCommandModule final", "to": null, "mark": ["Ping.Id", "Ping.Run", "GetRegistry<MCommandRegistry>().Register(Ping)"], "checked": "457f7ea676dd"} -->

This module from the tests of the engine adds a whole command. Do the same in the Register of the module of your game. The command is then in the search of the top bar, in the console, in scripts and in the terminal, with no other line of code.

Set Shortcut to give it keys. Add a name such as `MainMenu.Entity` or `Outliner.Context` to Menus to show it in that menu. [Editor](../Technical/Editor.md#add-a-command) shows each step.

[`Engine/Source/Engine/Core/Tests/CommandsTests.cpp`](../../Source/Engine/Core/Tests/CommandsTests.cpp)

## Your own inputs

<!-- stop {"id": "command-own-inputs", "file": "Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp", "from": "    FCommandDesc Delete(\"spline.deletePoint\"", "to": "    RegisterCommand(MoveTemp(Delete));", "mark": ["FCommandInput::MakeRequired", "FCommandInput::MakeOptional", "Delete.bUndoable = true;", "return MakeError("], "checked": "9e98f58b172d"} -->

A command that takes values lists them as inputs. MCommandRegistry::Run refuses a line that lacks a required input or names an unknown one, so your function only checks what the values mean. Return an error with a full sentence: the person who typed the line reads it.

With bUndoable, the run is inside an undo step. The function must still say what it is about to change, as LSplineEditsLibrary does here. A tool of the editor registers its commands with RegisterCommand, which also removes them with the tool.

[`Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp`](../../Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp)
