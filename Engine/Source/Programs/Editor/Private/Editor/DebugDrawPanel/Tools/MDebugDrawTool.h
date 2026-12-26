#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DebugDrawPanel/Widgets/WDebugDrawPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Debug Draw panel (Debug.DebugDraw): each kind of debug drawing with its color, on or off
class MDebugDrawTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::DebugDraw;

    /** A Debug Draw panel for InEditor */
    explicit MDebugDrawTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WDebugDrawPanelWidget Widget;
};
