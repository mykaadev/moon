#include "Builds/MBuildsTool.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Settings/MSettings.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/MUIContext.h"

MBuildsTool::MBuildsTool(MEditor& InEditor)
    : MEditorTool(InEditor.GetApplication().GetUI().GetPanels()), Editor(InEditor)
{
    TArray<FString> Configurations;
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Configurations.Add(FString(Configuration));
    }
    Data.Configuration = Editor.GetApplication().Get<MSettings>().Register<FString>(
        {
            .Name = "editor.BuildConfiguration",
            .Description = "The configuration that the editor's Build and Build & Run use",
            .Options = MoveTemp(Configurations),
        },
        FString("Development"));
}

MBuildsTool::~MBuildsTool()
{
    // The background tasks outlive the builds, so the build's task leaves their list here
    if (Data.Task.IsValid() && Data.Task->IsBuilding())
    {
        Data.Task->Cancel();
    }
    FEditorTasks::Remove(FEditorTasks::GetData(Editor), Data.TaskId);
    Data.Task.Reset();
    Editor.GetApplication().Get<MSettings>().Unregister("editor.BuildConfiguration");
}
