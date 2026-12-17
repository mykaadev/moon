#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MSound.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEditorText.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "Rendering/MTexture.h"
#include "Scenes/Library/FScene.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "Transactions/MTransactions.h"
#include "World/FWorldAssetTypes.h"

TResult<FString> FContentBrowserSteps::OpenAsset(MEditor& Editor, const FAssetEntry& Entry)
{
    ENGINE_RETURN_IF_ERROR(Editor.GetCommands().Run(
        "asset.open", MCommandArguments().SetArgument("asset", Entry.Id.ToString()), EChangeSource::Editor));
    return FString();
}

FString FContentBrowserSteps::GetFolderOf(MEditor& Editor, const FAssetEntry& Entry)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FString Directory = FPath::GetDirectory(FPath::Combine(MAssetRegistry::GetRootName(Entry), Registry.GetContentPath(Entry)));
    return Registry.IsFolderAsset(Entry.Type) ? FPath::GetDirectory(Directory) : Directory;
}

bool FContentBrowserSteps::IsInFolder(FStringView Path, FStringView Folder)
{
    return Path == Folder || Path.StartsWith(FString::Format("{}/", Folder));
}

FString FContentBrowserSteps::Describe(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor, Entry.Id);
        return Picture.IsValid()
            ? FString::Format("{:.0f} \xC3\x97 {:.0f} px", Picture->GetSize().X, Picture->GetSize().Y)
            : FString("an image that cannot be loaded");
    }
    if (Entry.Type == FAudioAssetTypes::Sound)
    {
        const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor, Entry.Id);
        return Sound.IsValid() ? FString::Format("{:.2f} s sound", Sound->GetDuration()) : FString("a sound that cannot be read");
    }
    if (Entry.Type == FWorldAssetTypes::Prefab || Entry.Type == FWorldAssetTypes::Scene)
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FScene::GetObjectsDirectory(Entry.SourcePath));
        const int32 Count = Files.IsOk() ? Files->Num() : 0;
        return Entry.Type == FWorldAssetTypes::Prefab ? FString::FormatCount(Count, "entity", "entities")
                                                      : FString::Format("{} object {}", Count, Count == 1 ? "file" : "files");
    }
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    return Type != nullptr ? FString(Type->Summary) : FString();
}

void FContentBrowserSteps::RefreshReferences(FContentBrowserData& Data, MEditor& Editor)
{
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    if (Data.ReferencesOf == Data.Selected && Data.ReferencesAt == Changes && !Data.bInfoPending)
    {
        return;
    }
    Data.ReferencesOf = Data.Selected;
    Data.ReferencesAt = Changes;
    const FAuthoringCommandContext& Context = Editor.GetAuthoringContext();
    Data.References = FAssetCommands::FindReferences(Data.Selected, Context);
    Data.Dependencies = FAssetCommands::FindDependencies(Data.Selected, Context);
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    Data.Info = Entry != nullptr ? Describe(Editor, *Entry) : FString();
    Data.InfoMore = FString();
    Data.InfoWarnings = FString();
    Data.bInfoPending = false;
    if (Entry != nullptr && Entry->Type == FAssetsAssetTypes::Mesh)
    {
        ReadMeshInfo(Data, Editor, Entry->Id);
    }
}

void FContentBrowserSteps::ReadMeshInfo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
    Loader.RequestMeshData(Id);
    const TSharedPtr<const FMeshData> Mesh = Loader.FindMeshData(Id);
    if (!Mesh.IsValid())
    {
        Data.bInfoPending = Loader.IsLoading(Id);
        Data.Info = Data.bInfoPending ? FString("reading\xE2\x80\xA6") : FString("a 3D model that cannot be read");
        return;
    }

    // The counts on the first line, then what it has of collision, simpler levels and warnings
    const TArray<FString> Lines = FEditorText::DescribeMesh(*Mesh);
    Data.Info = Lines[0];
    Data.InfoMore = Lines[1];
    for (const FString& Warning : Mesh->Warnings)
    {
        Data.InfoWarnings += Data.InfoWarnings.IsEmpty() ? Warning : FString::Format("\n{}", Warning);
    }
}

FAssetId FContentBrowserSteps::RunOnSelected(FContentBrowserData& Data, MEditor& Editor, FStringView Id, MCommandArguments Arguments)
{
    Arguments.SetArgument("asset", Data.Selected.ToString());
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    Data.bNoteFailed = Result.IsError();
    Data.Note = Result.IsError() ? Result.GetError().Message : Result->Message;
    Data.ReferencesAt = UINT64_MAX;
    return Result.IsError() ? FAssetId() : FAssetId(Result->Asset);
}

