#include "MEditor.h"

#include "Common/Library/FAssetThumbnails.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Platform/MProcess.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Restart/Library/FEditorSessions.h"
#include "Restart/Data/FEditorSession.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Commands/Library/FAssetCommands.h"
#include "Assets/Library/FAssetImporter.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetManager.h"
#include "CommandPalette/UI/SCommandPalette.h"
#include "Console/MConsole.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "CommandsPanel/UI/SCommandsPanel.h"
#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"
#include "ProblemsPanel/UI/SProblemsPanel.h"
#include "MainWindow/UI/SEditorStatusBar.h"
#include "MainWindow/Library/FMainWindow.h"
#include "MainWindow/UI/SEditorToolbar.h"
#include "FileSystem/Library/FPath.h"
#include "HistoryPanel/UI/SHistoryPanel.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneDialogs/UI/SSceneDialogs.h"
#include "Scenes/MSceneDocument.h"
#include "OutlinerPanel/UI/SOutlinerPanel.h"
#include "Commands/Library/FPrefabCommands.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"
#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/UI/SViewportPanel.h"
#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "Components/Data/Components.h"
#include "Scenes/Library/FScene.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Commands/Library/FWorldCommands.h"

static constexpr FLogCategory LogEditor{"Editor"};
static constexpr FLogCategory LogBuild{"Build"};

MEditor::MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame, FAssetId InStartupScene)
    : ProjectName(InProjectName), CreateGame(InCreateGame), StartupScene(InStartupScene)
{
}

MEditor::~MEditor()
{
    ENGINE_CHECKF(Application == nullptr, "MEditor::OnShutdown did not run before the editor was destroyed.");
}

void MEditor::OnStart(MApplication& InApplication)
{
    Application = &InApplication;
    Documents.Add(MakeUnique<MEditorDocument>(InApplication.GetComponentTypes(), InApplication.GetAssets().GetRegistry().GetContentDirectory(), &InApplication.GetPrefabs()));
    ActiveDocument = 0;
    Commands = MakeUnique<MCommands>(Documents[0]->GetTransactions());
    OnSceneFilesAdded();
    SceneDialogs = MakeUnique<SSceneDialogs>(*this);
    BuildConfiguration = InApplication.GetSettings().Register<FString>(
        {
            .Name = "editor.BuildConfiguration",
            .Description = "The configuration that the editor's Build and Build & Run use",
            .Options = {"Debug", "Development", "Shipping"},
        },
        FString("Development"));
    Toolbar = MakeUnique<SEditorToolbar>(*this);
    Viewport = MakeUnique<SViewportPanel>(*this);
    Outliner = MakeUnique<SOutlinerPanel>(*this);
    Details = MakeUnique<SDetailsPanel>(*this);
    ContentBrowser = MakeUnique<SContentBrowserPanel>(*this);
    AssetViewer = MakeUnique<SAssetViewerPanel>(*this);
    History = MakeUnique<SHistoryPanel>(*this);
    Palette = MakeUnique<SCommandPalette>(*this);
    StatusBar = MakeUnique<SEditorStatusBar>(*this);
    CommandsPanel = MakeUnique<SCommandsPanel>(*this);
    ProblemsPanel = MakeUnique<SProblemsPanel>(*this);
    PrefabInstancesPanel = MakeUnique<SPrefabInstancesPanel>(*this);
    ProjectSettings = MakeUnique<SProjectSettingsPanel>(*this);
    Viewport->Start();
    Outliner->Start();
    Details->Start();
    ContentBrowser->Start();
    AssetViewer->Start();
    History->Start();
    CommandsPanel->Start();
    ProblemsPanel->Start();
    PrefabInstancesPanel->Start();
    ProjectSettings->Start();
    FLog::Info(LogEditor, "Editing {}. Play runs the game in the viewport.", ProjectName);

    RegisterCommands();
    RegisterShortcutSettings();
    OpenFirstScene();

    // -RestoreSession reopens what the editor showed before it restarted
    if (InApplication.GetCommandLine().HasFlag("RestoreSession"))
    {
        if (const TResult<FEditorSession> Session = FEditorSessions::Load(ProjectName); Session.IsOk())
        {
            RestoreSession(Session.GetValue());
        }
        else
        {
            FLog::Warning(LogEditor, "The editor's session cannot be restored: {}", Session.GetError().Message);
        }
    }

    // -Play starts the game at once, for scripts and screenshots
    if (InApplication.GetCommandLine().HasFlag("Play"))
    {
        Play();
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
    RunShortcuts();
    UpdateBuild();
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
    int32 Unsaved = 0;
    for (const TUniquePtr<MEditorDocument>& Document : Documents)
    {
        Unsaved += Document->GetFile().GetUnsavedCount();
    }
    if (Unsaved == 0)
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
    CancelBuild();
    InApplication.GetSettings().Unregister("editor.BuildConfiguration");
    for (const FString& Name : ShortcutSettings)
    {
        InApplication.GetSettings().Unregister(Name);
    }
    ShortcutSettings.SetNum(0);
    ProjectSettings->Stop();
    PrefabInstancesPanel->Stop();
    ProblemsPanel->Stop();
    CommandsPanel->Stop();
    History->Stop();
    ContentBrowser->Stop();
    AssetViewer->Stop();
    Details->Stop();
    Outliner->Stop();
    Viewport->Stop();
    SceneDialogs.Reset();
    PrefabInstancesPanel.Reset();
    ProblemsPanel.Reset();
    CommandsPanel.Reset();
    StatusBar.Reset();
    Build.Reset();
    Palette.Reset();
    History.Reset();
    ContentBrowser.Reset();
    AssetViewer.Reset();
    Details.Reset();
    Outliner.Reset();
    Viewport.Reset();
    Toolbar.Reset();
    Commands.Reset();
    Documents.Clear();
    Application = nullptr;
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
    FLog::Info(LogEditor, "Simulating {}.", GetScene().GetReference());
}

void MEditor::CopyIntoPlayWorld(MWorld& World)
{
    Application->ResetWorld();
    Application->SetWorldRunning(true);
    bPaused = false;
    Selected.SetNum(0);
    TArray<FString> Objects;
    for (const MEntity Entity : FScene::GetObjectEntities(World))
    {
        Objects.Add(FScene::WriteObject(Entity, Application->GetComponentTypes(), &Application->GetPrefabs()));
    }
    if (const TResult<TArray<MEntity>> Copied = FScene::ReadObjects(Application->GetWorld(), Application->GetComponentTypes(), Objects, &Application->GetPrefabs()); Copied.IsError())
    {
        FLog::Error(LogEditor, "The objects cannot be copied into the play world: {}", Copied.GetError().Message);
    }
}

void MEditor::SetEjected(bool bInEjected)
{
    bEjected = Game.IsValid() && bInEjected;
    Application->GetInput().SetActionsMuted(bEjected);
}

float MEditor::GetTimeScale() const
{
    return Application->GetTimeScale();
}

void MEditor::SetTimeScale(float Scale)
{
    if (const TResult<void> Set = Application->GetSettings().SetValue("p.TimeScale", FString::Format("{}", Scale), ESettingLayer::Console); Set.IsError())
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
        Selected.SetNum(0);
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
    Application->GetInput().ClearActions();
    Application->SetWorldRunning(true);
    Game.Reset();
    bPaused = false;
    SetEjected(false);
    Application->SetPlayStart({});
    Selected.SetNum(0);
    FLog::Info(LogEditor, "Stopped {}; the play world is gone.", ProjectName);
}

MTransactions& MEditor::GetTransactions() const
{
    return Documents[ActiveDocument]->GetTransactions();
}

MSceneDocument& MEditor::GetScene() const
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
    Commands->SetTransactions(Documents[Index]->GetTransactions());
    Selected.SetNum(0);
    SelectedFolder.Clear();
    ++ActivationCount;
}

