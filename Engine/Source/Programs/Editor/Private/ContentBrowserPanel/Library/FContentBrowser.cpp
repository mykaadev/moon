#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"
#include "FileSystem/Library/FPath.h"
#include "ImportDialog/MImportDialogTool.h"
#include "MEditor.h"
#include "Platform/MWindow.h"
#include "Settings/MSettings.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"

void FContentBrowser::Start(FContentBrowserData& Data, MEditor& Editor)
{
    MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
    FSettingDesc FoldersWidth;
    FoldersWidth.Name = FString(FContentBrowserSteps::FoldersWidthSetting);
    FoldersWidth.Description = "The width of the Content Browser's folders, in pixels before scaling";
    FoldersWidth.Section = "Editor";
    FoldersWidth.bPreference = true;
    Data.FoldersWidth = Settings.Register<float>(MoveTemp(FoldersWidth), 170.0f).Get();

    FSettingDesc DetailsWidth;
    DetailsWidth.Name = FString(FContentBrowserSteps::DetailsWidthSetting);
    DetailsWidth.Description = "The width of the Content Browser's details, in pixels before scaling";
    DetailsWidth.Section = "Editor";
    DetailsWidth.bPreference = true;
    Data.DetailsWidth = Settings.Register<float>(MoveTemp(DetailsWidth), 270.0f).Get();

    FSettingDesc TileSize;
    TileSize.Name = FString(FContentBrowserSteps::TilesSetting);
    TileSize.Description = "How big the Content Browser's tiles are: Small, Medium or Large";
    TileSize.Section = "Editor";
    TileSize.bPreference = true;
    const FString Tiles = Settings.Register<FString>(MoveTemp(TileSize), FString("Medium")).Get();
    Data.TileSize = Tiles == "Small" ? EContentTileSize::Small : (Tiles == "Large" ? EContentTileSize::Large : EContentTileSize::Medium);
}

void FContentBrowser::Stop(MEditor& Editor)
{
    for (const FStringView Name : {FContentBrowserSteps::FoldersWidthSetting, FContentBrowserSteps::DetailsWidthSetting,
             FContentBrowserSteps::TilesSetting})
    {
        Editor.GetApplication().GetSubsystem<MSettings>().Unregister(Name);
    }
}

void FContentBrowser::Update(FContentBrowserData& Data, MEditor& Editor, bool bPressed)
{
    FContentBrowserSteps::Refresh(Data, Editor, bPressed);
}

TResult<FString> FContentBrowser::TakeFiles(FContentBrowserData& Data, MEditor& Editor)
{
    MImportDialogTool& Import = Editor.GetTool<MImportDialogTool>();
    if (const TArray<FString> Picked = Data.ImportDialog.TakeResults(); !Picked.IsEmpty())
    {
        return Import.Open(Picked, Data.Folder, Data.Replacing);
    }
    if (const TArray<FString> Dropped = Editor.GetApplication().GetSubsystem<MWindow>().TakeDroppedFiles(); !Dropped.IsEmpty())
    {
        return Import.Open(Dropped, Data.Folder, FAssetId());
    }
    if (const TOptional<FString> Error = Data.ImportDialog.TakeError())
    {
        return MakeError("{}", Error.GetValue());
    }
    return FString();
}

void FContentBrowser::BrowseTo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    if (Entry == nullptr)
    {
        return;
    }
    ShowPlace(Data, FContentPlace(FContentBrowserSteps::GetFolderOf(Editor, *Entry), Id));

    // It can have new contents, such as after an import in its place, so its facts are found again
    Data.ReferencesAt = UINT64_MAX;
}

void FContentBrowser::ShowFolder(FContentBrowserData& Data, FStringView Path)
{
    // What was selected does not show there, so it is not selected any more
    FContentPlace Place = FContentPlace(FString(Path), FAssetId());
    Place.TypeFilters = Data.TypeFilters;
    ShowPlace(Data, Place, false);
}

