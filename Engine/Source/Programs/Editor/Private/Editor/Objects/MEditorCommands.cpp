#include "Editor/Objects/MEditor.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/Builds/Libraries/LEditorBuildsLibrary.h"
#include "Editor/CommandBar/Tools/MCommandBarTool.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LConsoleLinesLibrary.h"
#include "Editor/Common/Libraries/LEditorStateLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"
#include "Editor/SceneDialogs/Libraries/LSceneDialogsLibrary.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "ProjectBuild/Libraries/LProjectCodeLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Types/FWorldAssetTypes.h"

/** When the commands of a running game work, for the one who tries them without a game */
static constexpr FStringView WhilePlaying = "while the game plays";

void MEditor::RegisterCommands()
{
    AuthoringContext = MakeAuthoringContext();
    LAuthoringCommandsLibrary::RegisterAll(*Commands, AuthoringContext);
    RegisterEditCommands();
    LEditorStateLibrary::RegisterCommand(*this, *Commands);
    LConsoleLinesLibrary::RegisterCommands(*this, *Commands);
    LSelectionCommandsLibrary::Register(*this, *Commands);
    RegisterPlayCommands();
    RegisterRunCommands();
    RegisterProjectCommands();
    RegisterRestartCommands();
    RegisterAssetCommands();
    RegisterWindowCommands();
    RegisterModeCommands();
    RegisterConsoleCommands();
}

void MEditor::RegisterEditCommands()
{
    // Undo and redo, which the play world does not have
    FCommandDesc UndoCommand("edit.undo", "Undo");
    UndoCommand.Category = "Edit";
    UndoCommand.Description = "Takes back the last change to the edit world.";
    UndoCommand.Shortcut = "Ctrl Z";
    UndoCommand.Inputs = {FCommandInput::MakeOptional(
        "title", "text", "Only if the last change has this title, so that nobody else's change is taken back")};
    UndoCommand.RunsWhen = "while the game is stopped and there is a change to take back";
    UndoCommand.CanRun = [this]()
    {
        return CanEdit() && GetTransactions().CanUndo();
    };
    UndoCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunUndo(Arguments);
    };
    Commands->Register(MoveTemp(UndoCommand));

    FCommandDesc RedoCommand("edit.redo", "Redo");
    RedoCommand.Category = "Edit";
    RedoCommand.Description = "Makes the last change that was undone again.";
    RedoCommand.Shortcut = "Ctrl Y";
    RedoCommand.RunsWhen = "while the game is stopped and a change was just taken back";
    RedoCommand.CanRun = [this]()
    {
        return CanEdit() && GetTransactions().CanRedo();
    };
    RedoCommand.Run = [this](const FCommandArguments&)
    {
        return RunRedo();
    };
    Commands->Register(MoveTemp(RedoCommand));

    FCommandDesc HistoryCommand("edit.history", "Undo History");
    HistoryCommand.Category = "Edit";
    HistoryCommand.Description = "Shows every change of the document in front, to go back to one.";
    HistoryCommand.Shortcut = "Ctrl H";
    HistoryCommand.Run = [this](const FCommandArguments&)
    {
        Application->GetUI().FocusPanel(FEditorPanels::History);
        return FCommandResult();
    };
    Commands->Register(MoveTemp(HistoryCommand));

    FCommandDesc BarCommand("bar.open", "Search or Run");
    BarCommand.Category = "Edit";
    BarCommand.Description = "Opens the command bar, which finds assets, commands, settings, panels and entities.";
    BarCommand.Inputs.Add(FCommandInput::MakeOptional("search", "text", "What to search for, such as \"@Crate\""));
    BarCommand.Run = [this](const FCommandArguments& Arguments)
    {
        GetTool<MCommandBarTool>().Open(Arguments.GetArgumentOr("search", ""));
        return FCommandResult();
    };
    Commands->Register(MoveTemp(BarCommand));
}

TResult<FCommandResult> MEditor::RunUndo(const FCommandArguments& Arguments)
{
    const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount() - 1).Title;
    if (const FString* const Expected = Arguments.FindArgument("title"); Expected != nullptr && *Expected != Title)
    {
        return MakeError("The last change is '{}', not '{}'.", Title, *Expected);
    }
    ENGINE_RETURN_IF_ERROR(GetTransactions().Undo());

    // What shows a file that came back reads it again at once, so the next change does not bring the undone value back
    Application->GetSubsystem<MAssetRegistry>().PollSoon();
    return FCommandResult(FString::Format("Undid {}.", Title));
}