TResult<int32> MEditor::OpenPrefabDocument(FStringView Reference)
{
    // A prefab that is open already: its tab shows
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        if (Documents[Index]->GetFile().GetReference() == Reference)
        {
            ActivateDocument(Index);
            return Documents[Index]->GetWorld().GetEntityCount();
        }
    }
    TUniquePtr<MEditorDocument> Document = MakeUnique<MEditorDocument>(Application->GetComponentTypes(), Application->GetAssets().GetRegistry().GetContentDirectory(), &Application->GetPrefabs());
    const TResult<int32> Opened = Document->GetFile().Open(Reference);
    if (Opened.IsError())
    {
        return Opened.GetError();
    }
    if (!Document->GetFile().IsPrefab())
    {
        return MakeError("'{}' is not a prefab.", Reference);
    }
    Documents.Add(MoveTemp(Document));
    ActivateDocument(Documents.Num() - 1);
    return Opened;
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
    Commands->SetTransactions(Documents[0]->GetTransactions());
    Documents.RemoveAt(Index);
    ActiveDocument = -1;
    ActivateDocument(Next);
}

uint64 MEditor::GetDocumentSerial() const
{
    return ActivationCount * 1000003ull + GetScene().GetOpenCount();
}

void MEditor::ReopenSavedPrefabs()
{
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        if (File.GetUnsavedCount() == 0)
        {
            const FString Reference = File.GetReference();
            (void)File.Open(Reference);
            if (Index == ActiveDocument)
            {
                Selected.SetNum(0);
            }
        }
    }
}

TOptional<FCommandResult> MEditor::RunCommandInScene(FStringView Id, const MCommandArguments& Arguments)
{
    Commands->SetTransactions(Documents[0]->GetTransactions());
    TOptional<FCommandResult> Result = RunCommand(Id, Arguments);
    Commands->SetTransactions(Documents[ActiveDocument]->GetTransactions());
    return Result;
}

MWorld& MEditor::GetShownWorld()
{
    return IsPlaying() ? Application->GetWorld() : Documents[ActiveDocument]->GetWorld();
}

