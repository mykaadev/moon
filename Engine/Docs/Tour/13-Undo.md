# Undo

<!-- route {"id": "undo", "family": "editor"} -->

*From an edit to Ctrl Z.*

For each edit, the editor keeps the entity as it was before and as it is after. Undo and redo switch between the two.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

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

The panel draws a grid with the properties of each component. The grid calls OnBeforeEdit immediately before a value changes.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp)

## Before a value changes

<!-- stop {"id": "edit-hook", "file": "Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "from": "Block.OnBeforeEdit = [", "to": "    };", "mark": ["KeepBefore(", "FEntityEdits::Record("], "checked": "b3509a371f1d"} -->

Details gives the change to the library that records edits, while the old value is still there. Other panels with fields, such as Lights, use the same library.

[`Engine/Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp`](../../Source/Programs/Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp)

## Beginning an undo step

<!-- stop {"id": "begin-edit", "file": "Engine/Source/Programs/Editor/Private/Common/Library/FEntityEdits.cpp", "from": "void FEntityEdits::Record(", "to": null, "mark": ["MarkChanged", "Editor.IsPlaying()", "Begin("], "checked": "ac20cf69ba9c"} -->

The editor marks the entity as changed, so that the picture follows. Then it opens an undo step, which keeps the entity as it was. While you drag a slider, the step stays open, so one drag is one undo step. Text that you type is written once, when you leave the field, so it is one step too.

[`Engine/Source/Programs/Editor/Private/Common/Library/FEntityEdits.cpp`](../../Source/Programs/Editor/Private/Common/Library/FEntityEdits.cpp)

## Capturing an entity

<!-- stop {"id": "capture", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "MTransactions::FEntityState MTransactions::Capture(", "to": null, "mark": ["bAlive = true", "FPropertyText::Write"], "checked": "902d317fadd2"} -->

The undo step keeps the entity as text, in the format of the scene file. This works for each component, so no component needs its own undo code.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)

## Ending an undo step

<!-- stop {"id": "end-edit", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "void MTransactions::End()", "to": null, "mark": ["CaptureOpen()", "if (!bChanged)", "Records.Add"], "checked": "2aee26739d02"} -->

The editor records the entity again after the edit. If an entity or a file changed, the step goes into the history. If not, the editor deletes it.

If you press `Esc` during the edit, `MTransactions::Cancel` puts the entities back instead, and the history does not change.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)

## The undo command

<!-- stop {"id": "undo-cmd", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "FCommandDesc UndoCommand(\"edit.undo\"", "to": 13, "mark": ["\"edit.undo\"", ".Shortcut", "RunUndo()"], "checked": "67ffae871bdc"} -->

Undo is a command, the same as the others. It has an id, a shortcut and a function.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## [MCommands::Run](12-PlayInTheEditor.md#mcommandsrun)

<!-- stop {"id": "run-command"} -->

## Undo

<!-- stop {"id": "undo", "file": "Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp", "from": "TResult<void> MTransactions::Undo()", "to": null, "mark": ["--DoneCount", "Apply("], "checked": "ac0134e163b2"} -->

The editor goes back one step in the history and puts the entities back as they were. This also brings back deleted entities. If the step also changed files, such as those of a prefab, they go back first.

[`Engine/Source/Engine/Authoring/Private/Transactions/MTransactions.cpp`](../../Source/Engine/Authoring/Private/Transactions/MTransactions.cpp)
