#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The editor's status bar: what the editor does, the scene and its entities, the background
// tasks with their progress, the editor's build and the project's branch
class SEditorStatusBar final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.StatusBar");

    /** The status bar of InEditor */
    explicit SEditorStatusBar(class MEditor& InEditor);

    /** Draws the bar, each frame */
    void DrawOverlay() override;

private: // Functions
    /** Draws the newest task as a progress row and a tag of how many more run; a click away from Cancel opens the list */
    void DrawTasks();

    /** Draws the list of every task, when it is open */
    void DrawTaskList();

    /** Stops the task numbered Id through its command */
    void CancelTask(int32 Id);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