MEntity MEditor::AddEntity(const FVector& Location)
{
    if (!IsPlaying())
    {
        const TOptional<FCommandResult> Result = RunCommand("entity.create", MCommandArguments().Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
        return Result.IsSet() ? Result->Entity : MEntity();
    }

    // The play world keeps no history
    MWorld& World = GetShownWorld();
    const MEntity Entity = World.CreateEntity(FWorldCommands::MakeUniqueName(World, "Entity"));
    Entity.Add<FTransformComponent>({.Local = {Location, FQuat::Identity(), FVector::One()}});
    Select(Entity);
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    return Viewport->GetViewCenter();
}

MEntity MEditor::GetSelection() const
{
    for (int32 Index = Selected.Num() - 1; Index >= 0; --Index)
    {
        if (Selected[Index].IsValid())
        {
            return Selected[Index];
        }
    }
    return MEntity();
}

TArray<MEntity> MEditor::GetSelectedEntities() const
{
    TArray<MEntity> Entities;
    for (const MEntity Entity : Selected)
    {
        if (Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

MEntity MEditor::GetSelectable(MEntity Entity)
{
    while (Entity.IsValid() && Entity.Has<FGeneratedComponent>())
    {
        Entity = Entity.GetParent();
    }
    return Entity;
}

void MEditor::Select(MEntity Entity)
{
    Selected.SetNum(0);
    Entity = GetSelectable(Entity);
    if (Entity.IsValid())
    {
        Selected.Add(Entity);
    }
    SelectedFolder.Clear();
}

void MEditor::ToggleSelected(MEntity Entity)
{
    Entity = GetSelectable(Entity);
    if (!Entity.IsValid())
    {
        return;
    }
    if (Selected.Remove(Entity) == 0)
    {
        Selected.Add(Entity);
    }
    SelectedFolder.Clear();
}

void MEditor::SelectMany(TArrayView<const MEntity> Entities)
{
    Selected.SetNum(0);
    for (const MEntity Entity : Entities)
    {
        if (const MEntity Selectable = GetSelectable(Entity); Selectable.IsValid())
        {
            Selected.AddUnique(Selectable);
        }
    }
    SelectedFolder.Clear();
}

const TArray<FSceneProblem>& MEditor::GetProblems()
{
    // Found again after each change, and once a second for changes made outside commands
    const uint64 Frame = Application->GetFrameCount();
    if (ProblemsAt != GetTransactions().GetChangeCount() || Frame >= ProblemsFrame + 60)
    {
        Problems = FSceneProblems::Find(GetTransactions().GetWorld(), Application->GetComponentTypes(), Application->GetAssets().GetRegistry());
        ProblemsAt = GetTransactions().GetChangeCount();
        ProblemsFrame = Frame;
    }
    return Problems;
}

void MEditor::DestroySelection()
{
    // Every selected entity; in the edit world through the command, which can be undone
    const TArray<MEntity> Entities = GetSelectedEntities();
    if (Entities.IsEmpty())
    {
        return;
    }
    if (!IsPlaying())
    {
        RunCommand("entity.delete");
        return;
    }
    for (const MEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
    Selected.SetNum(0);
}

TOptional<FCommandResult> MEditor::RunCommand(FStringView Id, const MCommandArguments& Arguments)
{
    TResult<FCommandResult> Result = Commands->Run(Id, Arguments, EChangeSource::Editor);
    if (Result.IsError())
    {
        FLog::Warning(LogEditor, "{}", Result.GetError().Message);
        SUI::Notify(EUINotify::Warning, Result.GetError().Message);
        return {};
    }
    return MoveTemp(*Result);
}

bool MEditor::IsHiddenInEditor(MEntity Entity) const
{
    for (MEntity Current = Entity; Current.IsValid(); Current = Current.GetParent())
    {
        if (HiddenInEditor.Contains(Current.GetNumber()))
        {
            return true;
        }
    }
    return false;
}

void MEditor::ToggleHiddenInEditor(MEntity Entity)
{
    ++HiddenChanges;
    const int32 Found = HiddenInEditor.Find(Entity.GetNumber());
    if (Found >= 0)
    {
        HiddenInEditor.RemoveAt(Found);
    }
    else
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}

void MEditor::OpenCommandPalette()
{
    Palette->Open();
}

void MEditor::FollowContentChanges()
{
    const TArray<FFileChange>& Changes = Application->GetAssets().GetChangedFiles();
    if (Changes.IsEmpty())
    {
        return;
    }
    FAssetThumbnails::ForgetChanged(Thumbnails, *this);

    // New files become assets, as if they were imported
    bool bAdded = false;
    for (const FFileChange& Change : Changes)
    {
        bAdded = bAdded || (Change.Change == EFileChange::Added && !Change.Path.EndsWith(".meta"));
    }
    if (bAdded)
    {
        OnSceneFilesAdded();
    }

    // Each document that another program changed reopens, unless it has changes of its own to lose
    bool bOthersChanged = false;
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        bool bChanged = false;
        for (const FFileChange& Change : Changes)
        {
            bChanged = bChanged || File.IsChangedOnDisk(Change.Path);
        }
        if (!bChanged)
        {
            continue;
        }
        if (File.GetUnsavedCount() > 0)
        {
            SUI::Notify(EUINotify::Warning, FString::Format("{} changed on disk. Saving here writes over those changes; reopen it to take them.", File.GetName()));
            continue;
        }
        const bool bActive = Index == ActiveDocument;
        const TArray<MEntity> Before = bActive ? GetSelectedEntities() : TArray<MEntity>();
        TArray<FEntityId> Ids;
        for (const MEntity Entity : Before)
        {
            Ids.Add(Entity.GetId());
        }
        if (const TResult<int32> Opened = File.Open(File.GetReference()); Opened.IsError())
        {
            FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
            continue;
        }
        if (bActive)
        {
            TArray<MEntity> After;
            for (const FEntityId Id : Ids)
            {
                if (const MEntity Entity = Documents[Index]->GetWorld().FindById(Id); Entity.IsValid())
                {
                    After.Add(Entity);
                }
            }
            SelectMany(After);
        }
        FLog::Info(LogEditor, "Reopened {}: it changed on disk.", File.GetName());
        bOthersChanged = bOthersChanged || Index > 0;
    }

    // Changed prefab files, Prefabs/Ship/Objects/<id>.toml beside Prefabs/Ship/Ship.prefab: the scene's instances take their new values and keep their own
    bool bPrefabChanged = bOthersChanged;
    for (const FFileChange& Change : Changes)
    {
        const FString Folder = FPath::GetDirectory(FPath::GetDirectory(Change.Path));
        bPrefabChanged = bPrefabChanged || FFileSystem::IsFile(FPath::Combine(Folder, FString::Format("{}.{}", FPath::GetFileName(Folder), MPrefabLibrary::FileExtension)));
    }
    if (bPrefabChanged && !IsPlaying())
    {
        (void)FPrefabCommands::FollowPrefabs(Documents[0]->GetWorld(), Application->GetComponentTypes(), Application->GetPrefabs(), []()
        {
            return TResult<int32>(0);
        });
    }
}

void MEditor::OnSceneFilesAdded()
{
    const FString Content = Application->GetAssets().GetRegistry().GetContentDirectory();
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(Content); Imported.IsError())
    {
        FLog::Warning(LogEditor, "New content files cannot become assets: {}", Imported.GetError().Message);
    }
    if (const TResult<void> Rescanned = Application->GetAssets().RescanContent(); Rescanned.IsError())
    {
        FLog::Warning(LogEditor, "The content folder cannot be read again: {}", Rescanned.GetError().Message);
    }
}

void MEditor::StartBuild(bool bRun)
{
    if (Build.IsValid() && Build->IsBuilding())
    {
        SUI::Notify(EUINotify::Info, "A build is running already.");
        return;
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY, GetProjectFile(), BuildConfiguration.Get(), bRun ? EBuildTarget::Game : EBuildTarget::None, true);
    if (Started.IsError())
    {
        FLog::Error(LogBuild, "{}", Started.GetError().Message);
        SUI::Notify(EUINotify::Error, Started.GetError().Message);
        return;
    }
    Build = Started.StealValue();
    BuildErrors.SetNum(0);
    BuildLinePart.Clear();
}

void MEditor::CancelBuild()
{
    if (Build.IsValid() && Build->IsBuilding())
    {
        Build->Cancel();
    }
}

void MEditor::SetBuildConfiguration(FStringView Configuration)
{
    Application->SetUserSetting("editor.BuildConfiguration", Configuration);
}

FAssetCommandContext MEditor::GetAssetContext()
{
    return {
        .Assets = &Application->GetAssets().GetRegistry(),
        .Scene = &GetSceneDocument(),
        .Types = &Application->GetComponentTypes(),
        .ProjectFile = GetProjectFile(),
        .CanEdit = [this]()
        { return !IsPlaying(); },
        .OnChanged = [this]()
        { OnSceneFilesAdded(); },
    };
}

FString MEditor::GetProjectFile() const
{
    const FString Content = FPath::Normalize(Application->GetAssets().GetRegistry().GetContentDirectory());
    return FPath::Combine(FPath::GetDirectory(Content), FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
}

void MEditor::UpdateBuild()
{
    if (!Build.IsValid())
    {
        return;
    }
    const bool bWasBuilding = Build->IsBuilding();
    Build->Update();

    // Errors and warnings of the compiler go to the log, line by line
    BuildLinePart.Append(Build->TakeNewOutput());
    TArray<FString> Lines = BuildLinePart.Split("\n");
    BuildLinePart = Lines.IsEmpty() ? FString() : Lines.Last();
    if (!Lines.IsEmpty())
    {
        Lines.RemoveAt(Lines.Num() - 1);
    }
    for (const FString& Line : Lines)
    {
        if (Line.Contains("error:") || Line.Contains("Error ") || Line.StartsWith("FAILED"))
        {
            FLog::Error(LogBuild, "{}", Line);
            if (BuildErrors.Num() < 20 && Line.Contains("error:"))
            {
                BuildErrors.Add(Line);
            }
        }
        else if (Line.Contains("warning:"))
        {
            FLog::Warning(LogBuild, "{}", Line);
        }
    }

    // The end: a notice, and the question about a failed build
    if (bWasBuilding && !Build->IsBuilding())
    {
        switch (Build->GetState())
        {
        case EBuildState::Failed:
            FMainWindow::ShowBuildFailed(*this);
            break;
        case EBuildState::Canceled:
            break;
        case EBuildState::Launched:
            // The new editor has started and reopens the session; this one ends
            if (bRestartAfterBuild)
            {
                Application->RequestExit(0);
                break;
            }
            SUI::Notify(EUINotify::Success, Build->GetStatus());
            break;
        default:
            SUI::Notify(EUINotify::Success, Build->GetStatus());
            break;
        }
        bRestartAfterBuild = false;
    }
}

TResult<FCommandResult> MEditor::Restart(bool bRebuild)
{
    if (IsPlaying())
    {
        return MakeError("Stop the game first.");
    }
    for (const TUniquePtr<MEditorDocument>& Document : Documents)
    {
        if (Document->GetFile().GetUnsavedCount() > 0)
        {
            return MakeError("Save first (Ctrl S): the editor reopens the files as they are on disk.");
        }
    }
    if (Build.IsValid() && Build->IsBuilding())
    {
        return MakeError("A build is running already.");
    }
    if (const TResult<void> Saved = FEditorSessions::Save(CaptureSession(), ProjectName); Saved.IsError())
    {
        return Saved.GetError();
    }

    // The editor's own configuration, built with the engine's script, starts the new editor when it succeeds
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Configuration = "Debug";
#else
    static constexpr FStringView Configuration = "Development";
#endif
    if (bRebuild)
    {
        TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY, GetProjectFile(), Configuration, EBuildTarget::Editor);
        if (Started.IsError())
        {
            return Started.GetError();
        }
        Build = Started.StealValue();
        Build->SetLaunchArguments({"-RestoreSession"});
        BuildErrors.SetNum(0);
        BuildLinePart.Clear();
        bRestartAfterBuild = true;
        return FCommandResult{.Message = "Building the editor; it restarts with this scene and selection when the build succeeds."};
    }

    // Without a build, the same program starts again
#if defined(_WIN32)
    const FString Executable = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), FString::Format("{}Editor.exe", ProjectName));
#else
    const FString Executable = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), FString::Format("{}Editor", ProjectName));
