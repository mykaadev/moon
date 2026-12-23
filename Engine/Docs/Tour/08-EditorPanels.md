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

<!-- stop {"id": "maketabs", "file": "Engine/Source/Programs/Editor/Private/ProblemsPanel/MProblemsTool.cpp", "from": "MProblemsTool::MProblemsTool(", "to": null, "mark": ["FUIPanelDesc", "\"Problems\"", ".DefaultDock", ".Draw"], "checked": "a4298039369c"} -->

The problems tool holds the problems and registers the Problems panel. This is the complete description of the panel: an id, a title, its group, section and place in the Window menu, an icon, its first position, if it is open at first, a function that draws it, and one that gives the count on its tab.

[`Engine/Source/Programs/Editor/Private/ProblemsPanel/MProblemsTool.cpp`](../../Source/Programs/Editor/Private/ProblemsPanel/MProblemsTool.cpp)

## The panel registry

<!-- stop {"id": "panel-registry", "file": "Engine/Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp", "from": "void MUIPanelRegistry::Register(", "to": null, "mark": ["CheckRegister", "IsSavedIn(SavedOpen)", "Panels.Add"], "checked": "3a42b19967b2"} -->

The registry keeps the list of panels. Two panels cannot have the same id, and the registry keeps its own copy of each id. The registry also opens the panels that you had open the last time.

[`Engine/Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp`](../../Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp)

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## A panel's Draw

<!-- stop {"id": "panel-draw", "file": "Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp", "from": "void SProblemsPanel::Draw()", "to": null, "mark": ["FProblems::GetViews", "if (SUI::Button", "FProblems::Select"], "checked": "bbe1a1f2d1ac"} -->

SUI::Button draws a button, and returns true when you click it. The panel only draws, and the library FProblems does the work.

[`Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp`](../../Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp)

## The Window menu

<!-- stop {"id": "panel-lists", "file": "Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp", "from": "TArray<FMenuItem> FMainWindow::BuildWindowMenu", "to": null, "mark": ["bListed", "MenuOrder", "bMainSection"], "checked": "59fef59a7d62"} -->

The Window menu reads each panel's description. `bListed` says if the menu shows the panel, `MenuOrder` gives its place, and `bMainSection` puts it at the top or under Debug.

[`Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp`](../../Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp)
