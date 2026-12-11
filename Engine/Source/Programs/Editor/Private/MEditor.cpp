#include "MEditor.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "CommandPalette/UI/SCommandPalette.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "Debug/MDebugDraw.h"
#include "DetailsPanel/Library/FDetails.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FPath.h"
#include "HistoryPanel/UI/SHistoryPanel.h"
#include "Input/MInput.h"
#include "MainWindow/UI/SEditorStatusBar.h"
#include "MainWindow/UI/SEditorToolbar.h"
#include "Menus/UI/SMenuList.h"
#include "OutlinerPanel/UI/SOutlinerPanel.h"
#include "Panels/FEditorPanels.h"
#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"
#include "Prefabs/MPrefabLibrary.h"
#include "ProblemsPanel/UI/SProblemsPanel.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"
#include "Restart/Data/FEditorSession.h"
#include "Restart/Library/FEditorSessions.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneDialogs/UI/SSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Scripts/Library/FEditorScripts.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/UI/SViewportPanel.h"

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

    // The panels are the editor's whole window, so a game playing inside it cannot hide them, as a game
    // on its own may hide its developer panels
    Application->GetUI().KeepPanelsShown(true);
    Documents.Add(MakeDocument());
    ActiveDocument = 0;
    Commands = &Application->GetRegistries().Get<MCommands>();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        ModuleCommands.Add(Command.Id);
    }
    Commands->SetHistory(Documents[0]->GetTransactions());
    OnSceneFilesAdded();
    SceneDialogs = MakeUnique<SSceneDialogs>(*this);
    FEditorBuilds::Register(*this);
    CreatePanels();
    FLog::Info(LogEditor, "Editing {}. Play runs the game in the viewport.", ProjectName);
    RegisterCommands();
    Application->GetUI().SetTabMenuExtension(
        [this](FStringView PanelId)
    {
        SMenuList::DrawExtensions(*this, "Panel.Tab", MCommandArguments().Set("panel", PanelId));
    });
    RegisterShortcutSettings();
    OpenFirstScene();
    ReadCommandLine();
}

void MEditor::CreatePanels()
{
    Toolbar = MakeUnique<SEditorToolbar>(*this);
    Palette = MakeUnique<SCommandPalette>(*this);
    StatusBar = MakeUnique<SEditorStatusBar>(*this);
    Viewport = AddPanel(MakeUnique<SViewportPanel>(*this));
    AddPanel(MakeUnique<SOutlinerPanel>(*this));
    Details = AddPanel(MakeUnique<SDetailsPanel>(*this));
    ContentBrowser = AddPanel(MakeUnique<SContentBrowserPanel>(*this));
    AssetViewer = AddPanel(MakeUnique<SAssetViewerPanel>(*this));
    AddPanel(MakeUnique<SHistoryPanel>(*this));
    AddPanel(MakeUnique<SProblemsPanel>(*this));
    AddPanel(MakeUnique<SPrefabInstancesPanel>(*this));
    AddPanel(MakeUnique<SProjectSettingsPanel>(*this));
    for (const TUniquePtr<SEditorPanel>& Panel : Panels)
    {
        Panel->Start();
    }
}

template <typename PanelType>
PanelType* MEditor::AddPanel(TUniquePtr<PanelType> Panel)
{
    PanelType* Added = Panel.Get();
    Panels.Add(MoveTemp(Panel));
    return Added;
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

    // -RunFile runs a command file, then closes the editor with exit code 1 when a line failed; -RunReport writes
    // what each line did as JSON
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
    FEditorTasks::Update(*this);
    FEditorScripts::Update(*this);
    RunShortcuts();
    FollowContentChanges();
    Toolbar->Draw();
    StatusBar->Draw();
    Palette->Draw();
    SceneDialogs->Draw();
    if (Game.IsValid() && !bPaused)
    {
        Game->OnUpdate(InApplication, DeltaTime);
    }

    // Between edits, the subsystems that work in the editor keep what they make up to date in
    // every open scene, so a command or an undo on a scene in the background shows there too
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
    Viewport->Render(Renderer);
    AssetViewer->Render(Renderer);
}

bool MEditor::OnCloseRequested(MApplication&)
{
    // Unsaved work in any open document is asked about first
    if (!HasUnsavedChanges())
    {
        return true;
    }
    FSceneDialogs::Quit(*this);
    return false;
}

void MEditor::OnShutdown(MApplication& InApplication)
{
    Stop();
    FAssetThumbnails::Clear(Thumbnails);
    for (const FString& Command : ConsoleCommands)
    {
        InApplication.GetConsole().UnregisterCommand(Command);
    }
    ConsoleCommands.SetNum(0);
    FEditorTasks::CancelAll(TaskData);
    FEditorBuilds::Unregister(*this);
    InApplication.CancelPictures();
    for (const FString& Name : ShortcutSettings)
    {
        InApplication.GetSettings().Unregister(Name);
    }
    ShortcutSettings.SetNum(0);
    DestroyPanels();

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
    Commands = nullptr;
    Documents.Clear();
    Application = nullptr;
}

