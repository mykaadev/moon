#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ProblemsPanel/Types/FProblemsData.h"
#include "Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The editor's problems as a tool: it holds the problems found last
class MProblemsTool final : public MEditorTool
{
    friend class LProblemsLibrary;

public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::Problems;

    /** The problems of InEditor */
    explicit MProblemsTool(class MEditor& InEditor);

private: // Variables
    /** The problems as found last, written by their library */
    FProblemsData Data;

    /** Draws the panel */
    WProblemsPanelWidget Panel;
};