void FContentBrowser::ShowPlace(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal)
{
    const FContentPlace Current = FContentBrowserSteps::GetPlace(Data);
    if (Place != Current)
    {
        Data.BackPlaces.Add(Current);
        if (Data.BackPlaces.Num() > FContentBrowserSteps::MaxPlaces)
        {
            Data.BackPlaces.RemoveAt(0);
        }
        Data.ForwardPlaces.SetNum(0);
    }
    FContentBrowserSteps::Show(Data, Place, bReveal);
}

void FContentBrowser::GoBack(FContentBrowserData& Data)
{
    if (Data.BackPlaces.IsEmpty())
    {
        return;
    }
    Data.ForwardPlaces.Add(FContentBrowserSteps::GetPlace(Data));
    const FContentPlace Place = Data.BackPlaces.Last();
    Data.BackPlaces.RemoveAt(Data.BackPlaces.Num() - 1);
    FContentBrowserSteps::Show(Data, Place, true);
}

void FContentBrowser::GoForward(FContentBrowserData& Data)
{
    if (Data.ForwardPlaces.IsEmpty())
    {
        return;
    }
    Data.BackPlaces.Add(FContentBrowserSteps::GetPlace(Data));
    const FContentPlace Place = Data.ForwardPlaces.Last();
    Data.ForwardPlaces.RemoveAt(Data.ForwardPlaces.Num() - 1);
    FContentBrowserSteps::Show(Data, Place, true);
}

TArray<FContentCrumbView> FContentBrowser::GetCrumbs(const FContentBrowserData& Data)
{
    TArray<FContentCrumbView> Crumbs;
    FString Walked;
    for (const FString& Part : Data.Folder.Split("/", true))
    {
        Walked = Walked.IsEmpty() ? Part : FString::Format("{}/{}", Walked, Part);
        FContentCrumbView Crumb;
        Crumb.Label = Part;
        Crumb.Path = Walked;
        Crumb.bCurrent = Walked == Data.Folder;
        Crumbs.Add(MoveTemp(Crumb));
    }
    return Crumbs;
}

TArray<FMenuItem> FContentBrowser::BuildFilterMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    // Each type the project has, with its count; several show together
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FAssetEntry> Entries = Registry.GetEntries();
    TArray<FMenuItem> Items = {FMenus::Section("Show only")};
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        int32 Count = 0;
        for (const FAssetEntry& Entry : Entries)
        {
            Count += Entry.Type == Type->Name ? 1 : 0;
        }
        if (Count > 0 || Data.TypeFilters.Contains(Type->Name))
        {
            FMenuItem Item = FMenus::Action(FString::Format("{}  ({})", Type->GetLabel(), Count),
                EContentAction::ToggleType, Data.TypeFilters.Contains(Type->Name), true);
            Item.Value = FString(Type->Name.GetText());
            Items.Add(MoveTemp(Item));
        }
    }
    if (HasFilters(Data))
    {
        Items.Add(FMenus::Separator());
        Items.Add(FMenus::Action("Clear Filters", EContentAction::ClearFilters));
    }
    return Items;
}

bool FContentBrowser::CanImport(const FContentBrowserData& Data, MEditor& Editor)
{
    return !Editor.IsPlaying() && !Data.ImportDialog.IsOpen();
}

FString FContentBrowser::GetImportTooltip(const FContentBrowserData& Data)
{
    const bool bOwn = FContentBrowserSteps::IsInFolder(Data.Folder, FContentBrowserSteps::ProjectRoot);
    return FString::Format("Copy files into {} as assets. You can also drop them on the window", bOwn ? Data.Folder.View() : FContentBrowserSteps::ProjectRoot);
}

