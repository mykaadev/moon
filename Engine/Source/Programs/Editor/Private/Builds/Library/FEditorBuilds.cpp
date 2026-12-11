#include "Builds/Library/FEditorBuilds.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Scripts/Library/FEditorScripts.h"
#include "Settings/MSettings.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/Widgets/SUI.h"

void FEditorBuilds::Register(MEditor& Editor)
{
    TArray<FString> Configurations;
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Configurations.Add(FString(Configuration));
    }
    Editor.GetBuildData().Configuration = Editor.GetApplication().Get<MSettings>().Register<FString>(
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
    Editor.GetApplication().Get<MSettings>().Unregister("editor.BuildConfiguration");
}

TResult<void> FEditorBuilds::Start(MEditor& Editor, bool bRun)
{
    if (IsBuilding(Editor))
    {
        return MakeError("A build is running already.");
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY,
        Editor.GetProjectFile(), GetConfiguration(Editor), bRun ? EBuildTarget::Game : EBuildTarget::None, true);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Editor, Started.StealValue(), FString::Format("Building {} ({})", Editor.GetProjectName(), GetConfiguration(Editor)));
    return {};
}

TResult<void> FEditorBuilds::StartEditor(MEditor& Editor, FStringView Configuration)
{
    if (IsBuilding(Editor))
    {
        return MakeError("A build is running already.");
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started =
        MProjectBuildTask::Create(ENGINE_DIRECTORY, Editor.GetProjectFile(), Configuration, EBuildTarget::Editor);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Editor, Started.StealValue(), FString::Format("Building the editor ({}) to restart", Configuration));
    FEditorBuildData& Data = Editor.GetBuildData();
    Data.Task->SetLaunchArguments({"-RestoreSession"});
    Data.bRestartAfterBuild = true;
    return {};
}

void FEditorBuilds::Take(MEditor& Editor, TUniquePtr<MProjectBuildTask> Started, FString Text)
{
    FEditorBuildData& Data = Editor.GetBuildData();
    Data.Task = MoveTemp(Started);
    Data.Errors.SetNum(0);
    Data.bRestartAfterBuild = false;

    // The build advances as a background task, which shows its steps and stops it, and ends when a newer build
    // replaces it
    const MProjectBuildTask* const Build = Data.Task.Get();
    FEditorTasks::Start(Editor.GetTaskData(), {
                                                  .Text = MoveTemp(Text),
                                                  .Update = [&Editor, Build](FEditorTask& Task)
    {
        if (GetTask(Editor) != Build)
        {
            return false;
        }
        Update(Editor);
        const FBuildSteps Steps = Build->GetSteps();
        Task.Done = Steps.Done;
        Task.Total = Steps.Total;
        if (Build->GetState() == EBuildState::Failed)
        {
            Task.Error = Build->GetStatus();
        }
        return Build->IsBuilding();
    },
                                                  .Cancel = [&Editor, Build]()
    {
        if (GetTask(Editor) == Build)
        {
            Cancel(Editor);
        }
    },
                                              });
}

void FEditorBuilds::Cancel(MEditor& Editor)
{
    if (IsBuilding(Editor))
    {
        Editor.GetBuildData().Task->Cancel();
    }
}

bool FEditorBuilds::IsBuilding(const MEditor& Editor)
{
    const FEditorBuildData& Data = Editor.GetBuildData();
    return Data.Task.IsValid() && Data.Task->IsBuilding();
}

FString FEditorBuilds::GetConfiguration(const MEditor& Editor)
{
    return Editor.GetBuildData().Configuration.Get();
}

const MProjectBuildTask* FEditorBuilds::GetTask(const MEditor& Editor)
{
    return Editor.GetBuildData().Task.Get();
}

const TArray<FString>& FEditorBuilds::GetErrors(const MEditor& Editor)
{
    return Editor.GetBuildData().Errors;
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
        // A command file is not there to answer the question; its task prints the failure instead
        if (!FEditorScripts::IsRunning(Editor))
        {
            FMainWindow::ShowBuildFailed(Editor);
        }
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