TResult<FCommandResult> MEditor::RunRedo()
{
    const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount()).Title;
    ENGINE_RETURN_IF_ERROR(GetTransactions().Redo());
    Application->GetSubsystem<MAssetRegistry>().PollSoon();
    return FCommandResult(FString::Format("Redid {}.", Title));
}

void MEditor::RegisterPlayCommands()
{
    FCommandDesc PlayCommand("play.start", "Play in Viewport");
    PlayCommand.Category = "Play";
    PlayCommand.Description =
        "Runs the game in the viewport, in a world of its own. The edit world stays as it is.";
    PlayCommand.Shortcut = "Alt P";
    PlayCommand.Inputs.Add(
        FCommandInput::MakeOptional("simulate", "bool", "Run the world without giving the game its controls"));
    PlayCommand.RunsWhen = "while the game is stopped";
    PlayCommand.Inputs.Add(FCommandInput::MakeOptional("here", "bool", "Start the player in the middle of the view"));
    PlayCommand.CanRun = [this]()
    {
        return CanEdit();
    };
    PlayCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunPlay(Arguments);
    };
    Commands->Register(MoveTemp(PlayCommand));

    FCommandDesc EjectCommand("play.eject", "Free the View");
    EjectCommand.Category = "Play";
    EjectCommand.Description = "While playing, leaves the game camera to look around; again to return.";
    EjectCommand.Shortcut = "F8";
    EjectCommand.CanRun = [this]()
    {
        return IsPlaying();
    };
    EjectCommand.RunsWhen = FString(WhilePlaying);
    EjectCommand.Run = [this](const FCommandArguments&)
    {
        return RunEject();
    };
    Commands->Register(MoveTemp(EjectCommand));

    FCommandDesc FreeMouseCommand("play.freeMouse", "Free the Mouse");
    FreeMouseCommand.Category = "Play";
    FreeMouseCommand.Description = "While playing, lets go of the mouse so the editor's buttons can be clicked; a click on the game takes it back.";
    FreeMouseCommand.Shortcut = "Shift F1";
    FreeMouseCommand.CanRun = [this]()
    {
        return IsPlaying();
    };
    FreeMouseCommand.RunsWhen = FString(WhilePlaying);
    FreeMouseCommand.Run = [this](const FCommandArguments&)
    {
        SInputSubsystem& Input = Application->GetSubsystem<SInputSubsystem>();
        Input.SetMouseFreed(!Input.IsMouseFreed());
        return FCommandResult(Input.IsMouseFreed() ? FString("The mouse is free; click the game to give it back.")
                                                   : FString("The game has the mouse again."));
    };
    Commands->Register(MoveTemp(FreeMouseCommand));

    FCommandDesc TimeScaleCommand("play.timeScale", "Set Game Speed");
    TimeScaleCommand.Category = "Play";
    TimeScaleCommand.Description = "0.5 is half speed. Resets when the editor closes.";
    TimeScaleCommand.Inputs.Add(FCommandInput::MakeRequired("scale", "number", "From 0 to 10"));
    TimeScaleCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunTimeScale(Arguments);
    };
    Commands->Register(MoveTemp(TimeScaleCommand));
}

TResult<FCommandResult> MEditor::RunPlay(const FCommandArguments& Arguments)
{
    const bool bSimulate = Arguments.IsOn("simulate");
    Play(bSimulate, Arguments.IsOn("here") ? TOptional<FVector>(GetViewCenter()) : TOptional<FVector>());
    return FCommandResult(FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName));
}

TResult<FCommandResult> MEditor::RunEject()
{
    SetEjected(!bEjected);
    return FCommandResult(bEjected ? FString("The view is free, and the game's controls are muted.")
                                   : FString("The game has its view and controls back."));
}

TResult<FCommandResult> MEditor::RunTimeScale(const FCommandArguments& Arguments)
{
    const FString& Typed = Arguments.GetArgument("scale");
    const TOptional<double> Scale = Typed.ToDouble();
    if (!Scale.IsSet() || Scale.GetValue() < 0.0 || Scale.GetValue() > 10.0)
    {
        return MakeError("The game speed must be a number from 0 to 10, not '{}'.", Typed);
    }
    SetTimeScale(static_cast<float>(Scale.GetValue()));
    return FCommandResult(FString::Format("Game speed {}.", GetTimeScale()));
}

