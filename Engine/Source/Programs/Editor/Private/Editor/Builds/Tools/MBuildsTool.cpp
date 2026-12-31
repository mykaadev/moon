#include "Editor/Builds/Tools/MBuildsTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Builds/Libraries/LShareStepsLibrary.h"
#include "Editor/MainWindow/Tools/MMainWindowTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "Editor/Scripts/Tools/MScriptsTool.h"
#include "Editor/Tasks/Tools/MTasksTool.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

MBuildsTool::MBuildsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    RegisterCommands();
}

MBuildsTool::~MBuildsTool()
{
    // The background tasks outlive the builds, so the build's task leaves their list here
    if (Data.Task.IsValid() && Data.Task->IsBuilding())
    {
        Data.Task->Cancel();
    }
    Editor.GetTool<MTasksTool>().Remove(Data.TaskId);
    Data.Task.Reset();
}

void MBuildsTool::RegisterCommands()
{
    const auto CanBuild = [this]()
    {
        return !IsBuilding();
    };

    FCommandDesc RunCommand("build.run", "Build & Run Game");
    RunCommand.Category = "Build";
    RunCommand.Description = "Builds the game (can take minutes), then opens it in its own window.";
    RunCommand.Shortcut = "Ctrl F5";
    RunCommand.RunsWhen = "while no build runs";
    RunCommand.CanRun = CanBuild;
    RunCommand.Run = [this](const FCommandArguments&)
    {
        return StartFromCommand(true);
    };
    RegisterCommand(MoveTemp(RunCommand));

    FCommandDesc BuildCommand("build.build", "Build");
    BuildCommand.Category = "Build";
    BuildCommand.Description = "Builds the game with the chosen configuration, without starting it.";
    BuildCommand.Shortcut = "Ctrl Shift B";
    BuildCommand.RunsWhen = "while no build runs";
    BuildCommand.CanRun = CanBuild;
    BuildCommand.Run = [this](const FCommandArguments&)
    {
        return StartFromCommand(false);
    };
    RegisterCommand(MoveTemp(BuildCommand));

    FCommandDesc ShareCommand("build.share", "Zip Project");
    ShareCommand.Category = "Build";
    ShareCommand.Description = "Makes a folder and a zip of the game that you can send to a friend. Saves and checks everything first.";
    ShareCommand.Inputs = {FCommandInput::MakeOptional("force", "bool", "Share it even when the open scene has problems")};
    ShareCommand.RunsWhen = "while no build runs";
    ShareCommand.CanRun = CanBuild;
    ShareCommand.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::ShareGame);
        ENGINE_RETURN_IF_ERROR(Share(Arguments.IsOn("force")));
        return FCommandResult(FString::Format("Making {} ready to share.", Editor.GetProjectTitle()));
    };
    RegisterCommand(MoveTemp(ShareCommand));

    FCommandDesc CancelCommand("build.cancel", "Cancel Build");
    CancelCommand.Category = "Build";
    CancelCommand.Description = "Stops the running build.";
    CancelCommand.RunsWhen = "while a build runs";
    CancelCommand.CanRun = [this]()
    {
        return IsBuilding();
    };
    CancelCommand.Run = [this](const FCommandArguments&)
    {
        Cancel();
        return FCommandResult("Canceled the build.");
    };
    RegisterCommand(MoveTemp(CancelCommand));
}

TResult<FCommandResult> MBuildsTool::StartFromCommand(bool bRun)
{
    ENGINE_RETURN_IF_ERROR(Start(bRun));
    return FCommandResult(FString::Format("Building {} ({}).", Editor.GetProjectTitle(), GetConfiguration()));
}

TResult<void> MBuildsTool::Start(bool bRun)
{
    if (IsBuilding())
    {
        return MakeError("A build is running already.");
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY,
        Editor.GetProjectFile(), GetConfiguration(), bRun ? EBuildTarget::Game : EBuildTarget::None, true);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Started.StealValue(), FString::Format("Building {} ({})", Editor.GetProjectTitle(), GetConfiguration()));
    return {};
}

