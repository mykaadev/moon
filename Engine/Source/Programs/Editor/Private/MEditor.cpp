#include "MEditor.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Assets/MAssetRegistry.h"
#include "Autosave/MAutosaveTool.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FDebugToggles.h"
#include "Common/Library/FEditorFields.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Debug/MDebugDraw.h"
#include "DetailsPanel/Library/FDetails.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "Documents/MEditorDocument.h"
#include "EditorRegistries/MEditorTools.h"
#include "FileSystem/Library/FPath.h"
#include "Input/MInput.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "Prefabs/MPrefabLibrary.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Properties/PropertiesTypes.h"
#include "Restart/Data/FEditorSession.h"
#include "Restart/Library/FEditorSessions.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Scripts/Library/FEditorScripts.h"
#include "Settings/MSettings.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

MEditor::MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame)
    : ProjectName(InProjectName), CreateGame(InCreateGame)
{
}

MEditor::~MEditor()
{
    ENGINE_CHECKF(Application == nullptr, "MEditor::OnShutdown did not run before the editor was destroyed.");
}

void MEditor::OnStart(MApplication& InApplication)
{
    Application = &InApplication;

    // The panels are the editor's whole window, so a playing game cannot hide them
    Application->GetUI().KeepPanelsShown(true);
    Documents.Add(MakeDocument());
    ActiveDocument = 0;
    Commands = &Application->GetRegistries().GetRegistry<MCommands>();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        ModuleCommands.Add(Command.Id);
    }
    Commands->SetHistory(Documents[0]->GetTransactions());
    OnSceneFilesAdded();
    CreateTools();
    FDebugToggles::ShowEditorDefaults(*this);
    FLog::Info(LogEditor, "Editing {}. Play runs the game in the viewport.", ProjectName);
    RegisterCommands();
    RegisterShortcutSettings();
    Application->GetSubsystem<MPrefabLibrary>().SetOnFilesChanged([this]()
    {
        FollowChangedPrefabs();
    });
    OpenFirstScene();
    ReadCommandLine();
    Application->ShowStartStep("Opening the editor", 0.9f);
}

void MEditor::CreateTools()
{
    for (const FEditorToolDesc& Desc : Application->GetRegistries().GetRegistry<MEditorTools>().GetAll())
    {
        ToolIds.Add(Desc.Id);
        Tools.Add(Desc.Create(*this));
    }
}

MEditorTool* MEditor::FindToolById(const FName Id) const
{
    const int32 Index = ToolIds.Find(Id);
    return Index != IndexNone && Index < Tools.Num() ? Tools[Index].Get() : nullptr;
}

void MEditor::ReadCommandLine()
{
    // -RestoreSession reopens what the editor showed before it restarted
    if (Application->GetCommandLine().HasFlag("RestoreSession"))
    {
        if (const TResult<FEditorSession> Session = FEditorSessions::Load(ProjectName); Session.IsOk())
        {
            FEditorSessions::Restore(*this, Session.GetValue());
        }
        else
        {
            FLog::Warning(LogEditor, "The editor's session cannot be restored: {}", Session.GetError().Message);
        }
    }

    // -Play starts the game at once, for scripts and screenshots
    if (Application->GetCommandLine().HasFlag("Play"))
    {
        Play();
    }

    // -RunFile runs a command file and exits with code 1 when a line failed
    if (const TOptional<FString> File = Application->GetCommandLine().GetValue("RunFile"))
    {
        const FString Report = Application->GetCommandLine().GetValue("RunReport").Get({});
        if (const TResult<void> Started = FEditorScripts::Start(*this, File.GetValue(), true, Report); Started.IsError())
        {
            FLog::Error(LogEditor, "{}", Started.GetError().Message);
            Application->RequestExit(1);
        }
    }
}

void MEditor::OnFixedUpdate(MApplication& InApplication, float FixedDeltaTime)
{
    // The game takes a fixed step exactly when its world does: always while running, once for Step
    if (Game.IsValid() && InApplication.IsWorldSteppingNow())
    {
        Game->OnFixedUpdate(InApplication, FixedDeltaTime);
    }
}

void MEditor::OnUpdate(MApplication& InApplication, float DeltaTime)
{
    UpdateMode();
    for (const TUniquePtr<MEditorTool>& Tool : Tools)
    {
        Tool->Update();
    }
    RunShortcuts();
    FollowContentChanges();
    for (const TUniquePtr<MEditorTool>& Tool : Tools)
    {
        Tool->DrawOverlay();
    }
    if (Game.IsValid() && !bPaused)
    {
        Game->OnUpdate(InApplication, DeltaTime);
    }

    // Between edits, editor subsystems keep every open scene up to date
    if (!IsPlaying())
    {
        for (const TUniquePtr<MEditorDocument>& Document : Documents)
        {
            Document->GetWorld().EditUpdate(DeltaTime);
        }
    }
}