bool MEditor::IsLoading() const
{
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

void MEditor::DestroyPanels()
{
    // The panels stop, then go, in the reverse of the order they started
    for (int32 Index = Panels.Num() - 1; Index >= 0; --Index)
    {
        Panels[Index]->Stop();
    }
    SceneDialogs.Reset();
    Viewport = nullptr;
    Details = nullptr;
    ContentBrowser = nullptr;
    AssetViewer = nullptr;
    while (!Panels.IsEmpty())
    {
        Panels.RemoveAt(Panels.Num() - 1);
    }
    Application->GetUI().SetTabMenuExtension(nullptr);
    StatusBar.Reset();
    Palette.Reset();
    Toolbar.Reset();
}

void MEditor::Play(bool bSimulate, TOptional<FVector> Start)
{
    if (Game.IsValid())
    {
        return;
    }

    // The game plays the scene, so the scene's tab shows
    ActivateDocument(0);

    // The play world starts as a copy of the edit world, as a saved scene would load; the game fills the rest in its OnStart
    CopyIntoPlayWorld(Documents[0]->GetWorld());
    Application->SetPlayStart(Start);
    Game = CreateGame();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);
    FLog::Info(LogEditor, "{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName);
    Game->OnStart(*Application);
    SetEjected(bSimulate);
}

void MEditor::SimulatePrefab()
{
    if (IsPlaying() || ActiveDocument <= 0)
    {
        return;
    }
    CopyIntoPlayWorld(Documents[ActiveDocument]->GetWorld());
    bSimulatingPrefab = true;
    FLog::Info(LogEditor, "Simulating {}.", GetActiveFile().GetName());
}

void MEditor::CopyIntoPlayWorld(MWorld& World)
{
    Application->ResetWorld();
    Application->SetWorldRunning(true);
    bPaused = false;
    SetSelection({}, SelectedFolder);
    TArray<FString> Objects;
    for (const MEntity Entity : FScene::GetObjectEntities(World))
    {
        Objects.Add(FScene::WriteObject(Entity, Application->GetComponentTypes(), &Application->Get<MPrefabLibrary>()));
    }
    if (const TResult<TArray<MEntity>> Copied = FScene::ReadObjects(
            Application->GetWorld(), Application->GetComponentTypes(), Objects, &Application->Get<MPrefabLibrary>());
        Copied.IsError())
    {
        FLog::Error(LogEditor, "The objects cannot be copied into the play world: {}", Copied.GetError().Message);
    }
}

void MEditor::SetEjected(bool bInEjected)
{
    bEjected = Game.IsValid() && bInEjected;
    Application->Get<MInput>().SetActionsMuted(bEjected);
}

float MEditor::GetTimeScale() const
{
    return Application->GetTimeScale();
}

void MEditor::SetTimeScale(float Scale)
{
    if (const TResult<void> Set =
            Application->GetSettings().SetValue("p.TimeScale", FString::Format("{}", Scale), ESettingLayer::Console);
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
        Application->SetWorldRunning(true);
        bSimulatingPrefab = false;
        bPaused = false;
        SetSelection({}, SelectedFolder);
        FLog::Info(LogEditor, "Stopped the simulation; its world is gone.");
        return;
    }
    if (!Game.IsValid())
    {
        return;
    }

    // The game ends first, then its world, while the game still exists for its behaviors; its
    // input actions go too, so the next Play adds them again
    Game->OnShutdown(*Application);
    Application->ResetWorld();
    Application->Get<MInput>().ClearActions();
    Application->SetWorldRunning(true);
    Game.Reset();
    bPaused = false;
    SetEjected(false);
    Application->SetPlayStart({});
    SetSelection({}, SelectedFolder);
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
    if (!Documents.IsValidIndex(Index) || Index == ActiveDocument)
    {
        return;
    }
    if (bSimulatingPrefab)
    {
        Stop();
    }
    ActiveDocument = Index;
    Commands->SetHistory(Documents[Index]->GetTransactions());
    SetSelection({}, {});
    ++ActivationCount;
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
        Application->GetAssetRegistry().GetContentDirectory(), &Application->Get<MPrefabLibrary>());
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

void MEditor::OpenCommandPalette()
{
    Palette->Open();
}

void MEditor::OpenAddComponentMenu()
{
    Application->GetUI().FocusPanel(FEditorPanels::Details.GetText());
    Details->OpenAddMenu();
}

MApplication& MEditor::GetApplication() const
{
    ENGINE_CHECKF(Application != nullptr, "The editor's application is used before OnStart or after OnShutdown.");
    return *Application;
}

MDebugDraw* MEditor::GetDebugDraw() const
{
    return GetApplication().GetSession().Find<MDebugDraw>();
}