void MEditor::RegisterRunCommands()
{
    const auto IsInPlay = [this]()
    {
        return IsPlaying();
    };

    FCommandDesc PauseCommand("play.pause", "Pause");
    PauseCommand.Category = "Play";
    PauseCommand.Description = "Pauses the game, or lets it run again.";
    PauseCommand.Inputs = {FCommandInput::MakeOptional("on", "bool", "Whether it is paused then; left out, the other way than now")};
    PauseCommand.CanRun = IsInPlay;
    PauseCommand.RunsWhen = FString(WhilePlaying);
    PauseCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunPause(Arguments);
    };
    Commands->Register(MoveTemp(PauseCommand));

    FCommandDesc StepCommand("play.step", "Step One Frame");
    StepCommand.Category = "Play";
    StepCommand.Description = "While paused, runs the game for one fixed step, or for as many as --frames says.";
    StepCommand.Inputs = {FCommandInput::MakeOptional("frames", "number", "How many fixed steps, up to 36000; left out: 1")};
    StepCommand.CanRun = [this]()
    {
        return IsPlaying() && bPaused;
    };
    StepCommand.RunsWhen = "while the game is paused";
    StepCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunStep(Arguments);
    };
    Commands->Register(MoveTemp(StepCommand));

    FCommandDesc StopCommand("play.stop", "Stop");
    StopCommand.Category = "Play";
    StopCommand.Description =
        "Ends the game or the prefab's simulation and throws the play world away; the edit world shows again.";
    StopCommand.Shortcut = "Esc";
    StopCommand.CanRun = IsInPlay;
    StopCommand.RunsWhen = FString(WhilePlaying);
    StopCommand.Run = [this](const FCommandArguments&)
    {
        Stop();
        return FCommandResult("Stopped.");
    };
    Commands->Register(MoveTemp(StopCommand));

    FCommandDesc SimulateCommand("prefab.simulate", "Simulate Prefab");
    SimulateCommand.Category = "Play";
    SimulateCommand.Description = "Runs a copy of the open prefab in the play world, with its physics, flipbooks and "
                                  "behaviors but no game. Stop throws the copy away.";
    SimulateCommand.RunsWhen = "while a prefab is in front and the game is stopped";
    SimulateCommand.CanRun = [this]()
    {
        return CanEdit() && ActiveDocument > 0;
    };
    SimulateCommand.Run = [this](const FCommandArguments&)
    {
        return RunSimulatePrefab();
    };
    Commands->Register(MoveTemp(SimulateCommand));
}

TResult<FCommandResult> MEditor::RunPause(const FCommandArguments& Arguments)
{
    if (Arguments.FindArgument("on") == nullptr || Arguments.IsOn("on") != bPaused)
    {
        TogglePause();
    }
    return FCommandResult(bPaused ? FString("Paused.") : FString("Running."));
}

TResult<FCommandResult> MEditor::RunSimulatePrefab()
{
    SimulatePrefab();
    return FCommandResult(FString::Format("Simulating {}.", GetActiveFile().GetName()));
}

void MEditor::RegisterProjectCommands()
{
    FCommandDesc StartupCommand("scene.setStartup", "Set as Startup Scene");
    StartupCommand.Category = "Scene";
    StartupCommand.Description =
        "Makes the open scene the one the game starts in and the editor opens, in the project file.";
    StartupCommand.RunsWhen = "once the scene is saved";
    StartupCommand.CanRun = [this]()
    {
        return !GetSceneDocument().IsUntitled();
    };
    StartupCommand.Run = [this](const FCommandArguments&)
    {
        return SetStartupScene();
    };
    Commands->Register(MoveTemp(StartupCommand));
}