void FContentBrowser::Import(FContentBrowserData& Data, MEditor& Editor, FAssetId Replacing)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MWindow& Window = Editor.GetApplication().GetSubsystem<MWindow>();
    Data.Replacing = Replacing;
    if (const FAssetEntry* const Entry = Registry.FindAsset(Replacing))
    {
        TArray<FString> Extensions;
        for (const FStringView Extension : Registry.GetAssetTypes().FindDesc(Entry->Type)->Extensions)
        {
            Extensions.Add(FString(Extension));
        }
        Data.ImportDialog.OpenFile(Window, Registry.GetLabel(Entry->Type), FString::Join(Extensions, ";"));
        return;
    }

    // Every type whose asset is one file; scenes and prefabs are made in the editor
    const TArray<FString> Extensions = Registry.GetAssetTypes().GetFileExtensions();
    Data.ImportDialog.OpenFiles(Window, "Every file that can be an asset", FString::Join(Extensions, ";"));
}
TArray<FMenuItem> FContentBrowser::BuildMoreMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    AddNewItems(Items, Data, Editor);
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Tile Size"));
    Items.Add(FMenus::Action("Small", EContentAction::TilesSmall, Data.TileSize == EContentTileSize::Small, true));
    Items.Add(FMenus::Action("Medium", EContentAction::TilesMedium, Data.TileSize == EContentTileSize::Medium, true));
    Items.Add(FMenus::Action("Large", EContentAction::TilesLarge, Data.TileSize == EContentTileSize::Large, true));
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

void FContentBrowser::AddNewItems(TArray<FMenuItem>& Items, const FContentBrowserData& Data, MEditor& Editor)
{
    // What goes into the shown folder; a module's folder takes nothing
    const bool bOwn = !Editor.IsPlaying() && FContentBrowserSteps::IsInFolder(Data.Folder, FContentBrowserSteps::ProjectRoot);
    FMenuItem Folder = FMenus::Action("New Folder", EContentAction::NewFolder, false, bOwn, {}, "Makes an empty folder here.");
    for (const FContentKeyView& Key : GetKeys(Editor))
    {
        if (Key.Action == EContentAction::NewFolder)
        {
            Folder.Shortcut = Key.Keys;
        }
    }
    Items.Add(MoveTemp(Folder));
    Items.Add(FMenus::SubmenuBegin("New", bOwn));
    for (const FAssetTypeDesc* const Type : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().GetSorted())
    {
        if (Type->NewText.IsSet())
        {
            Items.Add(FMenus::Action(Type->GetLabel(), EContentAction::NewAsset, false, bOwn, Type->Name.GetText(), Type->Summary));
        }
    }
    Items.Add(FMenus::SubmenuEnd());
}

void FContentBrowser::SetFoldersWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.FoldersWidth = Width;
    if (bDone)
    {
        const FString Saved = FString::Format("{}", FMath::Round(Data.FoldersWidth));
        Editor.GetApplication().SetUserSetting(FContentBrowserSteps::FoldersWidthSetting, Saved);
    }
}

void FContentBrowser::SetDetailsWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.DetailsWidth = Width;
    if (bDone)
    {
        const FString Saved = FString::Format("{}", FMath::Round(Data.DetailsWidth));
        Editor.GetApplication().SetUserSetting(FContentBrowserSteps::DetailsWidthSetting, Saved);
    }
}

FAssetThumbnailView FContentBrowser::GetPicture(MEditor& Editor, const FContentTileView& Tile)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Tile.Id);
    return Entry != nullptr ? FAssetThumbnails::Describe(Editor, *Entry) : FAssetThumbnailView();
}

FString FContentBrowser::GetTooltip(MEditor& Editor, const FContentTileView& Tile)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Tile.Id);
    return Entry != nullptr ? Registry.Describe(*Entry) : FString::Format("{}\n{}. Drop assets on it to move them.", Tile.Folder, Tile.Detail);
}

float FContentBrowser::GetTileMinWidth(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 62.0f : (Data.TileSize == EContentTileSize::Large ? 118.0f : 78.0f);
}

float FContentBrowser::GetPictureHeight(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 34.0f : (Data.TileSize == EContentTileSize::Large ? 82.0f : 48.0f);
}

