#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/HistoryPanel/Types/FHistoryData.h"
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

private:
    /** Draws the panel */
    void Draw();

    /** Draws the transaction Info, Row rows from the top; true when it was clicked */
    [[nodiscard]] bool DrawRow(const FHistoryRowView& Info, int32 Row);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state */
    FHistoryData Data;
};