void MEditor::RegisterRestartCommands()
{
    FCommandDesc RestartCommand("editor.restart", "Save and Restart Editor");
    RestartCommand.Category = "Build";
    RestartCommand.Description = "Saves all, then reopens your scene, tabs and selection.";
    RestartCommand.RunsWhen = "while the game is stopped";
    RestartCommand.CanRun = [this]()
    {
        return CanEdit();
    };
    RestartCommand.Run = [this](const FCommandArguments&)
    {
        return Restart(false);
    };
    Commands->Register(MoveTemp(RestartCommand));

    FCommandDesc RebuildCommand("editor.rebuildRestart", "Build Code and Restart Editor");
    RebuildCommand.Category = "Build";
    RebuildCommand.Description = "Saves all, builds your C++ (can take minutes), reopens your scene and tabs.";
    RebuildCommand.Shortcut = "Ctrl Alt R";
    RebuildCommand.RunsWhen = "while the game is stopped and no build runs";
    RebuildCommand.CanRun = [this]()
    {
        return CanEdit() && !LEditorBuildsLibrary::IsBuilding(*this);
    };
    RebuildCommand.Run = [this](const FCommandArguments&)
    {
        return Restart(true);
    };
    Commands->Register(MoveTemp(RebuildCommand));

    FCommandDesc CodeCommand("editor.addCode", "Add C++ Code and Restart");
    CodeCommand.Category = "Build";
    CodeCommand.Description = "Saves all, adds a Source module, builds the editor (a few minutes), restarts.";
    CodeCommand.RunsWhen = "while the game is stopped and no build runs";
    CodeCommand.CanRun = [this]()
    {
        return CanEdit() && !LEditorBuildsLibrary::IsBuilding(*this);
    };
    CodeCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(SaveBeforeRestart());
        ENGINE_RETURN_IF_ERROR(LProjectsLibrary::AddCode(LPathLibrary::GetDirectory(GetProjectFile()), ProjectName, ENGINE_DIRECTORY));
        return Restart(true);
    };
    Commands->Register(MoveTemp(CodeCommand));

    // Writes the solution in the background, then hands it to the code editor
    FCommandDesc OpenCodeCommand("editor.openCode", "Open Code in IDE");
    OpenCodeCommand.Category = "Build";
    OpenCodeCommand.Description = "Writes the solution, then opens it in the code editor picked in Settings > Editor.";
    OpenCodeCommand.RunsWhen = "in a project with C++ code";
    OpenCodeCommand.CanRun = [this]()
    {
        return LProjectsLibrary::HasCode(LPathLibrary::GetDirectory(GetProjectFile()));
    };
    OpenCodeCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        TResult<TUniquePtr<MProjectBuildTask>> Started = LProjectCodeLibrary::Start(ENGINE_DIRECTORY, GetProjectFile());
        ENGINE_RETURN_IF_ERROR(Started);
        const TSharedPtr<TUniquePtr<MProjectBuildTask>> Writing = MakeShared<TUniquePtr<MProjectBuildTask>>(Started.StealValue());
        FEditorTask Task;
        Task.Text = FString::Format("Writing the solution of {}", ProjectName);
        Task.Update = [this, Writing, File = GetProjectFile()](FEditorTask& Shown)
        {
            MProjectBuildTask& Build = **Writing;
            Build.Update();
            if (Build.IsBuilding())
            {
                return true;
            }
            if (Build.GetState() != EBuildState::Succeeded)
            {
                Shown.Error = Build.GetStatus();
                return false;
            }
            const TResult<FString> Opened = LProjectCodeLibrary::Open(Application->GetSubsystem<MSettingRegistry>(), File);
            if (Opened.IsError())
            {
                Shown.Error = Opened.GetError().Message;
                return false;
            }
            LUILibrary::Notify(EUINotify::Success, Opened.GetValue());
            return false;
        };
        Task.Cancel = [Writing]()
        {
            (*Writing)->Cancel();
        };
        LEditorTasksLibrary::Start(*this, MoveTemp(Task));
        return FCommandResult(FString::Format("Writing the solution of {}...", ProjectName));
    };
    Commands->Register(MoveTemp(OpenCodeCommand));
}

FAssetId MEditor::FindViewedAsset() const
{
    const MAssetTabsTool* const AssetTabs = FindTool<MAssetTabsTool>();
    return AssetTabs != nullptr ? AssetTabs->FindViewed() : FAssetId();
}

FAssetId MEditor::GetBrowsedAsset() const
{
    const MContentBrowserTool* const ContentBrowser = FindTool<MContentBrowserTool>();
    return ContentBrowser != nullptr ? ContentBrowser->GetSelected() : FAssetId();
}

bool MEditor::IsBrowsed(FAssetId Id) const
{
    const MContentBrowserTool* const ContentBrowser = FindTool<MContentBrowserTool>();
    return ContentBrowser != nullptr && ContentBrowser->IsSelected(Id);
}

const FAssetEntry* MEditor::FindDocumentAsset(const MSceneDocument& File) const
{
    return File.GetAssetId().IsValid() ? Application->GetSubsystem<MAssetRegistry>().FindAsset(File.GetAssetId()) : nullptr;
}

TResult<FAssetId> MEditor::FindBrowseTarget() const
{
    if (const FAssetId Viewed = FindViewedAsset(); Viewed.IsValid())
    {
        return Viewed;
    }
    const MSceneDocument& Active = GetActiveFile();
    if (!GetSelection().IsValid() && Active.IsPrefab())
    {
        if (!Active.GetAssetId().IsValid())
        {
            return MakeError("{} is not imported yet; try again in a moment.", Active.GetName());
        }
        return Active.GetAssetId();
    }
    return LAssetPlacementLibrary::FindAssetOf(GetApplication(), GetSelection());
}

