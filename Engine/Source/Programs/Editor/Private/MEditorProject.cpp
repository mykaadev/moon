#include "MEditor.h"

#include "Application/MApplication.h"
#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MainWindow/Library/FMainWindow.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MProcess.h"
#include "Prefabs/MPrefabLibrary.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"
#include "Restart/Data/FEditorSession.h"
#include "Restart/Library/FEditorSessions.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/UI/SViewportPanel.h"

void MEditor::FollowContentChanges()
{
    const TArray<FFileChange>& Changes = Application->GetAssetRegistry().GetChangedFiles();
    if (Changes.IsEmpty())
    {
        return;
    }
    FAssetThumbnails::ForgetChanged(Thumbnails, *this);

    // New files become assets, as if they were imported
    const auto IsNewFile = [](const FFileChange& Change)
    {
        return Change.Change == EFileChange::Added && !Change.Path.EndsWith(".meta");
    };
    if (Changes.ContainsByPredicate(IsNewFile))
    {
        OnSceneFilesAdded();
    }

    // Each document that another program changed reopens, unless it has changes of its own to lose
    bool bOthersChanged = false;
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        bOthersChanged = (ReopenChangedDocument(Index, Changes) && Index > 0) || bOthersChanged;
    }

    // Changed prefab files, Prefabs/Ship/Objects/<id>.toml beside Prefabs/Ship/Ship.prefab: the scene's instances take
    // their new values and keep their own
    const auto IsPrefabFile = [](const FFileChange& Change)
    {
        const FString Folder = FPath::GetDirectory(FPath::GetDirectory(Change.Path));
        return FFileSystem::IsFile(FPath::Combine(
            Folder, FString::Format("{}.{}", FPath::GetFileName(Folder), MPrefabLibrary::FileExtension)));
    };
    const bool bPrefabChanged = bOthersChanged || Changes.ContainsByPredicate(IsPrefabFile);
    if (bPrefabChanged && !IsPlaying())
    {
        (void)FPrefabCommands::FollowPrefabs(Documents[0]->GetWorld(), Application->GetComponentTypes(), Application->GetPrefabs(), []()
        {
            return TResult<int32>(0);
        });
    }
}

bool MEditor::ReopenChangedDocument(int32 Index, const TArray<FFileChange>& Changes)
{
    MSceneDocument& File = Documents[Index]->GetFile();
    const auto IsThisFile = [&File](const FFileChange& Change)
    {
        return File.IsChangedOnDisk(Change.Path);
    };
    if (!Changes.ContainsByPredicate(IsThisFile))
    {
        return false;
    }
    if (File.GetUnsavedCount() > 0)
    {
        SUI::Notify(EUINotify::Warning,
            FString::Format(
                "{} changed on disk. Saving here writes over those changes; reopen it to take them.", File.GetName()));
        return false;
    }

    // The active document keeps its selection, by the entities' lasting ids
    const bool bActive = Index == ActiveDocument;
    TArray<FEntityId> Ids;
    for (const MEntity Entity : bActive ? GetSelectedEntities() : TArray<MEntity>())
    {
        Ids.Add(Entity.GetId());
    }
    if (const TResult<int32> Opened = File.Open(File.GetReference()); Opened.IsError())
    {
        FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        return false;
    }
    if (bActive)
    {
        const TArray<MEntity> Found = FindByIds(Documents[Index]->GetWorld(), Ids);
        SelectMany(Found);
    }
    FLog::Info(LogEditor, "Reopened {}: it changed on disk.", File.GetName());
    return true;
}

