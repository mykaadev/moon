#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/HistoryPanel/Types/FHistoryData.h"

// Draws the panel of MHistoryTool
class WHistoryPanelWidget final
{
public: // Functions
    /** Draws for MHistoryTool */
    explicit WHistoryPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private:
    /** Draws the transaction Info, Row rows from the top; true when it was clicked */
    [[nodiscard]] bool DrawRow(const FHistoryRowView& Info, int32 Row);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state */
    FHistoryData Data;
};
