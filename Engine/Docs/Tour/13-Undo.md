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

<!-- stop {"id": "details-draw", "file": "Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Widgets/WDetailsPanelWidget.cpp", "from": "void WDetailsPanelWidget::DrawComponents(", "to": 18, "mark": ["WPropertyGridWidget::Draw", "OnBeforeEdit", "AfterEdit"], "checked": "c2f6ea5a8ecd"} -->

The panel draws a grid with the properties of each component. The grid calls OnBeforeEdit immediately before a value changes.

[`Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Widgets/WDetailsPanelWidget.cpp`](../../Source/Programs/Editor/Private/Editor/DetailsPanel/Widgets/WDetailsPanelWidget.cpp)

## Before a value changes

<!-- stop {"id": "edit-hook", "file": "Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp", "from": "Block.OnBeforeEdit = [", "to": "    };", "mark": ["LPropertyChangesLibrary::Keep(", "LEntityEditsLibrary::Record("], "checked": "7546f02650a2"} -->

Details gives the change to the library that records edits, while the old value is still there. Other panels with fields, such as Lights, use the same library.

[`Engine/Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.cpp)

## Beginning an undo step

<!-- stop {"id": "begin-edit", "file": "Engine/Source/Programs/Editor/Private/Editor/Common/Libraries/LEntityEditsLibrary.cpp", "from": "void LEntityEditsLibrary::Record(", "to": null, "mark": ["MarkChanged", "Begin("], "checked": "ccdae756a5f1"} -->

The editor marks the entity as changed, so that the picture follows. Then it opens an undo step, which keeps the entity as it was. While you drag a slider, the step stays open, so one drag is one undo step. Text that you type is written once, when you leave the field, so it is one step too.

While a game plays, no undo step opens, because the play world goes away at the end. The editor only notes the edit, so that you can keep the new value after you stop.

[`Engine/Source/Programs/Editor/Private/Editor/Common/Libraries/LEntityEditsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/Common/Libraries/LEntityEditsLibrary.cpp)

## Capturing an entity

<!-- stop {"id": "capture", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MTransactions.cpp", "from": "MTransactions::FEntityState MTransactions::Capture(", "to": null, "mark": ["bAlive = true", "LPropertyTextLibrary::Write"], "checked": "2f26fe28ace9"} -->

The undo step keeps the entity as text, in the format of the scene file. This works for each component, so no component needs its own undo code.

[`Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MTransactions.cpp`](../../Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MTransactions.cpp)

## Ending an undo step

<!-- stop {"id": "end-edit", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp", "from": "void MHistory::End()", "to": null, "mark": ["TakeOwn()", "IsEmpty()", "Records.Add"], "checked": "77292d12efc0"} -->

Each history is an MHistory, which keeps the files that changed. That of a scene also records each entity again after the edit: TakeOwn gives them, or nothing when they are the same. If an entity or a file changed, the step goes into the history, which holds the last 100 steps. If not, the editor deletes it.

If you press `Esc` during a drag or a stroke, the entities go back to how they were, and the history stays the same. The editor then cancels the open step, or finds that nothing changed.

[`Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp`](../../Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp)

## The undo command

<!-- stop {"id": "undo-cmd", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp", "from": "FCommandDesc UndoCommand(\"edit.undo\"", "to": 16, "mark": ["\"edit.undo\"", ".Shortcut", "RunUndo("], "checked": "70e316e7a03d"} -->

Undo is a command, the same as the others. It has an id, a shortcut and a function. It works on the history of the tab in front, because a scene, a prefab and each open asset have their own.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp)

## [MCommandRegistry::Run](12-PlayInTheEditor.md#mcommandregistryrun)

<!-- stop {"id": "run-command"} -->

## Undo

<!-- stop {"id": "undo", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp", "from": "TResult<void> MHistory::Undo()", "to": null, "mark": ["RunKept(", "--DoneCount"], "checked": "70412c7e307f"} -->

The editor goes back one step in the history. The files of the step go back first, such as those of a prefab or a material. Then the history of a scene puts the entities back as they were, and also brings back deleted ones.

[`Engine/Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp`](../../Source/Editor/Authoring/Private/Authoring/Transactions/Objects/MHistory.cpp)

## Undo for your own edit

<!-- stop {"id": "undo-own", "file": "Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.cpp", "from": "void LSplineEditsLibrary::Change(", "to": null, "mark": ["Transactions.Begin", "Transactions.Modify", "EditComponent", "Transactions.End"], "checked": "3feb37fa840a"} -->

Each edit of the Spline panel goes through this function. These four calls are all that undo needs: begin a step with its name, say which entity will change, change it, and end the step.

Call Modify before the change, because it captures the entity and its children as they are. For an entity that you make, call Created after you make it. A step that begins inside another one becomes a part of it. A command with `bUndoable` needs no Begin and End, because MCommandRegistry::Run calls them. [Editor](../Technical/Editor.md#add-a-command) shows such a command.

[`Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.cpp`](../../Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.cpp)
