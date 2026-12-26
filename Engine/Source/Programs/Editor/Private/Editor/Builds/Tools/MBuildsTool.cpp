#include "Editor/Builds/Tools/MBuildsTool.h"

#include "Editor/Builds/Libraries/LEditorBuildsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"

MBuildsTool::MBuildsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LEditorBuildsLibrary::RegisterCommands(*this, Editor);
}

MBuildsTool::~MBuildsTool()
{
    // The background tasks outlive the builds, so the build's task leaves their list here
    if (Data.Task.IsValid() && Data.Task->IsBuilding())
    {
        Data.Task->Cancel();
    }
    LEditorTasksLibrary::Remove(Editor, Data.TaskId);
    Data.Task.Reset();
}
