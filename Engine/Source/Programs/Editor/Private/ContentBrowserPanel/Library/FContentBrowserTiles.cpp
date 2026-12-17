#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"

void FContentBrowserSteps::Refresh(FContentBrowserData& Data, MEditor& Editor, bool bPressed)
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

void FContentBrowserSteps::ForgetWhatIsGone(FContentBrowserData& Data, MEditor& Editor)
{
    // A folder that is gone shows the one it was in
    while (!HasFolder(Data, Data.Folder))
    {
        Data.Folder = FPath::GetDirectory(Data.Folder);
        if (Data.Folder.IsEmpty())
        {
            Data.Folder = FString(ProjectRoot);
        }
    }
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const int32 Gone = Data.SelectedAssets.RemoveAll([&Registry](FAssetId Id)
    {
        return Registry.FindAsset(Id) == nullptr;
    });
    const bool bFolderGone = !Data.SelectedFolder.IsEmpty() && !HasFolder(Data, Data.SelectedFolder);
    if (Gone > 0 || bFolderGone)
    {
        const TArray<FAssetId> Left = Data.SelectedAssets;
        SetSelection(Data, Left, Left.IsEmpty() ? FAssetId() : Left.Last(), bFolderGone ? FString() : Data.SelectedFolder);
    }
}

bool FContentBrowserSteps::HasFolder(const FContentBrowserData& Data, FStringView Path)
{
    return Data.Folders.ContainsByPredicate([Path](const FContentFolderView& Folder)
    {
        return Folder.Path.Equals(Path, ECaseSensitivity::Insensitive);
    });
}

TArray<FContentFolderView> FContentBrowserSteps::GatherFolders(MEditor& Editor)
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
        for (FString Path = GetFolderOf(Editor, Entry); !Path.IsEmpty(); Path = FPath::GetDirectory(Path))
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

FContentFolderView FContentBrowserSteps::MakeFolderView(const FString& Path)
{
    FContentFolderView Folder;
    Folder.Path = Path;
    Folder.Name = FPath::GetFileName(Path);
    Folder.Depth = Path.Split("/", true).Num() - 1;
    return Folder;
}

void FContentBrowserSteps::AddFoldersIn(
    MEditor& Editor, FStringView Directory, const FString& Path, TArray<FContentFolderView>& Folders)
{
    const TResult<TArray<FString>> Found = FFileSystem::ListDirectories(Directory);
    if (Found.IsError())
    {
        return;
    }
    for (const FString& Child : *Found)
    {
        // The folder of a scene or a prefab is the asset, not a place to go to
        const FString Name = FPath::GetFileName(Child);
        bool bAsset = false;
        for (const FAssetTypeDesc* const Type : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().GetSorted())
        {
            bAsset |= Type->bFolderAsset && !Type->Extensions.IsEmpty()
                && FFileSystem::IsFile(FPath::Combine(Child, FString::Format("{}.{}", Name, Type->Extensions[0])));
        }
        if (bAsset || Name.StartsWith("."))
        {
            continue;
        }
        const FString Inside = FString::Format("{}/{}", Path, Name);
        Folders.Add(MakeFolderView(Inside));
        AddFoldersIn(Editor, Child, Inside, Folders);
    }
}

TArray<FContentTileView> FContentBrowserSteps::GatherTiles(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentTileView> Tiles;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FString Search = Data.Search.Replace(" ", "");
    const bool bSearching = !Search.IsEmpty() || FContentBrowser::HasFilters(Data);

    // A folder shows what is right in it: its folders, then its assets
    for (const FContentFolderView& Folder : Data.Folders)
    {
        if (!bSearching && FPath::GetDirectory(Folder.Path) == Data.Folder)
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
        const bool bName = Search.IsEmpty()
            || MAssetRegistry::GetDisplayName(Entry).Replace(" ", "").Contains(Search, ECaseSensitivity::Insensitive)
            || Entry.Id.ToString().Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (bHere && bType && bName)
        {
            FContentTileView Tile;
            Tile.Id = Entry.Id;
            Tile.Name = MAssetRegistry::GetDisplayName(Entry);
            Tile.Detail = bSearching ? Folder : Registry.GetLabel(Entry.Type);
            Tile.bShowsPlace = bSearching;
            Tiles.Add(MoveTemp(Tile));
        }
    }
    return Tiles;
}