#endif
    FProcessDesc Program;
    Program.Arguments = {Executable, "-RestoreSession"};
    Program.WorkingDirectory = FPath::GetDirectory(GetProjectFile());
    if (const TResult<void> Launched = MProcess::Launch(Program); Launched.IsError())
    {
        return Launched.GetError();
    }
    Application->RequestExit(0);
    return FCommandResult{.Message = "Restarting the editor."};
}

FEditorSession MEditor::CaptureSession()
{
    FEditorSession Session;
    Session.Scene = GetSceneDocument().IsUntitled() ? FString() : GetSceneDocument().GetReference();
    TArray<FString> Prefabs;
    for (int32 Index = 1; Index < Documents.Num(); ++Index)
    {
        Prefabs.Add(Documents[Index]->GetFile().GetReference());
    }
    Session.Prefabs = FString::Join(Prefabs, ";");
    Session.ActiveDocument = ActiveDocument;
    TArray<FString> Ids;
    for (const MEntity Entity : GetSelectedEntities())
    {
        if (Entity.GetId().IsValid())
        {
            Ids.Add(Entity.GetId().ToString());
        }
    }
    Session.Selection = FString::Join(Ids, ";");
    Session.Views = Viewport->WriteViews();
    return Session;
}

void MEditor::RestoreSession(const FEditorSession& Session)
{
    // The scene, unless it is the one open already, then the prefab tabs
    if (!Session.Scene.IsEmpty() && Session.Scene != GetSceneDocument().GetReference())
    {
        if (const TResult<int32> Opened = GetSceneDocument().Open(Session.Scene); Opened.IsError())
        {
            FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        }
    }
    for (const FString& Prefab : Session.Prefabs.Split(";", true))
    {
        if (const TResult<int32> Opened = OpenPrefabDocument(Prefab); Opened.IsError())
        {
            FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        }
    }
    ActivateDocument(FMath::Clamp(Session.ActiveDocument, 0, Documents.Num() - 1));

    // The selection, by the entities' lasting ids
    TArray<MEntity> Entities;
    for (const FString& Id : Session.Selection.Split(";", true))
    {
        if (const TOptional<FEntityId> Parsed = FEntityId::Parse(Id))
        {
            if (const MEntity Entity = GetShownWorld().FindById(Parsed.GetValue()); Entity.IsValid())
            {
                Entities.Add(Entity);
            }
        }
    }
    SelectMany(Entities);
    Viewport->ReadViews(Session.Views);
    FLog::Info(LogEditor, "Restored the session: {}, {} {} open, {} selected.", Session.Scene.IsEmpty() ? FString("an untitled scene") : Session.Scene, Documents.Num(), Documents.Num() == 1 ? "tab" : "tabs", Entities.Num());
}

