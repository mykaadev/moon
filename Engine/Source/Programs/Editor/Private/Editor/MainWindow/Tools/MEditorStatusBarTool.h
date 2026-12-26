#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's status bar: activity, scene, background tasks, build and branch
class MEditorStatusBarTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.StatusBar");

    /** The status bar of InEditor */
    explicit MEditorStatusBarTool(class MEditor& InEditor);

    /** Draws the bar, each frame */
    void DrawOverlay() override;

private: // Functions
    /** Draws the newest task as a progress row with a tag of how many more run */
    void DrawTasks();

    /** Draws the list of every task, when it is open */
    void DrawTaskList();

    /** Stops the task numbered Id through its command */
    void CancelTask(int32 Id);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
