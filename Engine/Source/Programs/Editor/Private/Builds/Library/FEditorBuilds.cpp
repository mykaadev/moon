#include "Builds/Library/FEditorBuilds.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "UI/Widgets/SUI.h"

void FEditorBuilds::Register(MEditor& Editor)
{
    TArray<FString> Configurations;
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Configurations.Add(FString(Configuration));
    }
    Editor.GetBuildData().Configuration = Editor.GetApplication().GetSettings().Register<FString>(
        {
            .Name = "editor.BuildConfiguration",
            .Description = "The configuration that the editor's Build and Build & Run use",
            .Options = MoveTemp(Configurations),
        },
        FString("Development"));
}

void FEditorBuilds::Unregister(MEditor& Editor)
{
    Cancel(Editor);
    Editor.GetBuildData().Task.Reset();
    Editor.GetApplication().GetSettings().Unregister("editor.BuildConfiguration");
}

void FEditorBuilds::Start(MEditor& Editor, bool bRun)
{
    if (IsBuilding(Editor))
    {
        SUI::Notify(EUINotify::Info, "A build is running already.");
        return;
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY,
        Editor.GetProjectFile(), GetConfiguration(Editor), bRun ? EBuildTarget::Game : EBuildTarget::None, true);
    if (Started.IsError())
    {
        FLog::Error(LogBuild, "{}", Started.GetError().Message);
        SUI::Notify(EUINotify::Error, Started.GetError().Message);
        return;
    }
    Take(Editor.GetBuildData(), Started.StealValue());
}

TResult<void> FEditorBuilds::StartEditor(MEditor& Editor, FStringView Configuration)
{
    TResult<TUniquePtr<MProjectBuildTask>> Started =
        MProjectBuildTask::Create(ENGINE_DIRECTORY, Editor.GetProjectFile(), Configuration, EBuildTarget::Editor);
    ENGINE_RETURN_IF_ERROR(Started);
    FEditorBuildData& Data = Editor.GetBuildData();
    Take(Data, Started.StealValue());
    Data.Task->SetLaunchArguments({"-RestoreSession"});
    Data.bRestartAfterBuild = true;
    return {};
}

void FEditorBuilds::Take(FEditorBuildData& Data, TUniquePtr<MProjectBuildTask> Started)
{
    Data.Task = MoveTemp(Started);
    Data.Errors.SetNum(0);
}

void FEditorBuilds::Cancel(MEditor& Editor)
{
    if (IsBuilding(Editor))
    {
        Editor.GetBuildData().Task->Cancel();
    }
}

bool FEditorBuilds::IsBuilding(MEditor& Editor)
{
    const FEditorBuildData& Data = Editor.GetBuildData();
    return Data.Task.IsValid() && Data.Task->IsBuilding();
}

FString FEditorBuilds::GetConfiguration(MEditor& Editor)
{
    return Editor.GetBuildData().Configuration.Get();
}

void FEditorBuilds::SetConfiguration(MEditor& Editor, FStringView Configuration)
{
    Editor.GetApplication().SetUserSetting("editor.BuildConfiguration", Configuration);
}

void FEditorBuilds::Update(MEditor& Editor)
{
    FEditorBuildData& Data = Editor.GetBuildData();
    if (!Data.Task.IsValid())
    {
        return;
    }
    const bool bWasBuilding = Data.Task->IsBuilding();
    Data.Task->Update();
    const TArray<FString> Lines = Data.Task->TakeNewLines();
    ReadLines(Data.Errors, Lines);
    if (bWasBuilding && !Data.Task->IsBuilding())
    {
        Finish(Editor);
    }
}

void FEditorBuilds::ReadLines(TArray<FString>& Errors, TArrayView<const FString> Lines)
{
    for (const FString& Line : Lines)
    {
        if (Line.Contains("error:") || Line.Contains("Error ") || Line.StartsWith("FAILED"))
        {
            FLog::Error(LogBuild, "{}", Line);
            if (Errors.Num() < MaxErrors && Line.Contains("error:"))
            {
                Errors.Add(Line);
            }
        }
        else if (Line.Contains("warning:"))
        {
            FLog::Warning(LogBuild, "{}", Line);
        }
    }
}

void FEditorBuilds::Finish(MEditor& Editor)
{
    // A notice, the question about a failed build, or the end of this editor when the new one has started
    FEditorBuildData& Data = Editor.GetBuildData();
    switch (Data.Task->GetState())
    {
    case EBuildState::Failed:
        FMainWindow::ShowBuildFailed(Editor);
        break;
    case EBuildState::Canceled:
        break;
    case EBuildState::Launched:
        if (Data.bRestartAfterBuild)
        {
            Editor.GetApplication().RequestExit(0);
            break;
        }
        SUI::Notify(EUINotify::Success, Data.Task->GetStatus());
        break;
    default:
        SUI::Notify(EUINotify::Success, Data.Task->GetStatus());
        break;
    }
    Data.bRestartAfterBuild = false;
}