TArray<FContentFolderView> FContentBrowserSteps::GatherFolders(MEditor& Editor)
{
    FContentFolderView Root;
    Root.Path = FString(ProjectRoot);
    Root.Name = FString(ProjectRoot);
    TArray<FContentFolderView> Folders;
    Folders.Add(MoveTemp(Root));
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries())
    {
        for (FString Path = GetFolderOf(Editor, Entry); !Path.IsEmpty(); Path = FPath::GetDirectory(Path))
        {
            FContentFolderView* const Existing = Folders.FindByPredicate([&Path](const FContentFolderView& Folder)
            {
                return Folder.Path == Path;
            });
            if (Existing != nullptr)
            {
                ++Existing->Count;
                continue;
            }
            FContentFolderView Found;
            Found.Path = Path;
            Found.Name = FPath::GetFileName(Path);
            Found.Count = 1;
            Found.Depth = Path.Split("/", true).Num() - 1;
            Folders.Add(MoveTemp(Found));
        }
    }

    // The project's own first, then the modules'
    Folders.Sort([](const FContentFolderView& Left, const FContentFolderView& Right)
    {
        const bool bLeftOwn = IsInFolder(Left.Path, ProjectRoot);
        return bLeftOwn == IsInFolder(Right.Path, ProjectRoot) ? Left.Path < Right.Path : bLeftOwn;
    });
    return Folders;
}

void FContentBrowserSteps::ResetSelectionState(FContentBrowserData& Data)
{
    Data.bRenaming = false;
    Data.bConfirmingDelete = false;
    Data.Note.Clear();
}

FContentPlace FContentBrowserSteps::GetPlace(const FContentBrowserData& Data)
{
    return FContentPlace(Data.Folder, Data.Selected);
}

void FContentBrowserSteps::Show(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal)
{
    if (Data.Selected != Place.Selected)
    {
        ResetSelectionState(Data);
    }
    Data.Folder = Place.Folder;
    Data.Selected = Place.Selected;
    Data.bRevealFolder = true;
    Data.bRevealSelected = bReveal && Place.Selected.IsValid();
}

TResult<FString> FContentBrowserSteps::RunAssetAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action)
{
    const FAssetEntry* const Found = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    const FAssetEntry Entry = Found != nullptr ? *Found : FAssetEntry();
    switch (Action)
    {
    case EContentAction::Open:
        return OpenAsset(Editor, Entry);
    case EContentAction::PlaceInScene:
        if (Entry.Type == FAssetsAssetTypes::Mesh || Entry.Type == FAssetsAssetTypes::Texture || Entry.Type == FWorldAssetTypes::Flipbook)
        {
            FAssetPlacement::Place(Editor, Entry, Editor.GetViewCenter());
            break;
        }
        (void)Editor.RunCommandInScene("prefab.place", MCommandArguments().SetArgument("prefab", Entry.Id.ToString()));
        break;
    case EContentAction::ShowInFileManager:
        ENGINE_RETURN_IF_ERROR(
            FPlatformShell::OpenFile(Editor.GetApplication().GetSubsystem<MAssetRegistry>().IsFolderAsset(Entry.Type)
                    ? FPath::GetDirectory(FPath::GetDirectory(Entry.SourcePath))
                    : FPath::GetDirectory(Entry.SourcePath)));
        break;
    case EContentAction::Rename:
        FContentBrowser::StartRename(Data, Editor);
        break;
    case EContentAction::Duplicate:
        FContentBrowser::Duplicate(Data, Editor);
        break;
    case EContentAction::ShowReferences:
        Data.ReferencesAt = UINT64_MAX;
        break;
    case EContentAction::Delete:
        FContentBrowser::AskDelete(Data);
        break;
    default:
        break;
    }
    return FString();
}

void FContentBrowserSteps::RunViewAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action, FStringView Value)
{
    MApplication& Application = Editor.GetApplication();
    switch (Action)
    {
    case EContentAction::ToggleType:
        if (const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(FName::FromRuntime(Value)))
        {
            if (Data.TypeFilters.Remove(Type->Name) == 0)
            {
                Data.TypeFilters.Add(Type->Name);
            }
        }
        break;
    case EContentAction::ClearFilters:
        FContentBrowser::ClearFilters(Data);
        break;
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    {
        static constexpr FStringView Names[] = {"Small", "Medium", "Large"};
        const int32 Index = static_cast<int32>(Action) - static_cast<int32>(EContentAction::TilesSmall);
        Data.TileSize = static_cast<EContentTileSize>(Index);
        Application.SetUserSetting(TilesSetting, Names[Index]);
        break;
    }
    default:
        break;
    }
}