void MEditor::RegisterAssetCommands()
{
    FCommandDesc ToggleCommand("content.toggle", "Content Browser");
    ToggleCommand.Category = "View";
    ToggleCommand.Description =
        "Opens the Content Browser and brings it to the front, or closes it when it is in front already.";
    ToggleCommand.Shortcut = "Ctrl Space";
    ToggleCommand.Run = [this](const FCommandArguments&)
    {
        return RunToggleContent();
    };
    Commands->Register(MoveTemp(ToggleCommand));

    FCommandDesc OpenCommand("asset.open", "Open");
    OpenCommand.Category = "Asset";
    OpenCommand.Description = "Opens an asset where it is edited: a scene in place of the open one, a prefab in a tab of "
                              "its own, and so anything else.";
    OpenCommand.Inputs.Add(FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Meshes/Rover, or its id"));
    OpenCommand.Inputs.Add(
        FCommandInput::MakeOptional("discard", "bool", "Leave the scene even with unsaved changes"));
    OpenCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunOpenAsset(Arguments);
    };
    Commands->Register(MoveTemp(OpenCommand));

    FCommandDesc BrowseCommand("content.browse", "Show in Content Browser");
    BrowseCommand.Category = "Asset";
    BrowseCommand.Description =
        "Shows an asset in the Content Browser, selected: the asset whose tab is in front, else the selected "
        "entity's, else the open prefab's.";
    BrowseCommand.Shortcut = "Ctrl B";
    BrowseCommand.Inputs.Add(FCommandInput::MakeOptional("asset", "asset",
        "The asset's name, its path in Content such as Meshes/Rover, or its id; left out, the one in front"));
    BrowseCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunBrowse(Arguments);
    };
    Commands->Register(MoveTemp(BrowseCommand));

    FCommandDesc CopyIdCommand("asset.copyid", "Copy Asset Id");
    CopyIdCommand.Category = "Asset";
    CopyIdCommand.Description =
        "Puts an asset's id on the clipboard: the asset given, or the one selected in the Content Browser.";
    CopyIdCommand.Inputs.Add(FCommandInput::MakeOptional(
        "asset", "asset", "The asset's name, its path in Content, or its id; left out, the selected one"));
    CopyIdCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunCopyAssetId(Arguments);
    };
    Commands->Register(MoveTemp(CopyIdCommand));
}

TResult<FCommandResult> MEditor::RunToggleContent()
{
    MUIContext& UI = Application->GetUI();
    if (UI.IsPanelShown(FEditorPanels::ContentBrowser))
    {
        UI.GetPanels().SetOpen(FEditorPanels::ContentBrowser, false);
    }
    else
    {
        UI.FocusPanel(FEditorPanels::ContentBrowser);
    }
    return FCommandResult();
}

TResult<FCommandResult> MEditor::RunOpenAsset(const FCommandArguments& Arguments)
{
    const TResult<FAssetEntry> Entry = Application->GetSubsystem<MAssetRegistry>().Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Id = Entry->Id.ToString();
    GetTool<MCommandBarTool>().NoteOpened(Entry->Id);
    if (Entry->Type != FWorldAssetTypes::Scene && Entry->Type != FWorldAssetTypes::Prefab)
    {
        return Commands->Run("asset.view", FCommandArguments().SetArgument("asset", Id), EChangeSource::Editor);
    }

    // Scenes and prefabs open where they are edited, which play cannot share
    if (IsPlaying())
    {
        return MakeError("Stop playing to open {}.", MAssetRegistry::GetDisplayName(*Entry));
    }
    if (Entry->Type == FWorldAssetTypes::Prefab)
    {
        return Commands->Run("prefab.edit", FCommandArguments().SetArgument("prefab", Id), EChangeSource::Editor);
    }
    if (Arguments.IsOn("discard"))
    {
        return Commands->Run(
            "scene.open", FCommandArguments().SetArgument("scene", Id).SetArgument("discard", "true"), EChangeSource::Editor);
    }
    ENGINE_RETURN_IF_ERROR(LSceneDialogsLibrary::Open(*this, Id));

    // With a person there, a question about unsaved changes may show first
    return IsUnattended() ? FCommandResult(FString::Format("Opened {}.", MAssetRegistry::GetDisplayName(*Entry))) : FCommandResult();
}

TResult<FCommandResult> MEditor::RunBrowse(const FCommandArguments& Arguments)
{
    FString Asset;
    if (const FString* const Named = Arguments.FindArgument("asset"))
    {
        Asset = *Named;
    }
    else
    {
        const TResult<FAssetId> Target = FindBrowseTarget();
        ENGINE_RETURN_IF_ERROR(Target);
        Asset = Target->ToString();
    }
    const TResult<FAssetEntry> Entry = Application->GetSubsystem<MAssetRegistry>().Resolve(Asset);
    ENGINE_RETURN_IF_ERROR(Entry);
    Application->GetUI().FocusPanel(FEditorPanels::ContentBrowser);
    GetTool<MContentBrowserTool>().BrowseTo(Entry->Id);
    return FCommandResult(FString::Format("Showing {} in the Content Browser.", MAssetRegistry::GetDisplayName(*Entry)));
}

