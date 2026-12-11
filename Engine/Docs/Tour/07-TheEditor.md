# The editor

<!-- route {"id": "editor", "family": "editor"} -->

*How its window comes together.*

The editor runs on the same application as the game, and draws its own window inside it.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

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

## CreatePanels

<!-- stop {"id": "ed-panels", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::CreatePanels()", "to": null, "mark": ["SViewportPanel", "SOutlinerPanel", "SDetailsPanel", "Panel->Start()"], "checked": "de54dfd182e4"} -->

Creates the editor's panels, one line each.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## SEditorPanel::Start

<!-- stop {"id": "panel-start", "file": "Engine/Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp", "from": "void SEditorPanel::Start()", "to": null, "mark": ["MakeTabs()", "Panels.Register"], "checked": "a8cfa24a4f8f"} -->

The base class of the editor's panels. It asks the panel which tabs it has and adds each one to the panel registry. Stop removes them.

[`Engine/Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp`](../../Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp)

## OpenFirstScene

<!-- stop {"id": "first-scene", "file": "Engine/Source/Programs/Editor/Private/MEditorProject.cpp", "from": "void MEditor::OpenFirstScene()", "to": null, "mark": ["GetStartupScene", "GetSceneDocument().Open(File)"], "checked": "6384f05529eb"} -->

Opens the project's startup scene into the edit world, or an empty untitled scene if there is none.

[`Engine/Source/Programs/Editor/Private/MEditorProject.cpp`](../../Source/Programs/Editor/Private/MEditorProject.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## UpdateFrame

<!-- stop {"id": "update", "file": "Engine/Source/Engine/Application/Private/Application/MApplication.cpp", "from": "void MApplication::UpdateFrame(", "to": null, "mark": ["Client.OnUpdate", "GameWorld->Update"], "checked": "47fbc863cd70"} -->

Runs once a frame, for everything that has to look smooth: cameras, animation and menus. In the editor, this is where the panels are drawn.

[`Engine/Source/Engine/Application/Private/Application/MApplication.cpp`](../../Source/Engine/Application/Private/Application/MApplication.cpp)

## MEditor::OnUpdate

<!-- stop {"id": "ed-update", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::OnUpdate(", "to": null, "mark": ["RunShortcuts();", "Toolbar->Draw();", "Game->OnUpdate", "EditUpdate"], "checked": "b94344c734dc"} -->

The editor's own update: shortcuts, changed files and the toolbar. During play, it passes the update on to the game.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## Drawing the panels

<!-- stop {"id": "draw-panels", "file": "Engine/Source/Engine/UI/Private/UI/MUIContextPanels.cpp", "from": "void MUIContext::DrawPanels()", "to": null, "mark": ["DockSpaceOverViewport", "DrawPanel(List[Index])"], "checked": "0081a179fbaf"} -->

Once a frame, each open panel is drawn. The interface is immediate mode: a panel describes its whole content every frame, so it never has to be kept in step with the data behind it.

[`Engine/Source/Engine/UI/Private/UI/MUIContextPanels.cpp`](../../Source/Engine/UI/Private/UI/MUIContextPanels.cpp)

## The viewport

<!-- stop {"id": "ed-view", "file": "Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp", "from": "void SViewportPanel::RenderPane(", "to": null, "mark": ["SetRenderTarget(Pane.Picture", "RenderGame(", "RenderEditView("], "checked": "18e3ac64e6b0"} -->

Draws a world into an image, which the panel then shows. During play it shows the game through the game's camera. Otherwise it shows the edit world through the editor's camera.

[`Engine/Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp`](../../Source/Programs/Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp)
