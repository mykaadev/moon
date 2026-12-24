#include "Builds/Library/FEditorBuilds.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FShareSteps.h"
#include "Builds/MBuildsTool.h"
#include "Commands/MCommands.h"
#include "EditorSettings/Data/FEditorSettings.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "Platform/Library/FPlatformShell.h"
#include "ProblemsPanel/Library/FProblems.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"
#include "Scripts/Library/FEditorScripts.h"
#include "Settings/MSettings.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

void FEditorBuilds::RegisterCommands(MEditorTool& Tool, MEditor& Editor)
{
    const auto CanBuild = [&Editor]()
    {
        return !IsBuilding(Editor);
    };

    FCommandDesc RunCommand("build.run", "Build & Run Game");
    RunCommand.Category = "Build";
    RunCommand.Description = "Builds the game (can take minutes), then opens it in its own window.";
    RunCommand.Shortcut = "Ctrl F5";
    RunCommand.RunsWhen = "while no build runs";
    RunCommand.CanRun = CanBuild;
    RunCommand.Run = [&Editor](const MCommandArguments&)
    {
        return StartFromCommand(Editor, true);
    };
    Tool.RegisterCommand(MoveTemp(RunCommand));

    FCommandDesc BuildCommand("build.build", "Build");
    BuildCommand.Category = "Build";
    BuildCommand.Description = "Builds the game with the chosen configuration, without starting it.";
    BuildCommand.Shortcut = "Ctrl Shift B";
    BuildCommand.RunsWhen = "while no build runs";
    BuildCommand.CanRun = CanBuild;
    BuildCommand.Run = [&Editor](const MCommandArguments&)
    {
        return StartFromCommand(Editor, false);
    };
    Tool.RegisterCommand(MoveTemp(BuildCommand));

    FCommandDesc ShareCommand("build.share", "Zip Project");
    ShareCommand.Category = "Build";
    ShareCommand.Description = "Makes a folder and a zip of the game that you can send to a friend. Saves and checks everything first.";
    ShareCommand.Inputs = {FCommandInput::MakeOptional("force", "bool", "Share it even when the open scene has problems")};
    ShareCommand.RunsWhen = "while no build runs";
    ShareCommand.CanRun = CanBuild;
    ShareCommand.Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::ShareGame);
        ENGINE_RETURN_IF_ERROR(Share(Editor, Arguments.IsOn("force")));
        return FCommandResult(FString::Format("Making {} ready to share.", Editor.GetProjectName()));
    };
    Tool.RegisterCommand(MoveTemp(ShareCommand));

    FCommandDesc CancelCommand("build.cancel", "Cancel Build");
    CancelCommand.Category = "Build";
    CancelCommand.Description = "Stops the running build.";
    CancelCommand.RunsWhen = "while a build runs";
    CancelCommand.CanRun = [&Editor]()
    {
        return IsBuilding(Editor);
    };
    CancelCommand.Run = [&Editor](const MCommandArguments&)
    {
        Cancel(Editor);
        return FCommandResult("Canceled the build.");
    };
    Tool.RegisterCommand(MoveTemp(CancelCommand));
}

TResult<FCommandResult> FEditorBuilds::StartFromCommand(MEditor& Editor, bool bRun)
{
    ENGINE_RETURN_IF_ERROR(Start(Editor, bRun));
    return FCommandResult(FString::Format("Building {} ({}).", Editor.GetProjectName(), GetConfiguration(Editor)));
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

TResult<void> FEditorBuilds::Share(MEditor& Editor, bool bForce)
{
    if (IsBuilding(Editor))
    {
        return MakeError("A build is running already.");
    }
    FEditorBuildData& Data = GetData(Editor);
    const MApplication& Application = Editor.GetApplication();
    Data.ShareSteps = FShareSteps::Make();
    Data.ShareFix.Clear();
    Data.Errors.Clear();
    FShareSteps::Begin(Data.ShareSteps, FShareSteps::Check, Application.GetRunSeconds());
    const TResult<void> Checked = CheckShare(Editor, bForce, Data.ShareFix);
    if (Checked.IsError())
    {
        FShareSteps::End(Data.ShareSteps, EShareState::Failed, Checked.GetError().Message, Application.GetRunSeconds());
        return Checked;
    }
    FShareSteps::End(Data.ShareSteps, EShareState::Done, "Saved, and nothing is missing", Application.GetRunSeconds());
    TResult<TUniquePtr<MProjectBuildTask>> Started =
        MProjectBuildTask::Create(ENGINE_DIRECTORY, Editor.GetProjectFile(), "Shipping", EBuildTarget::Share);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Editor, Started.StealValue(), FString::Format("Making {} ready to share", Editor.GetProjectName()));
    return {};
}

TResult<void> FEditorBuilds::CheckShare(MEditor& Editor, bool bForce, FString& OutFix)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetCommands().RunLine("file.saveAll", EChangeSource::Editor));
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Project);
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (Assets.FindAsset(Project->StartupScene) == nullptr)
    {
        OutFix = "settings.open --section=Scenes";
        return MakeError("The game has no first scene. Choose one in Edit > Settings > Scenes & Startup, as Startup Scene.");
    }
    if (Project->Icon.IsValid() && Assets.FindAsset(Project->Icon) == nullptr)
    {
        OutFix = "settings.open --section=General";
        return MakeError("The icon of the game is missing. Choose another one in Edit > Settings > General.");
    }
    if (const int32 Problems = FProblems::Count(Editor); Problems > 0 && !bForce)
    {
        OutFix = FString::Format("panel.show --panel={}", FEditorPanels::Problems.GetText());
        return MakeError("The scene has {}. Fix them in Problems, or type build.share --force.", FString::FormatCount(Problems, "problem", "problems"));
    }
    return {};
}

