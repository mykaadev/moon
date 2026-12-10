# Editor panels

<!-- route {"id": "panel", "family": "editor"} -->

*How one panel is made and drawn.*

A panel is a small class that describes itself and draws its content each frame.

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

## [CreatePanels](07-TheEditor.md#createpanels)

<!-- stop {"id": "ed-panels"} -->

## [SEditorPanel::Start](07-TheEditor.md#seditorpanelstart)

<!-- stop {"id": "panel-start"} -->

## A panel describes itself

<!-- stop {"id": "maketabs", "file": "Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp", "from": "TArray<FUIPanelDesc> SProblemsPanel::MakeTabs()", "to": null, "mark": [".Id =", ".Title", ".DefaultDock", ".Draw"], "checked": "871621bd7fd8"} -->

The Problems panel: an id, a title, an icon, where it docks at first, and the function that draws it. Nothing more is needed for a panel.

[`Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp`](../../Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp)

## The panel registry

<!-- stop {"id": "panel-registry", "file": "Engine/Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp", "from": "void MUIPanelRegistry::Register(", "to": null, "mark": ["CheckRegister", "IsSavedIn(SavedOpen)", "Panels.Add"], "checked": "83ed5ff9cfb0"} -->

Holds every panel and whether it is open. A second panel with the same id is a check failure that names both modules. As a panel registers, the registry restores whether it was open in the last session.

[`Engine/Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp`](../../Source/Engine/UI/Private/UI/MUIPanelRegistry.cpp)

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## A panel's Draw

<!-- stop {"id": "panel-draw", "file": "Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp", "from": "void SProblemsPanel::Draw()", "to": null, "mark": ["FProblems::GetViews", "if (SUI::Button", "FProblems::Select"], "checked": "a4d014e97b9f"} -->

SUI::Button draws a button and returns true in the frame it is pressed. The panel class only draws. What its buttons do lives in a library, FProblems, and every panel is split this way.

[`Engine/Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp`](../../Source/Programs/Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp)

## The Window menu

<!-- stop {"id": "panel-lists", "file": "Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp", "from": "static constexpr FStringView WorkPanels", "to": 9, "mark": ["WorkPanels", "UnlistedPanels"], "checked": "491e3f7cbfc4"} -->

The Window menu groups the panels by these lists.

[`Engine/Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp`](../../Source/Programs/Editor/Private/MainWindow/Library/FMainWindow.cpp)
