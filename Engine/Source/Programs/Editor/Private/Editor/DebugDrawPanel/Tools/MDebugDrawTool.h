#pragma once

#include "Core/CoreMinimal.h"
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

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws the kinds of the group Group that match the search; false when none does */
    bool DrawGroup(const class SDebugDrawSubsystem& Debug, FStringView Group);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The text the kinds are filtered by */
    FString Search;
};