TResult<FCommandResult> MEditor::SetStartupScene()
{
    // The scene's asset, then the project file beside the content folder
    const MAssetRegistry& Registry = Application->GetAssets().GetRegistry();
    const FAssetEntry* Found = nullptr;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        Found = FPath::Normalize(Entry.SourcePath) == FPath::Normalize(GetSceneDocument().GetSceneFile()) ? Registry.Find(Entry.Id) : Found;
    }
    if (Found == nullptr)
    {
        return MakeError("{} is not an asset yet; save it with a name first.", GetSceneDocument().GetName());
    }
    const FString ProjectFile = FPath::Combine(FPath::GetDirectory(FPath::Normalize(Registry.GetContentDirectory())), FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
    TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    if (Project.IsError())
    {
        return Project.GetError();
    }
    Project->StartupScene = Found->Id;
    if (const TResult<void> Saved = FProjects::SaveDescriptor(*Project, ProjectFile); Saved.IsError())
    {
        return Saved.GetError();
    }
    StartupScene = Found->Id;
    return FCommandResult{.Message = FString::Format("{} is the startup scene of {}.", GetSceneDocument().GetName(), ProjectName)};
}

void MEditor::OpenFirstScene()
{
    // -Scene=Scenes/Arena, or the scene that the project file names
    FString Reference = Application->GetCommandLine().GetValue("Scene").Get(FString());
    if (Reference.IsEmpty() && StartupScene.IsValid())
    {
        if (const FAssetEntry* const Entry = Application->GetAssets().GetRegistry().Find(StartupScene))
        {
            const FString Content = FPath::Normalize(Application->GetAssets().GetRegistry().GetContentDirectory());
            const FString Folder = FPath::Normalize(FPath::GetDirectory(Entry->SourcePath));
            Reference = Folder.StartsWith(Content) ? Folder.Mid(Content.Len() + 1) : Folder;
        }
        else
        {
            FLog::Warning(LogEditor, "The project's startup scene {} is not among its assets.", StartupScene.ToString());
        }
    }
    if (Reference.IsEmpty())
    {
        GetSceneDocument().New();
        return;
    }
    if (const TResult<int32> Opened = GetSceneDocument().Open(Reference); Opened.IsError())
    {
        FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        GetSceneDocument().New();
        return;
    }
    FLog::Info(LogEditor, "Opened the scene {}.", GetSceneDocument().GetName());
}

