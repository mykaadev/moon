#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "Tasks/Data/FEditorTaskData.h"

// The editor's background tasks as a tool: it registers task.list and task.cancel, advances
// the tasks each frame and stops the ones left when it goes
class MTasksTool final : public MEditorTool
{
    friend class FEditorTasks;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Tasks");

    /** The background tasks of InEditor */
    explicit MTasksTool(class MEditor& InEditor);

    /** Stops every task that can be stopped */
    ~MTasksTool() override;

    /** Advances every task by a frame */
    void Update() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The running tasks */
    FEditorTaskData Data;
};