TArray<MEntity> MEditor::FindByIds(MWorld& World, TArrayView<const FEntityId> Ids)
{
    TArray<MEntity> Entities;
    for (const FEntityId Id : Ids)
    {
        if (const MEntity Entity = World.FindById(Id); Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

void MEditor::OnSceneFilesAdded()
{
    const FString Content = Application->GetAssetRegistry().GetContentDirectory();
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(Content); Imported.IsError())
    {
        FLog::Warning(LogEditor, "New content files cannot become assets: {}", Imported.GetError().Message);
    }
    if (const TResult<void> Rescanned = Application->GetAssetRegistry().Rescan(); Rescanned.IsError())
    {
        FLog::Warning(LogEditor, "The content folder cannot be read again: {}", Rescanned.GetError().Message);
    }
}

void MEditor::StartBuild(bool bRun)
{
    if (IsBuilding())
    {
        SUI::Notify(EUINotify::Info, "A build is running already.");
        return;
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::Create(ENGINE_DIRECTORY, GetProjectFile(),
        BuildConfiguration.Get(), bRun ? EBuildTarget::Game : EBuildTarget::None, true);
    if (Started.IsError())
    {
        FLog::Error(LogBuild, "{}", Started.GetError().Message);
        SUI::Notify(EUINotify::Error, Started.GetError().Message);
        return;
    }
    TakeBuild(Started.StealValue());
}

void MEditor::TakeBuild(TUniquePtr<MProjectBuildTask> Started)
{
    Build = MoveTemp(Started);
    BuildErrors.SetNum(0);
    BuildLinePart.Clear();
}

bool MEditor::IsBuilding() const
{
    return Build.IsValid() && Build->IsBuilding();
}

void MEditor::CancelBuild()
{
    if (IsBuilding())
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
    const auto CanEdit = [this]()
    {
        return !IsPlaying();
    };
    const auto OnFilesAdded = [this]()
    {
        OnSceneFilesAdded();
    };

    return {
        .Assets = &Application->GetAssetRegistry(),
        .Scene = &GetSceneDocument(),
        .Types = &Application->GetComponentTypes(),
        .ProjectFile = GetProjectFile(),
        .CanEdit = CanEdit,
        .OnChanged = OnFilesAdded,
    };
}

FString MEditor::GetProjectFile() const
{
    const FString Content = FPath::Normalize(Application->GetAssetRegistry().GetContentDirectory());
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
    LogBuildOutput();
    if (bWasBuilding && !Build->IsBuilding())
    {
        FinishBuild();
    }
}

void MEditor::LogBuildOutput()
{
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
}

void MEditor::FinishBuild()
{
    // A notice, the question about a failed build, or the end of this editor when the new one has started
    switch (Build->GetState())
    {
    case EBuildState::Failed:
        FMainWindow::ShowBuildFailed(*this);
        break;
    case EBuildState::Canceled:
        break;
    case EBuildState::Launched:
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

TResult<FCommandResult> MEditor::Restart(bool bRebuild)
{
    if (IsPlaying())
    {
        return MakeError("Stop the game first.");
    }
    if (HasUnsavedChanges())
    {
        return MakeError("Save first (Ctrl S): the editor reopens the files as they are on disk.");
    }
    if (IsBuilding())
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
        TResult<TUniquePtr<MProjectBuildTask>> Started =
            MProjectBuildTask::Create(ENGINE_DIRECTORY, GetProjectFile(), Configuration, EBuildTarget::Editor);
        if (Started.IsError())
        {
            return Started.GetError();
        }
        TakeBuild(Started.StealValue());
        Build->SetLaunchArguments({"-RestoreSession"});
        bRestartAfterBuild = true;
        return FCommandResult{.Message = "Building the editor; it restarts with this scene and selection when the build succeeds."};
    }

    // Without a build, the same program starts again
    const FString Executable = FPath::Combine(FPlatformPaths::GetExecutableDirectory(),
        FPlatformPaths::GetExecutableFileName(FProjects::GetEditorTargetName(ProjectName)));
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
    TArray<FEntityId> Ids;
    for (const FString& Id : Session.Selection.Split(";", true))
    {
        if (const TOptional<FEntityId> Parsed = FEntityId::Parse(Id))
        {
            Ids.Add(Parsed.GetValue());
        }
    }
    const TArray<MEntity> Entities = FindByIds(GetShownWorld(), Ids);
    SelectMany(Entities);
    Viewport->ReadViews(Session.Views);
    FLog::Info(LogEditor, "Restored the session: {}, {} open, {} selected.",
        Session.Scene.IsEmpty() ? FString("an untitled scene") : Session.Scene,
        FString::FormatCount(Documents.Num(), "tab", "tabs"), Entities.Num());
}

TResult<FCommandResult> MEditor::SetStartupScene()
{
    // The scene's asset, then the project file beside the content folder
    const MAssetRegistry& Registry = Application->GetAssetRegistry();
    const FString SceneFile = FPath::Normalize(GetSceneDocument().GetSceneFile());
    TOptional<FAssetId> Scene;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        if (FPath::Normalize(Entry.SourcePath) == SceneFile)
        {
            Scene = Entry.Id;
        }
    }
    if (!Scene.IsSet())
    {
        return MakeError("{} is not an asset yet; save it with a name first.", GetSceneDocument().GetName());
    }
    const FString ProjectFile = GetProjectFile();
    TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    if (Project.IsError())
    {
        return Project.GetError();
    }
    Project->StartupScene = *Scene;
    if (const TResult<void> Saved = FProjects::SaveDescriptor(*Project, ProjectFile); Saved.IsError())
    {
        return Saved.GetError();
    }
    StartupScene = *Scene;
    return FCommandResult{.Message = FString::Format("{} is the startup scene of {}.", GetSceneDocument().GetName(), ProjectName)};
}

void MEditor::OpenFirstScene()
{
    // -Scene=Scenes/Arena, or the scene that the project file names
    FString Reference = Application->GetCommandLine().GetValue("Scene").Get(FString());
    if (Reference.IsEmpty() && StartupScene.IsValid())
    {
        if (const FAssetEntry* const Entry = Application->GetAssetRegistry().Find(StartupScene))
        {
            const FString Content = FPath::Normalize(Application->GetAssetRegistry().GetContentDirectory());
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