void MEditor::RegisterCommands()
{
    // The scene's commands, and the world's, which change the edit world only while the game does not play
    FSceneCommands::Register(*Commands,
        {
            .GetScene = [this]() -> MSceneDocument&
            {
                return GetSceneDocument();
            },
            .GetDocuments = [this]()
            {
                TArray<MSceneDocument*> Files;
                for (const TUniquePtr<MEditorDocument>& Document : Documents)
                {
                    Files.Add(&Document->GetFile());
                }
                return Files;
            },
            .CanEdit = [this]()
            {
                return !IsPlaying();
            },
            .OnSceneAdded = [this]()
            {
                OnSceneFilesAdded();
            },
            .OpenPrefab = [this](FStringView Reference)
            {
                return OpenPrefabDocument(Reference);
            },
        });
    FWorldCommands::Register(*Commands,
        {
            .Types = &Application->GetComponentTypes(),
            .Prefabs = &Application->GetPrefabs(),
            .Meshes = &Application->GetAssets().GetLoader(),
            .CanEdit = [this]()
            { return !IsPlaying(); },
            .GetSelection = [this]()
            { return GetSelection(); },
            .GetSelectedEntities = [this]()
            { return GetSelectedEntities(); },
            .Select = [this](MEntity Entity)
            { Select(Entity); },
            .SelectMany = [this](TArrayView<const MEntity> Entities)
            { SelectMany(Entities); },
            .GetNewLocation = [this]()
            { return GetViewCenter(); },
            .GetClipboard = []()
            { return SUI::GetClipboard(); },
            .SetClipboard = [](FStringView Text)
            { SUI::CopyToClipboard(Text); },
        });

    // The asset commands change files; the registry scans the content folder again after each
    FAssetCommands::Register(*Commands, GetAssetContext());
    FPrefabCommands::Register(*Commands,
        {
            .Prefabs = &Application->GetPrefabs(),
            .Assets = &Application->GetAssets().GetRegistry(),
            .Types = &Application->GetComponentTypes(),
            .CanEdit = [this]()
            { return !IsPlaying(); },
            .OnChanged = [this]()
            { OnSceneFilesAdded(); },
            .Select = [this](MEntity Entity)
            { Select(Entity); },
            .GetNewLocation = [this]()
            { return GetViewCenter(); },
        });

    // Undo and redo, which the play world does not have
    Commands->Register({
        .Id = "edit.undo",
        .Title = "Undo",
        .Category = "Edit",
        .Description = "Takes back the last change to the edit world.",
        .Shortcut = "Ctrl Z",
        .CanRun = [this]()
        { return !IsPlaying() && GetTransactions().CanUndo(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount() - 1).Title;
            GetTransactions().Undo();
            return FCommandResult{.Message = FString::Format("Undid {}.", Title)};
        },
    });
    Commands->Register({
        .Id = "edit.redo",
        .Title = "Redo",
        .Category = "Edit",
        .Description = "Makes the last change that was undone again.",
        .Shortcut = "Ctrl Y",
        .CanRun = [this]()
        { return !IsPlaying() && GetTransactions().CanRedo(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount()).Title;
            GetTransactions().Redo();
            return FCommandResult{.Message = FString::Format("Redid {}.", Title)};
        },
    });
    Commands->Register({
        .Id = "palette.open",
        .Title = "Run a Command",
        .Category = "Edit",
        .Description = "Opens the command palette, to find any command by name and run it.",
        .Shortcut = "Ctrl K",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            OpenCommandPalette();
            return FCommandResult{};
        },
    });

    // The play controls
    Commands->Register({
        .Id = "play.start",
        .Title = "Play in Editor",
        .Category = "Play",
        .Description = "Runs the game in the viewport, in a world of its own. The edit world stays as it is. --simulate runs it without the game's controls, with the view free; --here starts the player in the middle of the view.",
        .Shortcut = "Alt P",
        .Inputs = {{.Name = "simulate", .Type = "bool", .Description = "Run the world without giving the game its controls"}, {.Name = "here", .Type = "bool", .Description = "Start the player in the middle of the view"}},
        .CanRun = [this]()
        { return !IsPlaying(); },
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const auto IsOn = [&Arguments](FStringView Name)
            {
                const FString* const Value = Arguments.Find(Name);
                return Value != nullptr && *Value != "false";
            };
            const bool bSimulate = IsOn("simulate");
            Play(bSimulate, IsOn("here") ? TOptional<FVector>(GetViewCenter()) : TOptional<FVector>());
            return FCommandResult{.Message = FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName)};
        },
    });
    Commands->Register({
        .Id = "play.eject",
        .Title = "Eject or Possess",
        .Category = "Play",
        .Description = "While the game plays, leaves its camera for the editor's free view, muting its controls; again, gives the game its view and controls back.",
        .Shortcut = "F8",
        .CanRun = [this]()
        { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            SetEjected(!bEjected);
            return FCommandResult{.Message = bEjected ? FString("Ejected: the view is free, and the game's controls are muted.") : FString("Possessed: the game has its view and controls.")};
        },
    });
    Commands->Register({
        .Id = "play.timeScale",
        .Title = "Set Time Scale",
        .Category = "Play",
        .Description = "Sets how fast game time runs, for this run of the editor: 0.5 is half speed, 1 is normal.",
        .Inputs = {{.Name = "scale", .Type = "number", .bRequired = true, .Description = "From 0 to 10"}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const TOptional<double> Scale = Arguments.Find("scale")->ToDouble();
            if (!Scale.IsSet() || Scale.GetValue() < 0.0 || Scale.GetValue() > 10.0)
            {
                return MakeError("The time scale must be a number from 0 to 10, not '{}'.", *Arguments.Find("scale"));
            }
            SetTimeScale(static_cast<float>(Scale.GetValue()));
            return FCommandResult{.Message = FString::Format("Time scale {}.", GetTimeScale())};
        },
    });
    Commands->Register({
        .Id = "play.pause",
        .Title = "Pause or Resume",
        .Category = "Play",
        .Description = "Pauses the game, or lets it run again.",
        .CanRun = [this]()
        { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            TogglePause();
            return FCommandResult{.Message = bPaused ? FString("Paused.") : FString("Running.")};
        },
    });
    Commands->Register({
        .Id = "play.step",
        .Title = "Step One Frame",
        .Category = "Play",
        .Description = "While paused, runs the game for one fixed step.",
        .CanRun = [this]()
        { return IsPlaying() && bPaused; },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            Step();
            return FCommandResult{};
        },
    });
    Commands->Register({
        .Id = "play.stop",
        .Title = "Stop",
        .Category = "Play",
        .Description = "Ends the game or the prefab's simulation and throws the play world away; the edit world shows again.",
        .Shortcut = "Esc",
        .CanRun = [this]()
        { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            Stop();
            return FCommandResult{.Message = "Stopped."};
        },
    });
    Commands->Register({
        .Id = "prefab.simulate",
        .Title = "Simulate Prefab",
        .Category = "Play",
        .Description = "Runs a copy of the open prefab in the play world, with its physics, flipbooks and behaviors but no game. Stop throws the copy away.",
        .CanRun = [this]()
        { return !IsPlaying() && ActiveDocument > 0; },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            SimulatePrefab();
            return FCommandResult{.Message = FString::Format("Simulating {}.", GetScene().GetReference())};
        },
    });
    Commands->Register({
        .Id = "scene.setStartup",
        .Title = "Set as Startup Scene",
        .Category = "Scene",
        .Description = "Makes the open scene the one the game starts in and the editor opens, in the project file.",
        .CanRun = [this]()
        { return !GetSceneDocument().IsUntitled(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            return SetStartupScene();
        },
    });
    // Building, and the Content Browser
    Commands->Register({
        .Id = "build.run",
        .Title = "Build & Run",
        .Category = "Build",
        .Description = "Builds the game with the chosen configuration, then starts it in its own window.",
        .Shortcut = "Ctrl B",
        .CanRun = [this]()
        { return !Build.IsValid() || !Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            StartBuild(true);
            return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, BuildConfiguration.Get())};
        },
    });
    Commands->Register({
        .Id = "build.build",
        .Title = "Build",
        .Category = "Build",
        .Description = "Builds the game with the chosen configuration, without starting it.",
        .Shortcut = "Ctrl Shift B",
        .CanRun = [this]()
        { return !Build.IsValid() || !Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            StartBuild(false);
            return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, BuildConfiguration.Get())};
        },
    });
    Commands->Register({
        .Id = "build.cancel",
        .Title = "Cancel Build",
        .Category = "Build",
        .Description = "Stops the running build.",
        .CanRun = [this]()
        { return Build.IsValid() && Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            CancelBuild();
            return FCommandResult{.Message = "Canceled the build."};
        },
    });
    Commands->Register({
        .Id = "editor.restart",
        .Title = "Restart Editor",
        .Category = "Build",
        .Description = "Starts the editor again, as after building it elsewhere, reopening the scene, the prefab tabs, the selection and the views. Needs everything saved.",
        .CanRun = [this]()
        { return !IsPlaying(); },
        .Run = [this](const MCommandArguments&)
        {
            return Restart(false);
        },
    });
    Commands->Register({
        .Id = "editor.rebuildRestart",
        .Title = "Rebuild and Restart Editor",
        .Category = "Build",
        .Description = "Builds the editor with the project's code, then starts it again, reopening the scene, the prefab tabs, the selection and the views. Needs everything saved.",
        .Shortcut = "Ctrl Alt R",
        .CanRun = [this]()
        { return !IsPlaying() && (!Build.IsValid() || !Build->IsBuilding()); },
        .Run = [this](const MCommandArguments&)
        {
            return Restart(true);
        },
    });
    Commands->Register({
        .Id = "content.toggle",
        .Title = "Show or Hide Content",
        .Category = "View",
        .Description = "Opens the Content Browser and brings it to the front, or closes it when it is in front already.",
        .Shortcut = "Ctrl Space",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            MUIContext& UI = Application->GetUI();
            if (UI.IsPanelShown("Assets.ContentBrowser"))
            {
                UI.GetPanels().SetOpen("Assets.ContentBrowser", false);
            }
            else
            {
                UI.FocusPanel("Assets.ContentBrowser");
            }
            return FCommandResult{};
        },
    });
    Commands->Register({
        .Id = "content.browse",
        .Title = "Browse to Asset",
        .Category = "View",
        .Description = "Shows an asset in the Content Browser, selected, with its references.",
        .Inputs = {{.Name = "asset", .Type = "asset id or path", .bRequired = true}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("asset"), Application->GetAssets().GetRegistry());
            if (Entry.IsError())
            {
                return Entry.GetError();
            }
            Application->GetUI().FocusPanel("Assets.ContentBrowser");
            ContentBrowser->BrowseTo(Entry->Id);
            return FCommandResult{};
        },
    });
    Commands->Register({
        .Id = "panel.show",
        .Title = "Show Panel",
        .Category = "View",
        .Description = "Opens a panel and brings it to the front, such as --panel=Scene.WorldSettings.",
        .Inputs = {{.Name = "panel", .Type = "panel id", .bRequired = true}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString& Id = *Arguments.Find("panel");
            MUIContext& UI = Application->GetUI();
            if (UI.GetPanels().FindDesc(Id) == nullptr)
            {
                return MakeError("No panel has the id '{}'. The Window menu lists the panels.", Id);
            }
            UI.FocusPanel(Id);
            return FCommandResult{.Message = FString::Format("Showed {}.", Id)};
        },
    });
    Commands->Register({
        .Id = "file.quit",
        .Title = "Quit",
        .Category = "File",
        .Description = "Closes the editor.",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
        {
            FSceneDialogs::Quit(*this);
            return FCommandResult{};
        },
    });

    // Each command also runs from the console, by its id, as the palette shows it
    MConsole& Console = Application->GetConsole();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        const FString Id = Command.Id;
        Console.RegisterCommand({
            .Name = Id,
            .Arguments = MCommands::GetUsage(Command).Mid(Id.Len()).TrimStartAndEnd(),
            .Description = Command.Title,
            .Run = [this, Id](MConsole& InConsole, TArrayView<const FString> Words)
            {
                const TResult<MCommandArguments> Arguments = MCommandArguments::Parse(Words);
                const TResult<FCommandResult> Result = Arguments.IsOk() ? Commands->Run(Id, *Arguments, EChangeSource::Console) : TResult<FCommandResult>(Arguments.GetError());
                if (Result.IsError())
                {
                    InConsole.Print(Result.GetError().Message, EConsoleTone::Warning);
                }
                else if (!Result->Message.IsEmpty())
                {
                    InConsole.Print(Result->Message);
                }
            },
        });
        ConsoleCommands.Add(Id);
    }

    // Selecting is no change to the world, so it is a console command only
    Console.RegisterCommand({
        .Name = "select",
        .Arguments = "<name>[, <name>...]",
        .Description = "Select entities of the shown world by name or # and number, separated by commas; the last one is the primary",
        .Run = [this](MConsole& InConsole, TArrayView<const FString> Arguments)
        {
            FString Names;
            for (const FString& Word : Arguments)
            {
                Names.Append(Names.IsEmpty() ? FStringView() : FStringView(" "));
                Names.Append(Word);
            }
            if (Names.IsEmpty())
            {
                Select(MEntity());
                InConsole.Print("select needs a name, such as select Ship, or several, such as select Rock, Ship.", EConsoleTone::Warning);
                return;
            }
            TArray<MEntity> Found;
            for (const FString& Name : Names.Split(",", true))
            {
                const TResult<MEntity> Entity = FWorldCommands::FindEntity(GetShownWorld(), Name.View().TrimStartAndEnd());
                if (Entity.IsError())
                {
                    InConsole.Print(Entity.GetError().Message, EConsoleTone::Warning);
                    continue;
                }
                Found.Remove(*Entity);
                Found.Add(*Entity);
            }
            SelectMany(Found);
            InConsole.Print(FString::Format("Selected {} {}.", Found.Num(), Found.Num() == 1 ? "entity" : "entities"));
        },
    });
    ConsoleCommands.Add("select");
}

