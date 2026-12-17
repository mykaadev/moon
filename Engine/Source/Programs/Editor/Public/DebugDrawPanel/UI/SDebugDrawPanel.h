#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Debug Draw panel (Debug.DebugDraw): each kind of debug drawing with its color, on or off
class SDebugDrawPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::DebugDraw;

    /** A Debug Draw panel for InEditor */
    explicit SDebugDrawPanel(class MEditor& InEditor);

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws the kinds of the group Group that match the search; false when none does */
    bool DrawGroup(const class MDebugDraw& Debug, FStringView Group);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The text the kinds are filtered by */
    FString Search;
};