FStringView FContentBrowser::GetNoTilesText(const FContentBrowserData& Data, MEditor& Editor)
{
    if (Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries().IsEmpty())
    {
        return "The project has no assets yet. Import a file, or put files in its Content folder.";
    }
    return HasFilters(Data) || !Data.Search.IsEmpty() ? FStringView("Nothing here matches.")
                                                       : FStringView("This folder is empty. Import a file, or drop assets on it.");
}

bool FContentBrowser::TakeReveal(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!Data.bRevealSelected || !IsSelected(Data, Tile))
    {
        return false;
    }
    Data.bRevealSelected = false;
    return true;
}

bool FContentBrowser::TakeRevealFolder(FContentBrowserData& Data, const FContentFolderView& Folder)
{
    if (!Data.bRevealFolder || Folder.Path != Data.Folder)
    {
        return false;
    }
    Data.bRevealFolder = false;
    return true;
}

bool FContentBrowser::IsSelected(const FContentBrowserData& Data, const FContentTileView& Tile)
{
    return Tile.Id.IsValid() ? Data.SelectedAssets.Contains(Tile.Id) : Tile.Folder == Data.SelectedFolder;
}

bool FContentBrowser::IsCut(const FContentBrowserData& Data, const FContentTileView& Tile)
{
    return !Data.CutText.IsEmpty() && Tile.Id.IsValid() && Data.CutText.Contains(Tile.Id.ToString());
}

void FContentBrowser::Press(FContentBrowserData& Data, const FContentTileView& Tile, bool bCtrl, bool bShift)
{
    if (!Tile.Id.IsValid())
    {
        SelectFolder(Data, Tile.Folder);
        return;
    }
    const auto IndexOf = [&Data](FAssetId Id)
    {
        return Data.Tiles.IndexOfByPredicate([Id](const FContentTileView& Other)
        {
            return Id.IsValid() && Other.Id == Id;
        });
    };
    TArray<FAssetId> Assets = Data.SelectedAssets;
    if (const int32 Start = IndexOf(Data.RangeStart); bShift && Start != IndexNone)
    {
        // From where the range starts, so a second Shift click makes it shorter again
        const int32 End = IndexOf(Tile.Id);
        Assets.Clear();
        for (int32 Index = FMath::Min(Start, End); Index <= FMath::Max(Start, End); ++Index)
        {
            if (Data.Tiles[Index].Id.IsValid())
            {
                Assets.Add(Data.Tiles[Index].Id);
            }
        }
        FContentBrowserSteps::SetSelection(Data, MoveTemp(Assets), Tile.Id);
        return;
    }
    Data.RangeStart = Tile.Id;
    if (bCtrl)
    {
        const bool bTaken = Assets.Remove(Tile.Id) > 0;
        if (!bTaken)
        {
            Assets.Add(Tile.Id);
        }
        const FAssetId Primary = bTaken ? (Assets.IsEmpty() ? FAssetId() : Assets.Last()) : Tile.Id;
        FContentBrowserSteps::SetSelection(Data, MoveTemp(Assets), Primary);
        return;
    }
    if (IsSelected(Data, Tile))
    {
        Data.Pressed = Tile.Id;
        return;
    }
    FContentBrowserSteps::SetSelection(Data, {Tile.Id}, Tile.Id);
}

void FContentBrowser::Release(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!Data.Pressed.IsValid() || Data.Pressed != Tile.Id)
    {
        return;
    }
    Data.Pressed = FAssetId();
    if (Data.SelectedAssets.Num() > 1)
    {
        FContentBrowserSteps::SetSelection(Data, {Tile.Id}, Tile.Id);
    }
}

void FContentBrowser::RightClick(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!IsSelected(Data, Tile))
    {
        Press(Data, Tile, false, false);
    }
}

void FContentBrowser::SelectFolder(FContentBrowserData& Data, FStringView Path)
{
    if (Data.SelectedFolder != Path)
    {
        FContentBrowserSteps::SetSelection(Data, {}, FAssetId(), FString(Path));
    }
}

void FContentBrowser::ClearSelection(FContentBrowserData& Data)
{
    FContentBrowserSteps::SetSelection(Data, {}, FAssetId());
}
