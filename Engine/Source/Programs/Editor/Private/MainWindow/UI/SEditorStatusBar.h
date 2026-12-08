#pragma once

#include "CoreMinimal.h"

// The editor's status bar: what the editor does, the scene and its entities, the background
// tasks with their progress, the editor's build and the project's branch
class SEditorStatusBar final
{
public: // Functions
    /** The status bar of InEditor */
    explicit SEditorStatusBar(class MEditor& InEditor);

    /** Draws the bar; call it each frame */
    void Draw();

private: // Functions
    /** The width of the task strip, in pixels; 0 without tasks */
    [[nodiscard]] float MeasureTasks() const;

    /** Draws the newest task as a strip: a dot, its text, its steps, a bar and Cancel; a click elsewhere on it opens the list */
    void DrawTasks();

    /** Draws the list of every task, when it is open */
    void DrawTaskList();

    /** Draws one task of the list as a row of Width pixels, on the darker background when bAlternate */
    void DrawTaskRow(const struct FEditorTask& Task, float Width, bool bAlternate);

    /** Stops the task numbered Id through its command */
    void CancelTask(int32 Id);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
