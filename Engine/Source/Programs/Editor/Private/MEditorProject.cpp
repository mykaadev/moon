#include "MEditor.h"

#include "Application/MApplication.h"
#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "GraphEditor/Library/FGraphEditor.h"
#include "Graphs/MGraphKinds.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MProcess.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "Projects/Library/FProjects.h"
#include "Restart/Library/FEditorSessions.h"
#include "SceneEditing/MSceneDocument.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"
#include "World/FWorldAssetTypes.h"

void MEditor::FollowContentChanges()
{
    FAssetThumbnails::ForgetChanged(*this);
    const TArray<FFileChange>& Changes = Application->GetSubsystem<MAssetRegistry>().GetChangedFiles();
    if (Changes.IsEmpty())
    {
        return;
    }

    // New files become assets, as if they were imported. The registry already scanned the new assets and entities.
    // One that changed is still there because the program that wrote it had it open
    const auto IsAdded = [](const FFileChange& Change)
    {
        return Change.Change == EFileChange::Added;
    };
    const auto IsNewFile = [](const FFileChange& Change)
    {
        return Change.Change != EFileChange::Removed && !FAssetFile::IsAssetPath(Change.Path) && !FScene::IsEntityFile(Change.Path);
    };
    if (Changes.ContainsByPredicate(IsNewFile))
    {
        OnSceneFilesAdded();
    }

    // A prefab that is back could not be found by its id before
    if (Changes.ContainsByPredicate(IsAdded))
    {
        FollowChangedPrefabs();
    }

    // Each document that another program changed reopens, unless it has changes of its own to lose
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        (void)ReopenChangedDocument(Index, Changes);
    }

    // A document whose asset file changed takes its asset id again
    const auto IsMetaFile = [](const FFileChange& Change)
    {
        return FAssetFile::IsAssetPath(Change.Path);
    };
    if (Changes.ContainsByPredicate(IsMetaFile))
    {
        for (const TUniquePtr<MEditorDocument>& Document : Documents)
        {
            Document->GetFile().ReadAssetId();
        }
    }
}

void MEditor::FollowChangedPrefabs()
{
    // A changed prefab is its asset file or one of its entity files. So is a scene, which has instances only when it was read
    const MAssetRegistry& Assets = Application->GetSubsystem<MAssetRegistry>();
    MPrefabLibrary& Prefabs = Application->GetSubsystem<MPrefabLibrary>();
    const auto IsPrefabFile = [&Assets, &Prefabs](const FFileChange& Change)
    {
        if (FScene::IsEntityFile(Change.Path))
        {
            const FAssetEntry* const Owner = Assets.FindAsset(FScene::GetOwner(Change.Path));
            return Owner != nullptr && (Owner->Type == FWorldAssetTypes::Prefab || Prefabs.HasRead(Owner->Id));
        }
        if (!FAssetFile::IsAssetPath(Change.Path) || !FFileSystem::IsFile(Change.Path))
        {
            return false;
        }
        const FAssetMeta Meta = FAssetFile::LoadMetaOf(Change.Path);
        return Meta.Type == FWorldAssetTypes::Prefab.GetText() || Prefabs.HasRead(Meta.Id);
    };
    if (!Assets.GetChangedFiles().ContainsByPredicate(IsPrefabFile))
    {
        Prefabs.Forget();
        return;
    }
    TArray<MWorld*> Worlds;
    for (const TUniquePtr<MEditorDocument>& Document : Documents)
    {
        Worlds.Add(&Document->GetWorld());
    }
    (void)FPrefabCommands::FollowPrefabs(Worlds, Application->GetComponentTypes(), Prefabs, []()
    {
        return TResult<int32>(0);
    });
}

