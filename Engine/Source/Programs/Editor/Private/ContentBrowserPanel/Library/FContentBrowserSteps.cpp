#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MSound.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FEditorText.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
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
    return FPath::GetDirectory(FPath::Combine(MAssetRegistry::GetRootName(Entry), Registry.GetContentPath(Entry)));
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
        const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FString Entities = FScene::GetEntitiesDirectory(Assets, Entry);
        const TResult<TArray<FString>> Files = FFileSystem::IsDirectory(Entities) ? FFileSystem::ListFiles(Entities) : TResult<TArray<FString>>(TArray<FString>());
        return FString::FormatCount(Files.IsOk() ? Files->Num() : 0, "entity", "entities");
    }
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    return Type != nullptr ? FString(Type->Summary) : FString();
}

void FContentBrowserSteps::RefreshReferences(FContentBrowserData& Data, MEditor& Editor)
{
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    const bool bFound = Data.ReferencesAt == Changes && Data.ReferencesOf == Data.SelectedAssets
        && Data.ReferencesOfFolder == Data.SelectedFolder;
    if (bFound && !Data.bInfoPending)
    {
        return;
    }
    const FAuthoringCommandContext& Context = Editor.GetAuthoringContext();
    const TArray<FAssetId> Targets = GetTargets(Data, Editor);

    // While a mesh is read only its lines change
    if (!bFound)
    {
        Data.Users = FAssetCommands::FindUsers(Targets, Context);
        Data.Dependencies.Clear();
        if (Data.SelectedAssets.Num() == 1)
        {
            Data.Dependencies = FAssetCommands::FindDependencies(Data.Selected, Context);
        }
    }
    Data.ReferencesOf = Data.SelectedAssets;
    Data.ReferencesOfFolder = Data.SelectedFolder;
    Data.ReferencesAt = Changes;
    Data.InfoMore.Clear();
    Data.InfoWarnings.Clear();
    Data.bInfoPending = false;
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    if (Entry == nullptr || Data.SelectedAssets.Num() != 1)
    {
        Data.Info = DescribeMany(Editor, Targets);
        return;
    }
    Data.Info = Describe(Editor, *Entry);
    if (Entry->Type == FAssetsAssetTypes::Mesh)
    {
        ReadMeshInfo(Data, Editor, Entry->Id);
    }
}

FString FContentBrowserSteps::DescribeMany(MEditor& Editor, const TArray<FAssetId>& Ids)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FString> Parts;
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        int32 Count = 0;
        for (const FAssetId Id : Ids)
        {
            const FAssetEntry* const Entry = Registry.FindAsset(Id);
            Count += Entry != nullptr && Entry->Type == Type->Name ? 1 : 0;
        }
        if (Count > 0)
        {
            Parts.Add(FString::Format("{} {}", Count, Type->GetLabel()));
        }
    }
    return Parts.IsEmpty() ? FString("empty") : FString::Join(Parts, ", ");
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

void FContentBrowserSteps::SetSelection(
    FContentBrowserData& Data, TArray<FAssetId> Assets, FAssetId Primary, const FString& Folder)
{
    Data.SelectedFolder = Folder;
    Data.SelectedAssets = MoveTemp(Assets);
    Data.SelectedSet.Clear();
    for (const FAssetId Id : Data.SelectedAssets)
    {
        Data.SelectedSet.Add(Id);
    }
    Data.Selected = Primary;
    Data.Pressed = FAssetId();
    Data.bRenaming = false;
    Data.bConfirmingDelete = false;
    Data.bRevealSelected = false;
}

FString FContentBrowserSteps::GetSelectionText(const FContentBrowserData& Data)
{
    TArray<FString> Ids;
    for (const FAssetId Id : Data.SelectedAssets)
    {
        Ids.Add(Id.ToString());
    }
    return Ids.IsEmpty() ? Data.SelectedFolder : FString::Join(Ids, ",");
}

TArray<FAssetId> FContentBrowserSteps::GetTargets(const FContentBrowserData& Data, MEditor& Editor)
{
    if (Data.SelectedFolder.IsEmpty())
    {
        return Data.SelectedAssets;
    }
    TArray<FAssetId> Targets;
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries())
    {
        if (IsInFolder(GetFolderOf(Editor, Entry), Data.SelectedFolder))
        {
            Targets.Add(Entry.Id);
        }
    }
    return Targets;
}

FContentPlace FContentBrowserSteps::GetPlace(const FContentBrowserData& Data)
{
    FContentPlace Place = FContentPlace(Data.Folder, Data.Selected);
    Place.Search = Data.Search;
    Place.TypeFilters = Data.TypeFilters;
    return Place;
}

void FContentBrowserSteps::Show(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal)
{
    TArray<FAssetId> Assets;
    if (Place.Selected.IsValid())
    {
        Assets.Add(Place.Selected);
    }
    SetSelection(Data, MoveTemp(Assets), Place.Selected);
    Data.RangeStart = Place.Selected;
    Data.Folder = Place.Folder;
    Data.Search = Place.Search;
    Data.TypeFilters = Place.TypeFilters;
    Data.bRevealFolder = true;
    Data.bRevealSelected = bReveal && Place.Selected.IsValid();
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