TResult<FCommandResult> MEditor::RunCopyAssetId(const FCommandArguments& Arguments)
{
    FAssetId Id = GetBrowsedAsset();
    if (const FString* const Asset = Arguments.FindArgument("asset"))
    {
        const TResult<FAssetEntry> Entry = Application->GetSubsystem<MAssetRegistry>().Resolve(*Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        Id = Entry->Id;
    }
    if (!Id.IsValid())
    {
        return MakeError("Select an asset in the Content Browser, or give --asset.");
    }
    LUILibrary::CopyToClipboard(Id.ToString());
    return FCommandResult("Copied the asset's id.");
}

void MEditor::RegisterWindowCommands()
{
    FCommandDesc PanelCommand("panel.show", "Show Panel");
    PanelCommand.Category = "View";
    PanelCommand.Description = "Opens a panel and brings it to the front; --dock puts it in a dock, such as Bottom, or Floating.";
    PanelCommand.Inputs.Add(FCommandInput::MakeRequired("panel", "panel id", ""));
    PanelCommand.Inputs.Add(FCommandInput::MakeOptional("dock", "dock", "Where it goes: Left, Right, RightTop, RightBottom, Bottom, Center or Floating"));
    PanelCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunShowPanel(Arguments);
    };
    Commands->Register(MoveTemp(PanelCommand));

    FCommandDesc LayoutCommand("layout.check", "Check Layout Presets");
    LayoutCommand.Category = "View";
    LayoutCommand.Description = "Fails when one of the editor's layout presets names a panel that no panel has; other "
                                "programs' presets are not checked.";
    LayoutCommand.bReadsOnly = true;
    LayoutCommand.Run = [this](const FCommandArguments&)
    {
        return RunCheckLayouts();
    };
    Commands->Register(MoveTemp(LayoutCommand));

    FCommandDesc CloseCommand("file.close", "Close Tab");
    CloseCommand.Category = "File";
    CloseCommand.Description =
        "Closes the tab in front: an asset's, or a prefab's after asking when it has unsaved changes. The scene's tab stays.";
    CloseCommand.Shortcut = "Ctrl W";
    CloseCommand.RunsWhen = "while an asset or a prefab is in front";
    CloseCommand.CanRun = [this]()
    {
        return GetTool<MAssetTabsTool>().FindActive().IsValid() || (CanEdit() && ActiveDocument > 0);
    };
    CloseCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        MAssetTabsTool& AssetTabs = GetTool<MAssetTabsTool>();
        if (const FAssetId Active = AssetTabs.FindActive(); Active.IsValid())
        {
            AssetTabs.Close(Active);
            return FCommandResult();
        }
        ENGINE_RETURN_IF_ERROR(LSceneDialogsLibrary::CloseTab(*this, ActiveDocument));
        return FCommandResult();
    };
    Commands->Register(MoveTemp(CloseCommand));

    FCommandDesc NextCommand("view.nextTab", "Next Tab");
    NextCommand.Category = "View";
    NextCommand.Description = "Shows the next open tab: the scene, the prefabs, then the other assets.";
    NextCommand.Shortcut = "Ctrl Tab";
    NextCommand.RunsWhen = "while several tabs are open and the game is stopped";
    NextCommand.CanRun = [this]()
    {
        return CanEdit() && Documents.Num() + GetTool<MAssetTabsTool>().GetOpen().Num() > 1;
    };
    NextCommand.Run = [this](const FCommandArguments&)
    {
        return RunNextTab();
    };
    Commands->Register(MoveTemp(NextCommand));

    FCommandDesc QuitCommand("file.quit", "Quit");
    QuitCommand.Category = "File";
    QuitCommand.Description = "Closes the editor.";
    QuitCommand.Shortcut = "Ctrl Q";
    QuitCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(LSceneDialogsLibrary::Quit(*this));
        return FCommandResult();
    };
    Commands->Register(MoveTemp(QuitCommand));
}

