# Undo

<!-- route {"id": "undo", "family": "editor"} -->

*From an edit to Ctrl Z.*

Undo keeps each changed entity as it was before and after the edit.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [MEditor::OnUpdate](07-TheEditor.md#meditoronupdate)

<!-- stop {"id": "ed-update"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## Drawing the properties

<!-- stop {"id": "details-draw", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp", "from": "void SDetailsPanel::DrawComponents(", "to": 18, "mark": ["SPropertyGrid::Draw", "OnBeforeEdit", "AfterEdit"], "checked": "2d65fcdfcfc8"} -->

Draws a property grid for each component. OnBeforeEdit is called just before a value changes.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp)

## Before a value changes

<!-- stop {"id": "edit-hook", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "from": "Block.OnBeforeEdit = [", "to": "    };", "mark": ["MarkChanged", "BeginEdit("], "checked": "045f033fc20e"} -->

Marks the entity as changed, so the picture follows, and begins an undo step while the old value is still there.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp)

## Beginning an undo step

<!-- stop {"id": "begin-edit", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "from": "void FDetailsSteps::BeginEdit(", "to": null, "mark": ["Editor.IsPlaying()", "Transactions.Begin", "Transactions.Modify(Entity)"], "checked": "1930869a3924"} -->

Records the entity before the change. An edit already in progress is not begun again, so dragging a slider makes a single step. Edits during play make none.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp)

## Capturing an entity

<!-- stop {"id": "capture", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "MTransactions::FEntityState MTransactions::Capture(", "to": null, "mark": ["bAlive = true", "FPropertyText::Write"], "checked": "8801a05f01f3"} -->

Writes the entity as text, the same as in a scene file. Saving, playing and undo all share this format.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)

## Ending an undo step

<!-- stop {"id": "end-edit", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "void MTransactions::End()", "to": null, "mark": ["Capture(OpenEntities[Index])", "if (!bChanged)", "Records.Add"], "checked": "752e80dc912e"} -->

Records the entity again. If nothing changed, the step is dropped. Otherwise it joins the history, and any undone steps are cleared.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)

## The undo command

<!-- stop {"id": "undo-cmd", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": ".Id = \"edit.undo\"", "to": 12, "mark": [".Shortcut", "GetTransactions().Undo()"], "checked": "a5301ffb3495"} -->

Undo is a command like any other.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## [MCommands::Run](12-PlayInTheEditor.md#mcommandsrun)

<!-- stop {"id": "run-command"} -->

## Undo

<!-- stop {"id": "undo", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "bool MTransactions::Undo()", "to": null, "mark": ["--DoneCount", "Apply("], "checked": "e284a0aab480"} -->

Steps back one entry and restores the state from before it. Redo is the same call the other way round. It also restores deleted entities and removes added ones.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)
