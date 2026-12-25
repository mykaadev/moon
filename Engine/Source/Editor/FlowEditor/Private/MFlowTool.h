#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The commands about the flows of the game that plays
class MFlowTool final : public MEditorTool
{
public: // Functions
    /** The tool of Editor */
    explicit MFlowTool(class MEditorContext& Editor);

    /** Its id */
    static constexpr FName ToolId = "Flows";
};
