#include "Editor/Objects/MEditor.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/Builds/Tools/MBuildsTool.h"
#include "Editor/Common/Libraries/LEditorStateLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "Editor/Tasks/Tools/MTasksTool.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "ProjectBuild/Libraries/LProjectCodeLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

/** When the commands of a running game work, for the one who tries them without a game */
static constexpr FStringView WhilePlaying = "while the game plays";

void MEditor::RegisterCommands()
{
    AuthoringContext = MakeAuthoringContext();
    LAuthoringCommandsLibrary::RegisterAll(*Commands, AuthoringContext);
    RegisterEditCommands();
    LEditorStateLibrary::RegisterCommand(*this, *Commands);
    LSelectionCommandsLibrary::Register(*this, *Commands);
    RegisterPlayCommands();
    RegisterRunCommands();
    RegisterProjectCommands();
    RegisterRestartCommands();
    RegisterWindowCommands();
    RegisterModeCommands();
    RegisterConsoleCommands();
}

void MEditor::RegisterEditCommands()
{
    // Undo and redo, which the play world does not have
    FCommandDesc UndoCommand("edit.undo", "Undo");
    UndoCommand.Category = "Edit";
    UndoCommand.Description = "Takes back the last change in the tab in front: of the scene or prefab, or of the asset.";
    UndoCommand.Shortcut = "Ctrl Z";
    UndoCommand.Inputs = {FCommandInput::MakeOptional(
        "title", "text", "Only if the last change has this title, so that nobody else's change is taken back")};
    UndoCommand.RunsWhen = "while the game is stopped and there is a change to take back";
    UndoCommand.CanRun = [this]()
    {
        return CanEdit() && GetHistory().CanUndo();
    };
    UndoCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunUndo(Arguments);
    };
    Commands->Register(MoveTemp(UndoCommand));

    FCommandDesc RedoCommand("edit.redo", "Redo");
    RedoCommand.Category = "Edit";
    RedoCommand.Description = "Makes the change that was undone last in the tab in front again.";
    RedoCommand.Shortcut = "Ctrl Y";
    RedoCommand.RunsWhen = "while the game is stopped and a change was just taken back";
    RedoCommand.CanRun = [this]()
    {
        return CanEdit() && GetHistory().CanRedo();
    };
    RedoCommand.Run = [this](const FCommandArguments&)
    {
        return RunRedo();
    };
    Commands->Register(MoveTemp(RedoCommand));
}

TResult<FCommandResult> MEditor::RunUndo(const FCommandArguments& Arguments)
{
    MHistory& History = GetHistory();
    const FString Title = History.GetInfo(History.GetDoneCount() - 1).Title;
    if (const FString* const Expected = Arguments.FindArgument("title"); Expected != nullptr && *Expected != Title)
    {
        return MakeError("The last change is '{}', not '{}'.", Title, *Expected);
    }
    ENGINE_RETURN_IF_ERROR(History.Undo());

    // What shows a file that came back reads it again at once, so the next change does not bring the undone value back
    Application->GetSubsystem<MAssetRegistry>().PollSoon();
    return FCommandResult(FString::Format("Undid {}.", Title));
}

TResult<FCommandResult> MEditor::RunRedo()
{
    MHistory& History = GetHistory();
    const FString Title = History.GetInfo(History.GetDoneCount()).Title;
    ENGINE_RETURN_IF_ERROR(History.Redo());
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
    return FCommandResult(FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", ProjectTitle));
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
        return CanEdit() && !GetTool<MBuildsTool>().IsBuilding();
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
        return CanEdit() && !GetTool<MBuildsTool>().IsBuilding();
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
        Task.Text = FString::Format("Writing the solution of {}", ProjectTitle);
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
        GetTool<MTasksTool>().Start(MoveTemp(Task));
        return FCommandResult(FString::Format("Writing the solution of {}...", ProjectTitle));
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

void MEditor::RegisterWindowCommands()
{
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
        ENGINE_RETURN_IF_ERROR(GetTool<MSceneDialogsTool>().CloseTab(ActiveDocument));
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

void MEditor::RegisterConsoleCommands()
{
    // The short word for entity.select, whose names may hold spaces and commas
    FCommandDesc SelectCommand("select", "Select by Name");
    SelectCommand.Category = "Entity";
    SelectCommand.Description = "Selects entities of the shown world by name, or by # and number. Without a name, nothing is selected.";
    SelectCommand.Inputs = {FCommandInput::MakeOptional("names", "text", "The names, separated by commas; the last one is the primary")};
    SelectCommand.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString Names = Arguments.GetArgumentOr("names", "");
        if (Names.IsEmpty())
        {
            Select(FEntity());
            return FCommandResult("Nothing is selected.");
        }
        return Commands->RunLine(FString::Format("entity.select {}", Names), EChangeSource::Console);
    };
    Commands->Register(MoveTemp(SelectCommand));

    FCommandDesc RunCommand("console.run", "Run a Console Line");
    RunCommand.Category = "Console";
    RunCommand.Description = "Runs a line as if it was typed in the console, such as r.VSync false to change a setting. It fails when the line fails.";
    RunCommand.Inputs = {FCommandInput::MakeRequired("line", "text", "The line, such as r.VSync false")};
    RunCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return Application->GetConsole().Run(Arguments.GetArgument("line"));
    };
    Commands->Register(MoveTemp(RunCommand));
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
        GetTool<MSceneDialogsTool>().SaveAll();
    }
    else if (Command->Id == "scene.open")
    {
        GetTool<MSceneDialogsTool>().ShowOpen();
    }
    else if (Command->Id == "scene.new")
    {
        (void)GetTool<MSceneDialogsTool>().New();
    }
    else
    {
        RunCommand(Command->Id);
    }
}