void MEditor::OnRender(MRenderer& Renderer)
{
    for (const TUniquePtr<MEditorTool>& Tool : Tools)
    {
        Tool->Render(Renderer);
    }
}

void MEditor::OnWorldReset()
{
    // Also when the game replaces its own world, such as to play again
    SetSelection({}, SelectedFolder);
}

void MEditor::OnQuitGame(MApplication&, int32 /*ExitCode*/)
{
    if (IsPlaying())
    {
        Stop();
    }
}

bool MEditor::OnCloseRequested(MApplication&)
{
    // Unsaved work in any open document is asked about first
    if (!HasUnsavedChanges())
    {
        return true;
    }
    (void)FSceneDialogs::Quit(*this);
    return false;
}

void MEditor::OnShutdown(MApplication& InApplication)
{
    Stop();
    InApplication.GetSubsystem<MPrefabLibrary>().SetOnFilesChanged(nullptr);
    for (const FString& Command : ConsoleCommands)
    {
        InApplication.GetConsole().UnregisterCommand(Command);
    }
    ConsoleCommands.SetNum(0);

    // The tools stop their tasks and let go of their pictures' textures first
    DestroyTools();
    InApplication.CancelPictures();
    for (const FString& Name : ShortcutSettings)
    {
        InApplication.GetSubsystem<MSettings>().Unregister(Name);
    }
    ShortcutSettings.SetNum(0);

    // The commands the editor added call into it, so they go with it; the modules' commands stay
    TArray<FString> EditorCommands;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (!ModuleCommands.Contains(Command.Id))
        {
            EditorCommands.Add(Command.Id);
        }
    }
    for (const FString& Id : EditorCommands)
    {
        Commands->Unregister(Id);
    }
    ModuleCommands.SetNum(0);
    AuthoringContext = FAuthoringCommandContext();
    Commands = nullptr;
    Documents.Clear();
    Application = nullptr;
}

bool MEditor::IsLoading() const
{
    if (FAssetThumbnails::IsLoading(*this))
    {
        return true;
    }

    // Edit worlds stand still during Play, so only their builds between plays count
    if (IsPlaying())
    {
        return false;
    }
    return Documents.ContainsByPredicate([](const TUniquePtr<MEditorDocument>& Document)
    {
        return Document->GetWorld().IsLoading();
    });
}

void MEditor::DestroyTools()
{
    // The tools go in the reverse of the order they were made, each taking its panels with it
    while (!Tools.IsEmpty())
    {
        Tools.Last().Reset();
        Tools.RemoveAt(Tools.Num() - 1);
        ToolIds.RemoveAt(ToolIds.Num() - 1);
    }
}

void MEditor::Play(bool bSimulate, TOptional<FVector> Start)
{
    if (Game.IsValid())
    {
        return;
    }

    // A game that crashes takes the editor with it
    GetTool<MAutosaveTool>().CopyBefore();

    // The game plays the scene, so the scene's tab shows
    ActivateDocument(0);
    KeepSelection();

    // The play world starts as a copy of the edit world, as a saved scene would load
    CopyIntoPlayWorld(Documents[0]->GetWorld());
    Application->SetPlayStart(Start);
    Game = CreateGame();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);
    FLog::Info(LogEditor, "{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName);
    Game->OnStart(*Application);
    SetEjected(bSimulate);
    ShowKeptSelection();
}

void MEditor::SimulatePrefab()
{
    if (IsPlaying() || ActiveDocument <= 0)
    {
        return;
    }
    KeepSelection();
    CopyIntoPlayWorld(Documents[ActiveDocument]->GetWorld());
    bSimulatingPrefab = true;
    SetEjected(false);
    ShowKeptSelection();
    FLog::Info(LogEditor, "Simulating {}.", GetActiveFile().GetName());
}

void MEditor::CopyIntoPlayWorld(MWorld& World)
{
    Application->ResetWorld();
    Application->SetWorldRunning(true);
    Application->AddProjectInputActions();
    bPaused = false;
    TArray<FString> Objects;
    for (const MEntity Entity : FScene::GetObjectEntities(World))
    {
        Objects.Add(FScene::WriteObject(Entity, Application->GetComponentTypes(), &Application->GetSubsystem<MPrefabLibrary>()));
    }
    if (const TResult<TArray<MEntity>> Copied = FScene::ReadObjects(
            Application->GetWorld(), Application->GetComponentTypes(), Objects, &Application->GetSubsystem<MPrefabLibrary>());
        Copied.IsError())
    {
        FLog::Error(LogEditor, "The objects cannot be copied into the play world: {}", Copied.GetError().Message);
    }
    Application->ApplySceneBackground();

    // The keys go to the game at once, whichever panel had them
    Application->GetUI().FocusPanel(FEditorPanels::Viewport);
}

