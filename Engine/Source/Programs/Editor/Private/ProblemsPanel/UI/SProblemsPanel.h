#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "ProblemsPanel/Data/FProblemsData.h"

// The Problems panel (Debug.Problems): the edit world's references that point at nothing and
// sprites without a transform, each with Select and, when one exists, a fix. Its tab counts them
class SProblemsPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Problems;

    /** A Problems panel for InEditor */
    explicit SProblemsPanel(class MEditor& InEditor);

    /** The problems as found last, written only by their library */
    [[nodiscard]] FProblemsData& GetData() { return Data; }

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The problems as found last */
    FProblemsData Data;
};
