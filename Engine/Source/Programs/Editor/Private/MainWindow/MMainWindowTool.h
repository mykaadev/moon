#pragma once

#include "CoreMinimal.h"
#include "MainWindow/Data/FMainWindowData.h"
#include "MainWindow/UI/SEditorToolbar.h"
#include "Panels/MEditorTool.h"

// The editor's main window as a tool: it holds the window's state and draws the menu bar and
// its dialogs each frame
class MMainWindowTool final : public MEditorTool
{
    friend class FMainWindow;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Toolbar");

    /** The main window of InEditor */
    explicit MMainWindowTool(class MEditor& InEditor);

    /** Draws the bar and its dialogs, each frame */
    void DrawOverlay() override;

private: // Variables
    /** The main window's state, written by its library */
    FMainWindowData Data;

    /** Draws the bar and its dialogs */
    SEditorToolbar Toolbar;
};