bool MEditor::ReopenChangedDocument(int32 Index, const TArray<FFileChange>& Changes)
{
    MSceneDocument& File = Documents[Index]->GetFile();
    const auto IsThisFile = [&File](const FFileChange& Change)
    {
        return File.IsChangedOnDisk(Change.Path);
    };
    const bool bChanged = Changes.ContainsByPredicate(IsThisFile);
    if (!bChanged && !File.HasReturnedPrefab())
    {
        return false;
    }
    if (File.GetUnsavedCount() > 0)
    {
        SUI::Notify(EUINotify::Warning,
            bChanged ? FString::Format("{} changed on disk. Saving asks which changes to keep.", File.GetName())
                     : FString::Format("A prefab that {} needs is back. Save and open it again to see its instances "
                                       "whole.",
                           File.GetName()));
        return false;
    }

    // The active document keeps its selection, by the entities' lasting ids. While the game plays the selection is in the
    // game's world, and Stop finds the entities again in the reopened one
    const bool bActive = Index == ActiveDocument && !IsPlaying();
    TArray<FEntityId> Ids;
    for (const MEntity Entity : bActive ? GetSelectedEntities() : TArray<MEntity>())
    {
        Ids.Add(Entity.GetId());
    }
    if (const TResult<int32> Opened = File.Open(File.GetSceneFile()); Opened.IsError())
    {
        FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        return false;
    }
    if (bActive)
    {
        const TArray<MEntity> Found = FindByIds(Documents[Index]->GetWorld(), Ids);
        SelectMany(Found);
    }
    const FStringView Reason = bChanged ? "it changed on disk" : "a missing prefab is back";
    FLog::Info(LogEditor, "Reopened {}: {}.", File.GetName(), Reason);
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
    const MAssetRegistry& Assets = Application->GetSubsystem<MAssetRegistry>();
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(Assets.GetContentDirectory(), Assets.GetAssetTypes());
        Imported.IsError())
    {
        FLog::Warning(LogEditor, "New content files cannot become assets: {}", Imported.GetError().Message);
    }
    if (const TResult<void> Rescanned = Application->GetSubsystem<MAssetRegistry>().Rescan(); Rescanned.IsError())
    {
        FLog::Warning(LogEditor, "The content folder cannot be read again: {}", Rescanned.GetError().Message);
    }
}

FAuthoringCommandContext MEditor::MakeAuthoringContext()
{
    FAuthoringCommandContext Context;
    Context.GetScene = [this]() -> MSceneDocument&
    {
        return GetSceneDocument();
    };
    Context.Assets = &Application->GetSubsystem<MAssetRegistry>();
    Context.AssetHistory = &AssetHistory;
    Context.Types = &Application->GetComponentTypes();
    Context.GraphKinds = &Application->GetRegistries().GetRegistry<MGraphKinds>();
    Context.CheckGraph = [this](const MGraph& Graph, TArray<FGraphProblem>& Out)
    {
        FGraphEditor::Check(*this, Graph, Out);
    };
    Context.Prefabs = &Application->GetSubsystem<MPrefabLibrary>();
    Context.Meshes = &Application->GetSubsystem<MAssetLoader>();
    Context.ProjectFile = GetProjectFile();
    Context.GetDocuments = [this]()
    {
        TArray<MSceneDocument*> Files;
        for (const TUniquePtr<MEditorDocument>& Document : Documents)
        {
            Files.Add(&Document->GetFile());
        }
        return Files;
    };
    Context.OpenPrefab = [this](FStringView File)
    {
        return OpenPrefabDocument(File);
    };
    Context.OnSceneOpened = [this]()
    {
        ActivateDocument(0);
    };
    Context.GetShownWorld = [this]() -> MWorld&
    {
        return GetShownWorld();
    };
    Context.CanEdit = [this]()
    {
        return CanEdit();
    };

    // The registry scans the content folder again after files change
    Context.OnFilesChanged = [this]()
    {
        OnSceneFilesAdded();
        Application->GetSubsystem<MAssetRegistry>().PollSoon();
    };
    Context.GetSelection = [this]()
    {
        return GetSelection();
    };
    Context.GetSelectedEntities = [this]()
    {
        return GetSelectedEntities();
    };
    Context.Select = [this](MEntity Entity)
    {
        Select(Entity);
    };
    Context.SelectMany = [this](TArrayView<const MEntity> Entities)
    {
        SelectMany(Entities);
    };
    Context.GetNewLocation = [this]()
    {
        return GetViewCenter();
    };
    Context.GetClipboard = []()
    {
        return SUI::GetClipboard();
    };
    Context.SetClipboard = [](FStringView Text)
    {
        SUI::CopyToClipboard(Text);
    };
    return Context;
}