TResult<FCommandResult> MEditor::RunNextTab()
{
    // The documents come first, then the other assets in the order they were opened
    MAssetTabsTool& AssetTabs = GetTool<MAssetTabsTool>();
    const TArray<FAssetId> Assets = AssetTabs.GetOpen();
    const int32 Asset = Assets.Find(AssetTabs.FindActive());
    const int32 Next = ((Asset != IndexNone ? Documents.Num() + Asset : ActiveDocument) + 1) % (Documents.Num() + Assets.Num());
    if (Next >= Documents.Num())
    {
        return AssetTabs.Open(Assets[Next - Documents.Num()].ToString());
    }
    ActivateDocument(Next);
    Application->GetUI().FocusPanel(FEditorPanels::Viewport);
    return FCommandResult(FString::Format("Showing {}.", GetActiveFile().GetName()));
}

TResult<FCommandResult> MEditor::RunShowPanel(const FCommandArguments& Arguments)
{
    const FString& Id = Arguments.GetArgument("panel");
    MUIContext& UI = Application->GetUI();
    if (UI.GetPanels().FindDesc(FName::FromRuntime(Id)) == nullptr)
    {
        return MakeError("No panel has the id '{}'. The Window menu lists the panels.", Id);
    }
    if (const FString* const DockName = Arguments.FindArgument("dock"); DockName != nullptr && !DockName->IsEmpty())
    {
        const TOptional<EUIDock> Dock = LUILayoutsLibrary::FindDock(*DockName);
        if (!Dock.IsSet())
        {
            return MakeError("'{}' is no dock. Write Left, Right, RightTop, RightBottom, Bottom, Center or Floating.", *DockName);
        }
        UI.MovePanel(FName::FromRuntime(Id), Dock.GetValue());
    }
    UI.FocusPanel(FName::FromRuntime(Id));
    return FCommandResult(FString::Format("Showed {}.", Id));
}

TResult<FCommandResult> MEditor::RunCheckLayouts()
{
    const MUIPanelRegistry& Panels = Application->GetUI().GetPanels();
    const TArray<FString> Names = LUILayoutsLibrary::GetNames("");
    TArray<FString> Unknown;
    for (const FString& Name : Names)
    {
        const TResult<FUILayout> Layout = LUILayoutsLibrary::FindLayout(Name, "");
        ENGINE_RETURN_IF_ERROR(Layout);
        for (const FString& Id : LUILayoutsLibrary::GetPanelIds(Layout.GetValue()))
        {
            if (Panels.FindDesc(FName::FromRuntime(Id)) == nullptr)
            {
                Unknown.Add(FString::Format("{} in {}", Id, Name));
            }
        }
    }
    if (!Unknown.IsEmpty())
    {
        return MakeError("No panel has these ids: {}.", FString::Join(Unknown, ", "));
    }
    return FCommandResult(
        FString::Format("Every panel that the presets {} name is registered.", FString::Join(Names, ", ")));
}

void MEditor::RegisterConsoleCommands()
{
    // Each command also runs from the console, by its id, as the palette shows it
    MConsole& Console = Application->GetConsole();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        const FString Id = Command.Id;
        FConsoleCommandDesc ConsoleCommand;
        ConsoleCommand.Name = Id;
        ConsoleCommand.Arguments = MCommandRegistry::GetUsage(Command).Mid(Id.Len()).TrimStartAndEnd();
        ConsoleCommand.Description = Command.Title;
        ConsoleCommand.Run = [this, Id](MConsole& InConsole, TArrayView<const FString> Words)
        {
            RunFromConsole(InConsole, Id, Words);
        };
        Console.RegisterCommand(MoveTemp(ConsoleCommand));
        ConsoleCommands.Add(Id);
    }

    // The short word for entity.select
    FConsoleCommandDesc SelectCommand;
    SelectCommand.Name = "select";
    SelectCommand.Arguments = "<name>[, <name>...]";
    SelectCommand.Description =
        "Select entities of the shown world by name or # and number, separated by commas; the last one is the primary";
    SelectCommand.Run = [this](MConsole& InConsole, TArrayView<const FString> Words)
    {
        SelectFromConsole(InConsole, Words);
    };
    Console.RegisterCommand(MoveTemp(SelectCommand));
    ConsoleCommands.Add("select");
}