TResult<void> MBuildsTool::Share(bool bForce)
{
    if (IsBuilding())
    {
        return MakeError("A build is running already.");
    }
    const MApplication& Application = Editor.GetApplication();
    Data.ShareSteps = LShareStepsLibrary::Make();
    Data.ShareFix.Clear();
    Data.Errors.Clear();
    LShareStepsLibrary::Begin(Data.ShareSteps, LShareStepsLibrary::Check, Application.GetRunSeconds());
    const TResult<void> Checked = CheckShare(bForce, Data.ShareFix);
    if (Checked.IsError())
    {
        LShareStepsLibrary::End(Data.ShareSteps, EShareState::Failed, Checked.GetError().Message, Application.GetRunSeconds());
        return Checked;
    }
    LShareStepsLibrary::End(Data.ShareSteps, EShareState::Done, "Saved, and nothing is missing", Application.GetRunSeconds());
    TResult<TUniquePtr<MProjectBuildTask>> Started =
        MProjectBuildTask::Create(ENGINE_DIRECTORY, Editor.GetProjectFile(), "Shipping", EBuildTarget::Share);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Started.StealValue(), FString::Format("Making {} ready to share", Editor.GetProjectTitle()));
    return {};
}

TResult<void> MBuildsTool::CheckShare(bool bForce, FString& OutFix)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetCommands().RunLine("file.saveAll", EChangeSource::Editor));
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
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
    if (const int32 Problems = Editor.GetTool<MProblemsTool>().Count(); Problems > 0 && !bForce)
    {
        OutFix = FString::Format("panel.show --panel={}", FEditorPanels::Problems.GetText());
        return MakeError("The scene has {}. Fix them in Problems, or type build.share --force.", FString::FormatCount(Problems, "problem", "problems"));
    }
    return {};
}

TArray<FShareStep> MBuildsTool::GetShareSteps() const
{
    return Data.ShareSteps.IsEmpty() ? LShareStepsLibrary::Make() : Data.ShareSteps;
}

const FString& MBuildsTool::GetShareFix() const
{
    return Data.ShareFix;
}

TResult<void> MBuildsTool::OpenShareFolder() const
{
    return LPlatformShellLibrary::OpenFile(MProjectBuildTask::GetShareFolder(LPathLibrary::GetDirectory(Editor.GetProjectFile())));
}

TResult<void> MBuildsTool::StartEditor(FStringView Configuration)
{
    if (IsBuilding())
    {
        return MakeError("A build is running already.");
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started =
        MProjectBuildTask::Create(ENGINE_DIRECTORY, Editor.GetProjectFile(), Configuration, EBuildTarget::Editor);
    ENGINE_RETURN_IF_ERROR(Started);
    Take(Started.StealValue(), FString::Format("Building the editor ({}) to restart", Configuration));
    Data.Task->SetLaunchArguments({"-RestoreSession"});
    Data.bRestartAfterBuild = true;
    return {};
}

void MBuildsTool::Take(TUniquePtr<MProjectBuildTask> Started, FString Text)
{
    Data.Task = MoveTemp(Started);
    Data.Errors.SetNum(0);
    Data.bRestartAfterBuild = false;

    // The previous build has ended, so its task goes; the builds keep one task at a time
    Editor.GetTool<MTasksTool>().Remove(Data.TaskId);

    // The build advances as a background task that shows its steps
    const MProjectBuildTask* const Build = Data.Task.Get();
    FEditorTask BuildTask;
    BuildTask.Text = MoveTemp(Text);
    BuildTask.Update = [this, Build](FEditorTask& Task)
    {
        if (GetTask() != Build)
        {
            return false;
        }
        FollowBuild();
        const FBuildSteps Steps = Build->GetSteps();
        Task.Done = Steps.Done;
        Task.Total = Steps.Total;
        if (Build->GetState() == EBuildState::Failed)
        {
            Task.Error = Build->GetStatus();
        }
        return Build->IsBuilding();
    };
    BuildTask.Cancel = [this, Build]()
    {
        if (GetTask() == Build)
        {
            Cancel();
        }
    };
    Data.TaskId = Editor.GetTool<MTasksTool>().Start(MoveTemp(BuildTask));
}

void MBuildsTool::Cancel()
{
    if (IsBuilding())
    {
        Data.Task->Cancel();
    }
}

bool MBuildsTool::IsBuilding() const
{
    return Data.Task.IsValid() && Data.Task->IsBuilding();
}

FString MBuildsTool::GetConfiguration() const
{
    const MSettingRegistry& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>();
    return LReflectionLibrary::GetEnum<EBuildConfiguration>().Names[static_cast<int32>(Settings.GetSettings<FEditorSettings>().BuildConfiguration)];
}

const MProjectBuildTask* MBuildsTool::GetTask() const
{
    return Data.Task.Get();
}

const TArray<FString>& MBuildsTool::GetErrors() const
{
    return Data.Errors;
}

void MBuildsTool::SetConfiguration(FStringView Configuration)
{
    Editor.GetApplication().SetUserSetting("editor.BuildConfiguration", Configuration);
}

void MBuildsTool::FollowBuild()
{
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
            LShareStepsLibrary::ReadLine(Data.ShareSteps, Line, Now);
        }
    }
    if (bWasBuilding && !Data.Task->IsBuilding())
    {
        Finish();
    }
}

