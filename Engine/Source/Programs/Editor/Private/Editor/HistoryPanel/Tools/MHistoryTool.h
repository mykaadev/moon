#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/HistoryPanel/Widgets/WHistoryPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The History panel (Scene.History): the edit world's transactions, newest first
class MHistoryTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::History;

    /** A History panel for InEditor */
    explicit MHistoryTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WHistoryPanelWidget Widget;
};
