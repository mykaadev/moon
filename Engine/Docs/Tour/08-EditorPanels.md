# Editor panels

<!-- route {"id": "panel", "family": "editor"} -->

*How to make a panel and draw it.*

A panel describes itself to a registry, and then draws its content in each frame.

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

## [CreateTools](07-TheEditor.md#createtools)

<!-- stop {"id": "ed-panels"} -->

## [MEditorTool::RegisterPanel](07-TheEditor.md#meditortoolregisterpanel)

<!-- stop {"id": "panel-start"} -->

## A panel describes itself

<!-- stop {"id": "maketabs", "file": "Engine/Source/Programs/Editor/Private/Editor/ProblemsPanel/Tools/MProblemsTool.cpp", "from": "MProblemsTool::MProblemsTool(", "to": null, "mark": ["FUIPanelDesc", "\"Problems\"", ".DefaultDock", ".Draw"], "checked": "32780f455de2"} -->

The problems tool holds the problems and registers the Problems panel. This is the complete description of the panel: an id, a title, its group, section and place in the Window menu, an icon, its first position, if it is open at first, a function that draws it, and one that gives the count on its tab.

[`Engine/Source/Programs/Editor/Private/Editor/ProblemsPanel/Tools/MProblemsTool.cpp`](../../Source/Programs/Editor/Private/Editor/ProblemsPanel/Tools/MProblemsTool.cpp)

## The panel registry

<!-- stop {"id": "panel-registry", "file": "Engine/Source/Engine/UI/Private/UI/Registries/MUIPanelRegistry.cpp", "from": "void MUIPanelRegistry::Register(", "to": null, "mark": ["CheckRegister", "IsSavedIn(SavedOpen)", "Panels.Add"], "checked": "3a42b19967b2"} -->

The registry keeps the list of panels. Two panels cannot have the same id, and the registry keeps its own copy of each id. The registry also opens the panels that you had open the last time.

[`Engine/Source/Engine/UI/Private/UI/Registries/MUIPanelRegistry.cpp`](../../Source/Engine/UI/Private/UI/Registries/MUIPanelRegistry.cpp)

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## A panel's Draw

<!-- stop {"id": "panel-draw", "file": "Engine/Source/Programs/Editor/Private/Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.cpp", "from": "void WProblemsPanelWidget::Draw()", "to": null, "mark": ["GetTool<MProblemsTool>().GetViews", "if (LUILibrary::Button", "GetTool<MProblemsTool>().Select"], "checked": "1fc34209b920"} -->

LUILibrary::Button draws a button, and returns true when you click it. The panel only draws, and the tool MProblemsTool does the work.

[`Engine/Source/Programs/Editor/Private/Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.cpp`](../../Source/Programs/Editor/Private/Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.cpp)

## The Window menu

<!-- stop {"id": "panel-lists", "file": "Engine/Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp", "from": "TArray<FMenuItem> MMainWindowTool::BuildWindowMenu", "to": null, "mark": ["bListed", "MenuOrder", "bMainSection"], "checked": "6f44dbeb6e6a"} -->

The Window menu reads each panel's description. `bListed` says if the menu shows the panel, `MenuOrder` gives its place, and `bMainSection` puts it at the top or under Debug.

[`Engine/Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp`](../../Source/Programs/Editor/Private/Editor/MainWindow/Tools/MMainWindowTool.cpp)

## Your own panel

<!-- stop {"id": "panel-own", "file": "Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp", "from": "MSplineTool::MSplineTool(", "to": null, "mark": ["FUIPanelDesc Panel", "Panel.Draw", "RegisterPanel(", "RegisterCommands()"], "checked": "7ddd7e1d6c4e"} -->

The code of the editor itself does not know the Spline panel: an editor module adds it. Its constructor describes the panel, as Problems does, and adds the commands of the panel.

To make one, write a class that derives from MEditorTool in an editor module with `"EditorFramework"` and `"UI"` in its Dependencies. Without `bMainSection`, the panel is in **Window > Debug**. Change the scene only through commands or undo steps, or people cannot undo it. [Editor](../Technical/Editor.md#add-a-panel) shows each step, and [Tool Panels](../Technical/ToolUI.md#widgets) lists what a panel can draw.

[`Engine/Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp`](../../Source/Editor/SplineEditor/Private/SplineEditor/SplinePanel/Tools/MSplineTool.cpp)

## Making it with the editor

<!-- stop {"id": "panel-own-tool", "file": "Engine/Source/Editor/SplineEditor/Private/MSplineEditorModule.cpp", "from": "class MSplineEditorModule", "to": "IMPLEMENT_MODULE", "mark": ["Desc.Id", "Desc.Create", "GetRegistry<MEditorToolRegistry>()"], "checked": "6e11cff0ae19"} -->

The module first tells the lists of the editor the name and the icon of an entity with a spline. Then it registers the panel as a tool: an id, and a function that makes it. CreateTools calls that function when the editor starts. The panel and its commands go when the editor stops, so you write no code to remove them.

[`Engine/Source/Editor/SplineEditor/Private/MSplineEditorModule.cpp`](../../Source/Editor/SplineEditor/Private/MSplineEditorModule.cpp)
