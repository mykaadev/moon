#include "Builds/MBuildsTool.h"

#include "Application/MApplication.h"
#include "Builds/Library/FEditorBuilds.h"
#include "MEditor.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Settings/MSettings.h"
#include "Tasks/Library/FEditorTasks.h"

MBuildsTool::MBuildsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    TArray<FString> Configurations;
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Configurations.Add(FString(Configuration));
    }
    FSettingDesc ConfigurationSetting;
    ConfigurationSetting.Name = "editor.BuildConfiguration";
    ConfigurationSetting.Description = "The configuration that the editor's Build and Build & Run Game use";
    ConfigurationSetting.Section = "Editor";
    ConfigurationSetting.Options = MoveTemp(Configurations);
    ConfigurationSetting.bPreference = true;
    Data.Configuration = Editor.GetApplication().GetSubsystem<MSettings>().Register<FString>(
        MoveTemp(ConfigurationSetting), FString("Development"));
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
    Editor.GetApplication().GetSubsystem<MSettings>().Unregister("editor.BuildConfiguration");
}
