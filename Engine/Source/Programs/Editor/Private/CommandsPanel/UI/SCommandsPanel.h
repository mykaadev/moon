#pragma once

#include "CommandsPanel/Data/FCommandsData.h"
#include "Common/UI/SEditorPanel.h"
#include "CoreMinimal.h"

// The Commands panel (Agent.Commands): the latest commands, the newest first, with when they ran,
// who ran them, the line and what it did. Its tab counts the commands that ran since it last showed
class SCommandsPanel final : public SEditorPanel
{
public: // Functions
    /** A Commands panel for InEditor */
    explicit SCommandsPanel(class MEditor& InEditor);

private:
    //~ Begin SEditorPanel
    [[nodiscard]] TArray<FUIPanelDesc> MakeTabs() override;
    //~ End SEditorPanel

    /** Draws the panel */
    void Draw();

private: // Variables
    /** The panel's state */
    FCommandsData Data;
};