TArray<FShareStep> FEditorBuilds::GetShareSteps(const MEditor& Editor)
{
    const FEditorBuildData& Data = GetData(Editor);
    return Data.ShareSteps.IsEmpty() ? FShareSteps::Make() : Data.ShareSteps;
}

const FString& FEditorBuilds::GetShareFix(const MEditor& Editor)
{
    return GetData(Editor).ShareFix;
}

TResult<void> FEditorBuilds::OpenShareFolder(const MEditor& Editor)
{
    return FPlatformShell::OpenFile(MProjectBuildTask::GetShareFolder(FPath::GetDirectory(Editor.GetProjectFile())));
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
    FEditorBuildData& Data = GetData(Editor);
    Data.Task->SetLaunchArguments({"-RestoreSession"});
    Data.bRestartAfterBuild = true;
    return {};
}

void FEditorBuilds::Take(MEditor& Editor, TUniquePtr<MProjectBuildTask> Started, FString Text)
{
    FEditorBuildData& Data = GetData(Editor);
    Data.Task = MoveTemp(Started);
    Data.Errors.SetNum(0);
    Data.bRestartAfterBuild = false;

    // The previous build has ended, so its task goes; the builds keep one task at a time
    FEditorTasks::Remove(Editor, Data.TaskId);

    // The build advances as a background task that shows its steps
    const MProjectBuildTask* const Build = Data.Task.Get();
    FEditorTask BuildTask;
    BuildTask.Text = MoveTemp(Text);
    BuildTask.Update = [&Editor, Build](FEditorTask& Task)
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
    };
    BuildTask.Cancel = [&Editor, Build]()
    {
        if (GetTask(Editor) == Build)
        {
            Cancel(Editor);
        }
    };
    Data.TaskId = FEditorTasks::Start(Editor, MoveTemp(BuildTask));
}

void FEditorBuilds::Cancel(MEditor& Editor)
{
    if (IsBuilding(Editor))
    {
        GetData(Editor).Task->Cancel();
    }
}

bool FEditorBuilds::IsBuilding(const MEditor& Editor)
{
    const FEditorBuildData& Data = GetData(Editor);
    return Data.Task.IsValid() && Data.Task->IsBuilding();
}

FEditorBuildData& FEditorBuilds::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MBuildsTool>().Data;
}

FString FEditorBuilds::GetConfiguration(const MEditor& Editor)
{
    const MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
    return FReflection::GetEnum<EBuildConfiguration>().Names[static_cast<int32>(Settings.GetSettings<FEditorSettings>().BuildConfiguration)];
}

const MProjectBuildTask* FEditorBuilds::GetTask(const MEditor& Editor)
{
    return GetData(Editor).Task.Get();
}

const TArray<FString>& FEditorBuilds::GetErrors(const MEditor& Editor)
{
    return GetData(Editor).Errors;
}

void FEditorBuilds::SetConfiguration(MEditor& Editor, FStringView Configuration)
{
    Editor.GetApplication().SetUserSetting("editor.BuildConfiguration", Configuration);
}

void FEditorBuilds::Update(MEditor& Editor)
{
    FEditorBuildData& Data = GetData(Editor);
    if (!Data.Task.IsValid())
    {
        return;
    }
    const bool bWasBuilding = Data.Task->IsBuilding();
    Data.Task->Update();
    const TArray<FString> Lines = Data.Task->TakeNewLines();
    ReadLines(Data.Errors, Lines);
    const double Now = Editor.GetApplication().GetRunSeconds();
    if (Data.Task->GetTarget() == EBuildTarget::Share)
    {
        for (const FString& Line : Lines)
        {
            FShareSteps::ReadLine(Data.ShareSteps, Line, Now);
        }
    }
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

void FEditorBuilds::NotifyShared(MEditor& Editor)
{
    FUINotifyAction Action;
    Action.Label = "Show Zip";
    Action.Run = [&Editor]()
    {
        if (const TResult<void> Opened = OpenShareFolder(Editor); Opened.IsError())
        {
            SUI::Notify(EUINotify::Error, Opened.GetError().Message);
        }
    };
    Editor.GetApplication().GetUI().Notify(EUINotify::Success, GetData(Editor).Task->GetStatus(), MoveTemp(Action));
}

void FEditorBuilds::Finish(MEditor& Editor)
{
    // A notice, the question about a failed build, or the end of this editor
    FEditorBuildData& Data = GetData(Editor);
    switch (Data.Task->GetState())
    {
    case EBuildState::Failed:
        if (Data.Task->GetTarget() == EBuildTarget::Share)
        {
            // Its window shows which step failed and why
            const FString Why = Data.Errors.IsEmpty() ? FString("The Output Log says why.") : Data.Errors[0];
            FShareSteps::End(Data.ShareSteps, EShareState::Failed, Why, Editor.GetApplication().GetRunSeconds());
            Data.ShareFix = "panel.show --panel=Debug.Output";
            break;
        }
        // A command file is not there to answer the question; its task prints the failure instead
        if (!FEditorScripts::IsRunning(Editor))
        {
            FMainWindow::ShowBuildFailed(Editor);
        }
        break;
    case EBuildState::Canceled:
        FShareSteps::End(Data.ShareSteps, EShareState::Failed, "Canceled", Editor.GetApplication().GetRunSeconds());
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
        if (Data.Task->GetTarget() == EBuildTarget::Share)
        {
            NotifyShared(Editor);
            break;
        }
        SUI::Notify(EUINotify::Success, Data.Task->GetStatus());
        break;
    }
    Data.bRestartAfterBuild = false;
}