TResult<FCommandResult> MEditor::RunStep(const FCommandArguments& Arguments)
{
    static constexpr int32 MaxSteps = 36000;
    const TOptional<int32> Count = FString(Arguments.GetArgumentOr("frames", "1")).ToInt32();
    if (!Count.IsSet() || Count.GetValue() < 1 || Count.GetValue() > MaxSteps)
    {
        return MakeError("--frames takes a whole number from 1 to {}, not '{}'.", MaxSteps, Arguments.GetArgument("frames"));
    }
    if (Application->GetTimeScale() <= 0.0f)
    {
        return MakeError("The game's speed is 0, so no step comes. Choose another speed first.");
    }

    // Few at a time, so that no more run when nobody waits for them any longer
    FCommandResult Result;
    Result.Later = [this, Count = Count.GetValue(), Left = Count.GetValue()]() mutable -> TOptional<TResult<FCommandResult>>
    {
        if (!IsPlaying())
        {
            return TResult<FCommandResult>(MakeError("The game stopped before all steps ran."));
        }
        if (Application->GetWorldStepsLeft() > 0)
        {
            return {};
        }
        if (Left > 0)
        {
            const int32 Steps = LMathLibrary::Min(Left, 10);
            Application->StepWorld(Steps);
            Left -= Steps;
            return {};
        }
        return TResult<FCommandResult>(FCommandResult(FString::Format("The game ran {}.", FString::FormatCount(Count, "step", "steps"))));
    };
    return Result;
}

void MEditor::RunFromConsole(MConsole& Console, FStringView Id, TArrayView<const FString> Words)
{
    const FCommandDesc* const Command = Commands->FindCommand(Id);
    const TResult<FCommandArguments> Arguments =
        Command != nullptr ? FCommandArguments::Parse(Words, *Command) : TResult<FCommandArguments>(FCommandArguments());
    const TResult<FCommandResult> Result = Arguments.IsOk() ? Commands->Run(Id, *Arguments, EChangeSource::Console)
                                                            : TResult<FCommandResult>(Arguments.GetError());
    // A failed command prints as an error, which also fails its line in a command file
    if (Result.IsError())
    {
        Console.Print(Result.GetError().Message, EConsoleTone::Error);
        return;
    }
    Console.Follow(*Result);
    if (const FString Text = LCommandTablesLibrary::GetText(*Result); !Text.IsEmpty())
    {
        Console.Print(Text);
    }
}

void MEditor::SelectFromConsole(MConsole& Console, TArrayView<const FString> Words)
{
    const FString Names = FString::Join(Words, " ").TrimStartAndEnd();
    if (Names.IsEmpty())
    {
        Select(FEntity());
        Console.Print("select needs a name, such as select Ship, or several, such as select Rock, Ship.", EConsoleTone::Warning);
        return;
    }
    RunFromConsole(Console, "entity.select", Words);
}

void MEditor::RegisterShortcutSettings()
{
    // keys.entity.duplicate = "Ctrl D": files, the console and Project Settings can change it
    MSettingRegistry& Settings = Application->GetSubsystem<MSettingRegistry>();
    TArray<FString> Ids;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (!Command.Shortcut.IsEmpty())
        {
            Ids.Add(Command.Id);
        }
    }
    for (const FString& Id : Ids)
    {
        const FString Name = FString::Format("keys.{}", Id);
        const FCommandDesc* const Command = Commands->FindCommand(Id);
        FSettingDesc KeysSetting;
        KeysSetting.Name = Name;
        KeysSetting.Description =
            FString::Format("The keys of {}: modifiers then a key, such as Ctrl Shift D; empty for none", Command->Title);
        KeysSetting.Section = FString(ShortcutsSection);
        KeysSetting.bPreference = true;
        KeysSetting.OnChanged = [this, Id, Name]()
        {
            if (const TOptional<FSettingInfo> Info = Application->GetSubsystem<MSettingRegistry>().FindSetting(Name))
            {
                Commands->SetShortcut(Id, Info->Value);
            }
        };
        const TSetting<FString> Keys = Settings.Register<FString>(MoveTemp(KeysSetting), Command->Shortcut);
        Commands->SetShortcut(Id, Keys.Get());
        ShortcutSettings.Add(Name);
    }
}

void MEditor::RunShortcuts()
{
    // While the game has the keyboard, only the play and capture controls listen
    const bool bGameHasKeys = IsPlaying() && !LUILibrary::WantsKeyboard();
    const TArray<FString> Categories = bGameHasKeys ? TArray<FString>{"Play", "Capture"} : TArray<FString>();
    const FCommandDesc* const Command = LUILibrary::FindPressedCommand(*Commands, Categories);
    if (Command == nullptr)
    {
        return;
    }

    // Saving, opening and starting a scene go through their dialogs, which ask for what they need
    if (Command->Id == "file.saveAll")
    {
        LSceneDialogsLibrary::SaveAll(*this);
    }
    else if (Command->Id == "scene.open")
    {
        LSceneDialogsLibrary::ShowOpen(*this);
    }
    else if (Command->Id == "scene.new")
    {
        (void)LSceneDialogsLibrary::New(*this);
    }
    else
    {
        RunCommand(Command->Id);
    }
}