void MBuildsTool::ReadLines(TArray<FString>& Errors, TArrayView<const FString> Lines)
{
    for (const FString& Line : Lines)
    {
        if (Line.Contains("error:") || Line.Contains("Error ") || Line.StartsWith("FAILED"))
        {
            LLogLibrary::Error(LogBuild, "{}", Line);
            if (Errors.Num() < MaxErrors && Line.Contains("error:"))
            {
                Errors.Add(Line);
            }
        }
        else if (Line.Contains("warning:"))
        {
            LLogLibrary::Warning(LogBuild, "{}", Line);
        }
    }
}

void MBuildsTool::NotifyShared()
{
    FUINotifyAction Action;
    Action.Label = "Show Zip";
    Action.Run = [this]()
    {
        if (const TResult<void> Opened = OpenShareFolder(); Opened.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Opened.GetError().Message);
        }
    };
    Editor.GetApplication().GetUI().Notify(EUINotify::Success, Data.Task->GetStatus(), MoveTemp(Action));
}

void MBuildsTool::Finish()
{
    // A notice, the question about a failed build, or the end of this editor
    switch (Data.Task->GetState())
    {
    case EBuildState::Failed:
        if (Data.Task->GetTarget() == EBuildTarget::Share)
        {
            // Its window shows which step failed and why
            const FString Why = Data.Errors.IsEmpty() ? FString("The Output Log says why.") : Data.Errors[0];
            LShareStepsLibrary::End(Data.ShareSteps, EShareState::Failed, Why, Editor.GetApplication().GetRunSeconds());
            Data.ShareFix = "panel.show --panel=Debug.Output";
            break;
        }
        // A command file is not there to answer the question; its task prints the failure instead
        if (!Editor.GetTool<MScriptsTool>().IsRunning())
        {
            Editor.GetTool<MMainWindowTool>().ShowBuildFailed();
        }
        break;
    case EBuildState::Canceled:
        LShareStepsLibrary::End(Data.ShareSteps, EShareState::Failed, "Canceled", Editor.GetApplication().GetRunSeconds());
        break;
    case EBuildState::Launched:
        if (Data.bRestartAfterBuild)
        {
            Editor.GetApplication().RequestExit(0);
            break;
        }
        LUILibrary::Notify(EUINotify::Success, Data.Task->GetStatus());
        break;
    default:
        if (Data.Task->GetTarget() == EBuildTarget::Share)
        {
            NotifyShared();
            break;
        }
        LUILibrary::Notify(EUINotify::Success, Data.Task->GetStatus());
        break;
    }
    Data.bRestartAfterBuild = false;
}
