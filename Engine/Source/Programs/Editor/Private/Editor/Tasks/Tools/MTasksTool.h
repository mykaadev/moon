#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Tasks/Types/FEditorTaskData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's background tasks as a tool: it registers task.list and task.cancel
class MTasksTool final : public MEditorTool
{
    friend class LEditorTasksLibrary;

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
