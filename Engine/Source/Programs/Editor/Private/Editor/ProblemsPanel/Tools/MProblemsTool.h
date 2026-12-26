#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ProblemsPanel/Types/FProblemView.h"
#include "Editor/ProblemsPanel/Types/FProblemsData.h"
#include "Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The editor's problems as a tool: it holds the problems found last
class MProblemsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::Problems;

    /** The problems of InEditor */
    explicit MProblemsTool(class MEditor& InEditor);

    /** The problems of the edit world, found again when it or the project's assets changed */
    [[nodiscard]] const TArray<FSceneProblem>& Get();

    /** How many problems the edit world has */
    [[nodiscard]] int32 Count();

    /** The problems of entities that exist, as the panel shows them */
    [[nodiscard]] TArray<FProblemView> GetViews();

    /** Selects the entity of the problem at Index */
    void Select(int32 Index);

    /** Runs the fix of the problem at Index; the error message when it fails */
    [[nodiscard]] TOptional<FString> Fix(int32 Index);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The problems as found last, written by their library */
    FProblemsData Data;

    /** Draws the panel */
    WProblemsPanelWidget Panel;
};
