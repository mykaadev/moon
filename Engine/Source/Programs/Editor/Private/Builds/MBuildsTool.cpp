#include "Builds/MBuildsTool.h"

#include "Builds/Library/FEditorBuilds.h"
#include "MEditor.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Tasks/Library/FEditorTasks.h"

MBuildsTool::MBuildsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FEditorBuilds::RegisterCommands(*this, Editor);
}

MBuildsTool::~MBuildsTool()
{
    // The background tasks outlive the builds, so the build's task leaves their list here
    if (Data.Task.IsValid() && Data.Task->IsBuilding())
    {
        Data.Task->Cancel();
    }
    FEditorTasks::Remove(Editor, Data.TaskId);
    Data.Task.Reset();
}
