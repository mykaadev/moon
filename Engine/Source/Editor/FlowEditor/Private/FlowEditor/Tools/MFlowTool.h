#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The commands about the flows of the game that plays
class MFlowTool final : public MEditorTool
{
public: // Functions
    /** The tool of Editor */
    explicit MFlowTool(class IEditorContext& Editor);

    /** Its id */
    static constexpr FName ToolId = "Flows";
};