void MEditor::RegisterShortcutSettings()
{
    // keys.entity.duplicate = "Ctrl D": files, the console and Project Settings can change it
    MSettings& Settings = Application->GetSettings();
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
        const FCommandDesc* const Command = Commands->Find(Id);
        const TSetting<FString> Keys = Settings.Register<FString>(
            {
                .Name = Name,
                .Description = FString::Format("The keys of {}: modifiers then a key, such as Ctrl Shift D; empty for none", Command->Title),
                .OnChanged = [this, Id, Name]()
                {
                    if (const TOptional<FSettingInfo> Info = Application->GetSettings().FindSetting(Name))
                    {
                        Commands->SetShortcut(Id, Info->Value);
                    }
                },
            },
            Command->Shortcut);
        Commands->SetShortcut(Id, Keys.Get());
        ShortcutSettings.Add(Name);
    }
}

void MEditor::HoldShortcuts()
{
    ShortcutsHeldFrame = Application->GetFrameCount();
}

void MEditor::HoldShortcut(FStringView Shortcut)
{
    HeldShortcut = FString(Shortcut);
    ShortcutHeldFrame = Application->GetFrameCount();
}

void MEditor::RunShortcuts()
{
    // While something held the keys this frame or the last, they run nothing
    if (ShortcutsHeldFrame.IsSet() && Application->GetFrameCount() <= ShortcutsHeldFrame.GetValue() + 1)
    {
        return;
    }

    // While the game has the keyboard, only the play controls listen, so Esc still stops it
    const bool bGameHasKeys = IsPlaying() && !SUI::WantsKeyboard();
    const bool bOneHeld = ShortcutHeldFrame.IsSet() && Application->GetFrameCount() <= ShortcutHeldFrame.GetValue() + 1;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (Command.Shortcut.IsEmpty() || (bGameHasKeys && Command.Category != "Play") || (bOneHeld && Command.Shortcut == HeldShortcut) || !SUI::IsShortcutPressed(Command.Shortcut) || !Commands->CanRun(Command.Id))
        {
            continue;
        }

        // Saving and opening go through their dialogs, which ask for what they need
        if (Command.Id == "file.saveAll")
        {
            FSceneDialogs::SaveAll(*this);
        }
        else if (Command.Id == "scene.open")
        {
            FSceneDialogs::ShowOpen(*this);
        }
        else
        {
            RunCommand(Command.Id);
        }
        return;
    }
}

MApplication& MEditor::GetApplication() const
{
    ENGINE_CHECKF(Application != nullptr, "The editor's application is used before OnStart or after OnShutdown.");
    return *Application;
}
