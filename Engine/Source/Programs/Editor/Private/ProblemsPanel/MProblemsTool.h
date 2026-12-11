#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "ProblemsPanel/Data/FProblemsData.h"
#include "ProblemsPanel/UI/SProblemsPanel.h"

// The editor's problems as a tool: it holds the problems found last and registers the Problems
// panel (Debug.Problems), whose tab counts them
class MProblemsTool final : public MEditorTool
{
    friend class FProblems;

public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::Problems;

    /** The problems of InEditor */
    explicit MProblemsTool(class MEditor& InEditor);

private: // Variables
    /** The problems as found last, written by their library */
    FProblemsData Data;

    /** Draws the panel */
    SProblemsPanel Panel;
};
