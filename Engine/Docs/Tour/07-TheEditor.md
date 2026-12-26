# The editor

<!-- route {"id": "editor", "family": "editor"} -->

*How the editor window comes together.*

The editor is a client of the same application that runs the game. It draws its panels, and shows the world in one of them.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [The description of a run](02-Startup.md#the-description-of-a-run)

<!-- stop {"id": "desc"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartUI](02-Startup.md#startui)

<!-- stop {"id": "ui"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [StartRun](02-Startup.md#startrun)

<!-- stop {"id": "start-run"} -->

## [MEditor::OnStart](03-Modules.md#meditoronstart)

<!-- stop {"id": "ed-start"} -->

## CreateTools

<!-- stop {"id": "ed-panels", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp", "from": "void MEditor::CreateTools()", "to": null, "mark": ["MEditorToolRegistry", "Desc.Create(*this)"], "checked": "2b772763f935"} -->

The editor makes each tool that the modules registered, in their order: the menu bar, the status bar, the dialogs, the viewport, the Outliner, the Details panel and the others.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp)

## MEditorTool::RegisterPanel

<!-- stop {"id": "panel-start", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp", "from": "void MEditorTool::RegisterPanel(", "to": null, "mark": ["PanelIds.Add", "Panels.Register"], "checked": "1aaf5fa57315"} -->

Each tool calls this function for each of its panels. It adds the panel to the panel registry and keeps its id, so the panel goes when the tool goes.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp)

## OpenFirstScene

<!-- stop {"id": "first-scene", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorProject.cpp", "from": "void MEditor::OpenFirstScene()", "to": null, "mark": ["GetStartupScene", "GetSceneDocument().Open(File)"], "checked": "f72833598062"} -->

The editor opens the startup scene of the project. If there is none, if it comes from a module, or if it does not load, the editor makes a new empty scene.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorProject.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorProject.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## UpdateFrame

<!-- stop {"id": "update", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "void MApplication::UpdateFrame(", "to": null, "mark": ["Client.OnUpdate", "GameWorld->Update"], "checked": "97e627520bb5"} -->

This function runs one time in each frame. It updates the client, then the world, then the session subsystems that run after the world, such as the sound. If the game called QuitGame, the client hears it here: a game alone exits, and the editor stops Play.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## MEditor::OnUpdate

<!-- stop {"id": "ed-update", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp", "from": "void MEditor::OnUpdate(", "to": null, "mark": ["RunShortcuts();", "Tool->DrawOverlay();", "Game->OnUpdate", "EditUpdate"], "checked": "e89f50e828cf"} -->

The editor updates its tools, runs its shortcuts and lets each tool draw its bars and dialogs. During play it also updates the game, but not while you pause it. When nothing plays, it updates each open scene instead, so that the subsystems with an edit update, such as the terrain, follow your edits.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp)

## Drawing the panels

<!-- stop {"id": "draw-panels", "file": "Engine/Source/Engine/UI/Private/UI/Objects/MUIContextPanels.cpp", "from": "void MUIContext::DrawPanels()", "to": null, "mark": ["DockSpaceOverViewport", "IsSteppedAside(Desc)", "Panels.CreateOnce(Id)", "DrawPanel(*Panel)"], "checked": "f4708d2d962e"} -->

Each open panel draws itself again in each frame. Before its first draw, a panel runs its Create once. A panel reads the current data each time, so it always shows the correct values. Of the documents in the middle, only the one in front draws; while it is not the scene, the panels about the scene step aside. At the end, each floating group of tabs gets its minimize, maximize and close buttons.

[`Engine/Source/Engine/UI/Private/UI/Objects/MUIContextPanels.cpp`](../../Source/Engine/UI/Private/UI/Objects/MUIContextPanels.cpp)

## The viewport

<!-- stop {"id": "ed-view", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp", "from": "void MViewportTool::RenderPane(", "to": null, "mark": ["SetRenderTarget(Pane.Picture", "RenderGame(", "RenderEditView("], "checked": "106c1701b9d8"} -->

The viewport draws a world into an image, and the panel shows that image. During play, it draws the game. At other times, it draws the scene that you edit.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp)

## Your own colors

<!-- stop {"id": "ui-colors", "file": "Engine/Source/Engine/UI/Private/UI/Objects/MUIContext.cpp", "from": "void MUIContext::SetUserColors(", "to": null, "mark": ["ApplyStyle();", "bColorsDirty = true;"], "checked": "909ecbf32e2a"} -->

The colors that a person picks in Settings go into the style at once. A moment after the last change, they go into one small file beside the settings. Every program that draws panels reads that file when it starts, so the Launcher and Insights look the same as the editor.

[`Engine/Source/Engine/UI/Private/UI/Objects/MUIContext.cpp`](../../Source/Engine/UI/Private/UI/Objects/MUIContext.cpp)

## Your own mode

<!-- stop {"id": "editor-own", "file": "Engine/Source/Editor/BlockoutEditor/Private/MBlockoutEditorModule.cpp", "from": "class MBlockoutEditorModule", "to": "IMPLEMENT_MODULE", "mark": ["Desc.Create", "Mode.Id", "Mode.Panel"], "checked": "9c9c0dc4e8db"} -->

A mode is a button in the viewport that opens a panel. This is the whole module of Blockout mode: it registers a tool, which makes the panel, and the mode that opens it. The code of the editor itself does not know this mode.

To add a mode, make a folder with a rule that derives from `EditorModule`, and register the two in the same way. `Order` gives the place of the button. The mode also gets a command, such as `mode.blockout`, and the next free key from `Alt 2` to `Alt 9`. [Editor](../Technical/Editor.md#add-a-mode) shows each step.

[`Engine/Source/Editor/BlockoutEditor/Private/MBlockoutEditorModule.cpp`](../../Source/Editor/BlockoutEditor/Private/MBlockoutEditorModule.cpp)
