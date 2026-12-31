#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"

void LContentBrowserStepsLibrary::Refresh(FContentBrowserData& Data, MEditor& Editor, bool bPressed)
{
    // A scan waits until the press ends, so that no tile moves under the mouse
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const uint64 ScanCount = bPressed && !Data.Folders.IsEmpty() ? Data.FoldersAt : Registry.GetScanCount();
    if (Data.FoldersAt != ScanCount)
    {
        Data.Folders = GatherFolders(Editor);
        Data.FoldersAt = ScanCount;
        ForgetWhatIsGone(Data, Editor);
    }
    FContentTilesKey Key;
    Key.ScanCount = ScanCount;
    Key.Folder = Data.Folder;
    Key.Search = Data.Search;
    Key.TypeFilters = Data.TypeFilters;
    if (Data.TilesOf != Key)
    {
        Data.Tiles = GatherTiles(Data, Editor);
        Data.TilesOf = MoveTemp(Key);
    }
}

void LContentBrowserStepsLibrary::ForgetWhatIsGone(FContentBrowserData& Data, MEditor& Editor)
{
    // A folder that is gone shows the one it was in
    while (!HasFolder(Data, Data.Folder))
    {
        Data.Folder = LPathLibrary::GetDirectory(Data.Folder);
        if (Data.Folder.IsEmpty())
        {
            Data.Folder = FString(ProjectRoot);
        }
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FAssetId> Left = Data.SelectedAssets;
    const int32 Gone = Left.RemoveAll([&Registry](FAssetId Id)
    {
        return Registry.FindAsset(Id) == nullptr;
    });
    const bool bFolderGone = !Data.SelectedFolder.IsEmpty() && !HasFolder(Data, Data.SelectedFolder);
    if (Gone > 0 || bFolderGone)
    {
        const FAssetId Primary = Left.IsEmpty() ? FAssetId() : Left.Last();
        SetSelection(Data, MoveTemp(Left), Primary, bFolderGone ? FString() : Data.SelectedFolder);
    }
}

bool LContentBrowserStepsLibrary::HasFolder(const FContentBrowserData& Data, FStringView Path)
{
    return Data.Folders.ContainsByPredicate([Path](const FContentFolderView& Folder)
    {
        return Folder.Path.Equals(Path, ECaseSensitivity::Insensitive);
    });
}

TArray<FContentFolderView> LContentBrowserStepsLibrary::GatherFolders(MEditor& Editor)
{
    FContentFolderView Root;
    Root.Path = FString(ProjectRoot);
    Root.Name = FString(ProjectRoot);
    TArray<FContentFolderView> Folders;
    Folders.Add(MoveTemp(Root));
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    AddFoldersIn(Editor, Registry.GetContentDirectory(), FString(ProjectRoot), Folders);
    TMap<FString, int32> Places;
    for (int32 Index = 0; Index < Folders.Num(); ++Index)
    {
        Places.Add(Folders[Index].Path, Index);
    }
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        // A row is in its table, which is no folder here
        if (LAssetTablesLibrary::IsRow(Entry.File))
        {
            continue;
        }
        for (FString Path = GetFolderOf(Editor, Entry); !Path.IsEmpty(); Path = LPathLibrary::GetDirectory(Path))
        {
            if (const int32* const Index = Places.Find(Path))
            {
                ++Folders[*Index].Count;
                continue;
            }
            Places.Add(Path, Folders.Num());
            Folders.Add(MakeFolderView(Path));
            Folders.Last().Count = 1;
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

FContentFolderView LContentBrowserStepsLibrary::MakeFolderView(const FString& Path)
{
    FContentFolderView Folder;
    Folder.Path = Path;
    Folder.Name = LPathLibrary::GetFileName(Path);
    Folder.Depth = Path.Split("/", true).Num() - 1;
    return Folder;
}

void LContentBrowserStepsLibrary::AddFoldersIn(
    MEditor& Editor, FStringView Directory, const FString& Path, TArray<FContentFolderView>& Folders)
{
    const TResult<TArray<FString>> Found = LFileSystemLibrary::ListDirectories(Directory);
    if (Found.IsError())
    {
        return;
    }
    for (const FString& Child : *Found)
    {
        // A folder named by an asset id holds that asset's entity files, which the browser shows as the asset
        const FString Name = LPathLibrary::GetFileName(Child);
        if (Name.StartsWith(".") || FAssetId::Parse(Name).IsSet())
        {
            continue;
        }
        const FString Inside = FString::Format("{}/{}", Path, Name);
        Folders.Add(MakeFolderView(Inside));
        AddFoldersIn(Editor, Child, Inside, Folders);
    }
}

TArray<FContentTileView> LContentBrowserStepsLibrary::GatherTiles(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentTileView> Tiles;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const bool bTyped = !Data.Search.View().TrimStart().IsEmpty();
    const bool bSearching = bTyped || LContentBrowserLibrary::HasFilters(Data);

    // A folder shows what is right in it: its folders, then its assets
    for (const FContentFolderView& Folder : Data.Folders)
    {
        if (!bSearching && LPathLibrary::GetDirectory(Folder.Path) == Data.Folder)
        {
            FContentTileView Tile;
            Tile.Folder = Folder.Path;
            Tile.Name = Folder.Name;
            Tile.Detail = FString::FormatCount(Folder.Count, "asset", "assets");
            Tile.bShowsPlace = true;
            Tiles.Add(MoveTemp(Tile));
        }
    }

    // A search or a filter looks under it too, and from the top through the modules
    const bool bEverywhere = bSearching && Data.Folder == ProjectRoot;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        const FString Folder = GetFolderOf(Editor, Entry);
        const bool bHere = bEverywhere || (bSearching ? IsInFolder(Folder, Data.Folder) : Folder == Data.Folder);
        const bool bType = Data.TypeFilters.IsEmpty() || Data.TypeFilters.Contains(Entry.Type);

        // The name is without its spaces, so that "darkrock" finds Dark Rock. The id counts alone, as most ids hold the 2 of "Rock 2"
        const bool bName = !bTyped || LTextSearchLibrary::Matches(Data.Search, {MAssetRegistry::GetDisplayName(Entry).Replace(" ", "")})
            || LTextSearchLibrary::Matches(Data.Search, {Entry.Id.ToString()});
        if (bHere && bType && bName)
        {
            FContentTileView Tile;
            Tile.Id = Entry.Id;
            Tile.Name = MAssetRegistry::GetDisplayName(Entry);
            Tile.Detail = bSearching ? LAssetTablesLibrary::GetShownPath(FString::Format("{}/", Folder)) : Registry.GetLabel(Entry.Type);
            Tile.Table = Entry.Type == FAssetsAssetTypes::DataTable ? Registry.GetDisplayPath(Entry) : FString();
            Tile.bShowsPlace = bSearching;
            Tiles.Add(MoveTemp(Tile));
        }
    }
    return Tiles;
}