FString MEditor::GetProjectFile() const
{
    const FString Content = FPath::Normalize(Application->GetSubsystem<MAssetRegistry>().GetContentDirectory());
    return FPath::Combine(FPath::GetDirectory(Content), FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
}

TResult<void> MEditor::SaveBeforeRestart()
{
    if (!HasUnsavedChanges())
    {
        return {};
    }
    if (GetSceneDocument().IsUntitled())
    {
        return MakeError("Give the scene a name first (Ctrl S): the editor reopens the files as they are on disk.");
    }
    ENGINE_RETURN_IF_ERROR(Commands->Run("file.saveAll", {}, EChangeSource::Editor));
    return {};
}

TResult<FCommandResult> MEditor::Restart(bool bRebuild)
{
    if (IsPlaying())
    {
        return MakeError("Stop the game first.");
    }
    if (FEditorBuilds::IsBuilding(*this))
    {
        return MakeError("A build is running already.");
    }
    ENGINE_RETURN_IF_ERROR(SaveBeforeRestart());
    ENGINE_RETURN_IF_ERROR(FEditorSessions::Save(FEditorSessions::Capture(*this), ProjectName));

    // The editor's own configuration, built with the engine's script
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Configuration = "Debug";
#else
    static constexpr FStringView Configuration = "Development";
#endif
    if (bRebuild)
    {
        ENGINE_RETURN_IF_ERROR(FEditorBuilds::StartEditor(*this, Configuration));
        return FCommandResult("Building the editor; it restarts with this scene and selection when the build succeeds.");
    }

    // Without a build, the same program starts again
    FProcessDesc Program;
    Program.Arguments = {FPlatformPaths::GetExecutablePath(), FString::Format("-Project={}", GetProjectFile()), "-RestoreSession"};
    Program.WorkingDirectory = FPath::GetDirectory(GetProjectFile());
    ENGINE_RETURN_IF_ERROR(MProcess::Launch(Program));
    Application->RequestExit(0);
    return FCommandResult("Restarting the editor.");
}

TResult<FCommandResult> MEditor::SetStartupScene()
{
    // The scene's asset, then the project file beside the content folder
    const FAssetEntry* const Scene = FindDocumentAsset(GetSceneDocument());
    if (Scene == nullptr)
    {
        return MakeError("{} is not an asset yet; save it with a name first.", GetSceneDocument().GetName());
    }
    const FString ProjectFile = GetProjectFile();
    TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    Project->StartupScene = Scene->Id;
    ENGINE_RETURN_IF_ERROR(FProjects::SaveDescriptor(*Project, ProjectFile));
    return FCommandResult(FString::Format("{} is the startup scene of {}.", GetSceneDocument().GetName(), ProjectName));
}

void MEditor::OpenFirstScene()
{
    // The scene -Scene names, found once by the application, or the scene that the project file names
    const FAssetId Scene = Application->GetStartupScene();
    const FAssetEntry* const Entry = Scene.IsValid() ? Application->GetSubsystem<MAssetRegistry>().FindAsset(Scene) : nullptr;
    if (Scene.IsValid() && Entry == nullptr)
    {
        FLog::Warning(LogEditor, "The startup scene {} is not among the project's assets.", Scene.ToString());
    }
    const TResult<void> CanChange = Entry != nullptr ? MAssetRegistry::CheckCanChange(*Entry) : TResult<void>();
    if (CanChange.IsError())
    {
        FLog::Warning(LogEditor, "The startup scene is not opened: {}", CanChange.GetError().Message);
    }
    if (Entry == nullptr || CanChange.IsError())
    {
        GetSceneDocument().New();
        return;
    }
    const FString File = Entry->File;
    Application->ShowStartStep(FString::Format("Loading the scene {}", FPath::GetBaseFileName(File)), 0.75f);
    if (const TResult<int32> Opened = GetSceneDocument().Open(File); Opened.IsError())
    {
        FLog::Warning(LogEditor, "{}", Opened.GetError().Message);
        GetSceneDocument().New();
        return;
    }
    FLog::Info(LogEditor, "Opened the scene {}.", GetSceneDocument().GetName());
}