void MEditor::SetEjected(bool bInEjected)
{
    bEjected = Game.IsValid() && bInEjected;

    // Nobody plays a simulation, so the keys stay with the editor
    Application->GetSubsystem<MInput>().SetActionsMuted(bEjected || bSimulatingPrefab);
    SwapDebugDrawing();
}

void MEditor::SwapDebugDrawing()
{
    MDebugDraw* const Debug = GetDebugDraw();
    if (Debug == nullptr || bGameDebug == IsViewingGame())
    {
        return;
    }
    bGameDebug = IsViewingGame();
    const FString Shown = Debug->GetShownList();
    const FString ShownMode = FString(Debug->GetMode());
    Debug->SetShownList(OtherDebugShown);

    // Leaving a mode goes back to the normal picture
    Debug->SetShown(OtherDebugMode.IsEmpty() ? ShownMode : OtherDebugMode, !OtherDebugMode.IsEmpty());
    OtherDebugShown = Shown;
    OtherDebugMode = ShownMode;
}

float MEditor::GetTimeScale() const
{
    return Application->GetTimeScale();
}

void MEditor::SetTimeScale(float Scale)
{
    if (const TResult<void> Set =
            Application->GetSubsystem<MSettings>().SetValue(FTimeSettings::TimeScaleName, FString::Format("{}", Scale), ESettingLayer::Console);
        Set.IsError())
    {
        FLog::Warning(LogEditor, "{}", Set.GetError().Message);
    }
}

void MEditor::TogglePause()
{
    if (!IsPlaying())
    {
        return;
    }
    bPaused = !bPaused;
    Application->SetWorldRunning(!bPaused);
}

void MEditor::Step()
{
    if (IsPlaying() && bPaused)
    {
        Application->StepWorld();
    }
}

void MEditor::Stop()
{
    if (bSimulatingPrefab)
    {
        Application->ResetWorld();
        Application->GetSubsystem<MInput>().ClearActions();
        Application->GetSubsystem<MInput>().SetMouseFreed(false);
        Application->SetWorldRunning(true);
        bSimulatingPrefab = false;
        bPaused = false;
        SetEjected(false);
        ShowKeptSelection();
        FLog::Info(LogEditor, "Stopped the simulation; its world is gone.");
        return;
    }
    if (!Game.IsValid())
    {
        return;
    }

    // The game ends first, then its world, so behaviors still have the game
    Game->OnShutdown(*Application);
    Application->ResetWorld();
    Application->GetSubsystem<MInput>().ClearActions();
    Application->GetSubsystem<MInput>().SetMouseFreed(false);
    Application->SetWorldRunning(true);
    Game.Reset();
    bPaused = false;
    SetEjected(false);

    // The next game starts with nothing on again
    OtherDebugShown = FString();
    OtherDebugMode = FString();
    Application->SetPlayStart({});
    ShowKeptSelection();
    FLog::Info(LogEditor, "Stopped {}; the play world is gone.", ProjectName);
}

MTransactions& MEditor::GetTransactions() const
{
    return Documents[ActiveDocument]->GetTransactions();
}

MSceneDocument& MEditor::GetActiveFile() const
{
    return Documents[ActiveDocument]->GetFile();
}

MSceneDocument& MEditor::GetSceneDocument() const
{
    return Documents[0]->GetFile();
}

TArray<MEditorDocument*> MEditor::GetDocuments() const
{
    TArray<MEditorDocument*> Open;
    for (const TUniquePtr<MEditorDocument>& Document : Documents)
    {
        Open.Add(Document.Get());
    }
    return Open;
}

void MEditor::ActivateDocument(int32 Index)
{
    // A scene or prefab shows in the viewport, which comes in front of any other document
    if (Documents.IsValidIndex(Index))
    {
        Application->GetUI().FocusPanel(FEditorPanels::Viewport);
    }
    if (!Documents.IsValidIndex(Index) || Index == ActiveDocument)
    {
        return;
    }
    if (bSimulatingPrefab)
    {
        Stop();
    }
    KeepSelection();
    ActiveDocument = Index;
    Commands->SetHistory(Documents[Index]->GetTransactions());
    ShowKeptSelection();
    ++ActivationCount;
}

void MEditor::KeepSelection()
{
    if (IsPlaying() || !Documents.IsValidIndex(ActiveDocument))
    {
        return;
    }
    MEditorDocument& Document = *Documents[ActiveDocument];
    Document.SelectedFolder = SelectedFolder;
    Document.Selected.SetNum(0);
    for (const MEntity Entity : GetSelectedEntities())
    {
        Document.Selected.Add(Entity.GetId());
    }
}

