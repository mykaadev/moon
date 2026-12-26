#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/FMainWindowData.h"
#include "Editor/MainWindow/Widgets/WEditorToolbarWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's main window as a tool: it holds the window state and draws the menu bar
class MMainWindowTool final : public MEditorTool
{
    friend class LMainWindowLibrary;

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
    WEditorToolbarWidget Toolbar;
};
