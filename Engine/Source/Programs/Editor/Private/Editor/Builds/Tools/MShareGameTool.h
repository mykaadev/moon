#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Widgets/WShareGamePanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Zip Project window: what goes out, each step, and why one stopped
class MShareGameTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::ShareGame;

    /** The window of InEditor */
    explicit MShareGameTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WShareGamePanelWidget Widget;
};