void MEditor::ShowKeptSelection()
{
    // While the game plays, the same entities of its own world
    const MEditorDocument& Document = *Documents[ActiveDocument];
    SetSelection(FindByIds(GetShownWorld(), Document.Selected), Document.SelectedFolder);
}

TResult<int32> MEditor::OpenPrefabDocument(FStringView File)
{
    // A prefab that is open already: its tab shows
    const FString Wanted = FPath::Normalize(File);
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        if (FPath::Normalize(Documents[Index]->GetFile().GetSceneFile()) == Wanted)
        {
            ActivateDocument(Index);
            return Documents[Index]->GetWorld().GetEntityCount();
        }
    }
    TUniquePtr<MEditorDocument> Document = MakeDocument();
    const TResult<int32> Opened = Document->GetFile().Open(File);
    ENGINE_RETURN_IF_ERROR(Opened);
    if (!Document->GetFile().IsPrefab())
    {
        return MakeError("'{}' is not a prefab.", FPath::GetBaseFileName(File));
    }
    Documents.Add(MoveTemp(Document));
    ActivateDocument(Documents.Num() - 1);
    return Opened;
}

TUniquePtr<MEditorDocument> MEditor::MakeDocument() const
{
    return MakeUnique<MEditorDocument>(Application->GetComponentTypes(), Application->GetSession(),
        Application->GetSubsystem<MAssetRegistry>().GetContentDirectory());
}

void MEditor::CloseDocument(int32 Index)
{
    if (Index <= 0 || !Documents.IsValidIndex(Index))
    {
        return;
    }
    if (bSimulatingPrefab)
    {
        Stop();
    }
    KeepSelection();
    const int32 Next = ActiveDocument == Index ? Index - 1 : (ActiveDocument > Index ? ActiveDocument - 1 : ActiveDocument);
    ActiveDocument = 0;
    Commands->SetHistory(Documents[0]->GetTransactions());
    Documents.RemoveAt(Index);
    ActiveDocument = -1;
    ActivateDocument(Next);
}

uint64 MEditor::GetDocumentSerial() const
{
    return ActivationCount * 1000003ull + GetActiveFile().GetOpenCount();
}

void MEditor::ReopenSavedPrefabs()
{
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        if (File.GetUnsavedCount() == 0)
        {
            (void)File.Open(File.GetSceneFile());
            if (Index == ActiveDocument)
            {
                SetSelection({}, SelectedFolder);
            }
        }
    }
}

TOptional<FCommandResult> MEditor::RunCommandInScene(FStringView Id, const MCommandArguments& Arguments)
{
    Commands->SetHistory(Documents[0]->GetTransactions());
    TOptional<FCommandResult> Result = RunCommand(Id, Arguments);
    Commands->SetHistory(Documents[ActiveDocument]->GetTransactions());
    return Result;
}

TOptional<FCommandResult> MEditor::RunCommand(FStringView Id, const MCommandArguments& Arguments)
{
    TResult<FCommandResult> Result = Commands->Run(Id, Arguments, EChangeSource::Editor);
    if (Result.IsError())
    {
        // The commands already wrote the failure to the log
        SUI::Notify(EUINotify::Warning, Result.GetError().Message);
        return {};
    }
    Application->GetConsole().Follow(*Result);
    return MoveTemp(*Result);
}

bool MEditor::HasUnsavedChanges() const
{
    const auto IsUnsaved = [](const TUniquePtr<MEditorDocument>& Document)
    {
        return Document->GetFile().GetUnsavedCount() > 0;
    };
    return Documents.ContainsByPredicate(IsUnsaved);
}

void MEditor::OpenAddComponentMenu()
{
    Application->GetUI().FocusPanel(FEditorPanels::Details);
    GetTool<SDetailsPanel>().OpenAddMenu();
}

MApplication& MEditor::GetApplication() const
{
    ENGINE_CHECKF(Application != nullptr, "The editor's application is used before OnStart or after OnShutdown.");
    return *Application;
}

MDebugDraw* MEditor::GetDebugDraw() const
{
    return GetApplication().GetSession().FindSubsystem<MDebugDraw>();
}

bool MEditor::IsUnattended() const
{
    const TOptional<EChangeSource> Source = Commands->GetRunningSource();
    return FEditorScripts::IsRunning(*this) || (Source.IsSet() && (Source.GetValue() == EChangeSource::Tool || Source.GetValue() == EChangeSource::Assistant));
}

FPropertyGridContext MEditor::MakeGridContext()
{
    return FEditorFields::MakeContext(*this);
}
