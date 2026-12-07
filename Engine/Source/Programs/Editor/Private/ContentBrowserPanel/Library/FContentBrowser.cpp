#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Settings/MSettings.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

void FContentBrowser::Start(FContentBrowserData& Data, MEditor& Editor)
{
    MSettings& Settings = Editor.GetApplication().GetSettings();
    Data.FoldersWidth = Settings.Register<float>({.Name = FString(FContentBrowserSteps::FoldersWidthSetting), .Description = "The width of the Content Browser's folders, in pixels before scaling"}, 170.0f).Get();
    Data.DetailsWidth = Settings.Register<float>({.Name = FString(FContentBrowserSteps::DetailsWidthSetting), .Description = "The width of the Content Browser's details, in pixels before scaling"}, 270.0f).Get();
    Data.bComfortableRows = Settings.Register<FString>({.Name = FString(FContentBrowserSteps::RowsSetting), .Description = "How tall the Content Browser's folder rows are: Compact or Comfortable"}, FString("Compact")).Get() == "Comfortable";
    const FString Tiles = Settings.Register<FString>({.Name = FString(FContentBrowserSteps::TilesSetting), .Description = "How big the Content Browser's tiles are: Small, Medium or Large"}, FString("Medium")).Get();
    Data.TileSize = Tiles == "Small" ? EContentTileSize::Small : (Tiles == "Large" ? EContentTileSize::Large : EContentTileSize::Medium);

    // The filter row is off at first; its chips are every kind until the user picks
    Data.bShowFilters = Settings.Register<bool>({.Name = FString(FContentBrowserSteps::FiltersSetting), .Description = "True to show the Content Browser's row of filter chips"}, false).Get();
    const FString Chips = Settings.Register<FString>({.Name = FString(FContentBrowserSteps::FilterChipsSetting), .Description = "The kinds of asset that have a chip in the Content Browser's filter row, separated by commas, such as Texture,Sound"}, FString()).Get();
    Data.FilterChips.SetNum(0);
    for (const EAssetType Type : FContentBrowserSteps::ContentTypes)
    {
        if (Chips.IsEmpty() || Chips.Split(",", true).Contains(FString(FAssetTypes::GetName(Type))))
        {
            Data.FilterChips.Add(Type);
        }
    }
}

void FContentBrowser::Stop(FContentBrowserData& Data, MEditor& Editor)
{
    // A sound still being heard ends with the panel
    Editor.GetApplication().GetAudio().Stop(Data.Hearing);
    for (const FStringView Name : {FContentBrowserSteps::FoldersWidthSetting, FContentBrowserSteps::DetailsWidthSetting, FContentBrowserSteps::RowsSetting, FContentBrowserSteps::TilesSetting, FContentBrowserSteps::FiltersSetting, FContentBrowserSteps::FilterChipsSetting})
    {
        Editor.GetApplication().GetSettings().Unregister(Name);
    }
}

FMenus::FRunResult FContentBrowser::Update(FContentBrowserData& Data, MEditor& Editor)
{
    if (Data.Selected.IsValid() && Editor.GetApplication().GetAssetRegistry().Find(Data.Selected) == nullptr)
    {
        Data.Selected = FAssetId();
        FContentBrowserSteps::ResetSelectionState(Data);
    }

    // A file picked for import goes into the shown folder
    if (const TOptional<FString> Picked = Data.ImportDialog.TakeResult())
    {
        MCommandArguments Arguments;
        Arguments.Set("file", Picked.GetValue());
        if (!Data.Folder.IsEmpty())
        {
            Arguments.Set("folder", Data.Folder);
        }
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("asset.import", Arguments))
        {
            return {.Message = Result->Message, .Kind = EUINotify::Success};
        }
    }
    if (const TOptional<FString> Error = Data.ImportDialog.TakeError())
    {
        return {.Message = Error.GetValue(), .Kind = EUINotify::Warning};
    }
    return {};
}

void FContentBrowser::BrowseTo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Id);
    if (Entry == nullptr)
    {
        return;
    }
    Data.Folder = FContentBrowserSteps::GetFolderOf(Editor, *Entry);
    Data.TypeFilters.SetNum(0);
    Data.Search.Clear();
    Data.Selected = Id;
    FContentBrowserSteps::ResetSelectionState(Data);
}

TArray<FContentCrumbView> FContentBrowser::GetCrumbs(const FContentBrowserData& Data)
{
    TArray<FContentCrumbView> Crumbs{{.Label = FString("Content"), .Path = FString(), .bCurrent = Data.Folder.IsEmpty()}};
    FString Walked;
    for (const FString& Part : Data.Folder.Split("/", true))
    {
        Walked = Walked.IsEmpty() ? Part : FString::Format("{}/{}", Walked, Part);
        Crumbs.Add({.Label = Part, .Path = Walked, .bCurrent = Walked == Data.Folder});
    }
    return Crumbs;
}

TArray<FContentTypeChipView> FContentBrowser::GetTypeChips(const FContentBrowserData& Data, MEditor& Editor)
{
    // The chosen chips of the kinds the project has, or only the filters that are on while the row is hidden
    const TArray<FAssetEntry> Entries = Editor.GetApplication().GetAssetRegistry().GetEntries();
    TArray<FContentTypeChipView> Chips;
    for (const EAssetType Type : FContentBrowserSteps::ContentTypes)
    {
        const bool bOn = Data.TypeFilters.Contains(Type);
        const bool bWanted = Data.bShowFilters ? Data.FilterChips.Contains(Type) && Entries.ContainsByPredicate([Type](const FAssetEntry& Entry)
        {
            return Entry.Type == Type;
        })
                                               : bOn;
        if (bWanted || bOn)
        {
            Chips.Add({.Label = FString(FAssetThumbnails::GetTypeName(Type)), .Type = Type, .Color = FAssetThumbnails::GetTypeColor(Type), .bOn = bOn});
        }
    }
    return Chips;
}

void FContentBrowser::ChooseType(FContentBrowserData& Data, const FContentTypeChipView& Chip)
{
    // Each chip turns its kind on and off; several show together
    if (Data.TypeFilters.Contains(Chip.Type))
    {
        Data.TypeFilters.Remove(Chip.Type);
        return;
    }
    Data.TypeFilters.Add(Chip.Type);
}

bool FContentBrowser::CanImport(const FContentBrowserData& Data, MEditor& Editor)
{
    return !Editor.IsPlaying() && !Data.ImportDialog.IsOpen();
}

FString FContentBrowser::GetImportTooltip(const FContentBrowserData& Data)
{
    return Data.Folder.IsEmpty() ? FString("Copy a file into Content as a new asset") : FString::Format("Copy a file into {} as a new asset", Data.Folder);
}

void FContentBrowser::Import(FContentBrowserData& Data, MEditor& Editor)
{
    Data.ImportDialog.OpenFile(Editor.GetApplication().GetWindow(), "Images, sounds, fonts, data and input", "png;wav;ogg;ttf;toml;input");
}

TArray<FMenuItem> FContentBrowser::BuildViewMenu(const FContentBrowserData& Data)
{
    TArray<FMenuItem> Items{
        FMenus::Section("Folder Rows"),
        FContentBrowserSteps::Action("Compact", EContentAction::RowsCompact, true, !Data.bComfortableRows),
        FContentBrowserSteps::Action("Comfortable", EContentAction::RowsComfortable, true, Data.bComfortableRows),
        FMenus::Separator(),
        FMenus::Section("Tiles"),
        FContentBrowserSteps::Action("Small", EContentAction::TilesSmall, true, Data.TileSize == EContentTileSize::Small),
        FContentBrowserSteps::Action("Medium", EContentAction::TilesMedium, true, Data.TileSize == EContentTileSize::Medium),
        FContentBrowserSteps::Action("Large", EContentAction::TilesLarge, true, Data.TileSize == EContentTileSize::Large),
        FMenus::Separator(),
        FMenus::Section("Filters"),
        FContentBrowserSteps::Action("Show Filters", EContentAction::ToggleFilters, true, Data.bShowFilters),
        FMenus::SubmenuBegin("Filter Chips", Data.bShowFilters),
    };
    for (const EAssetType Type : FContentBrowserSteps::ContentTypes)
    {
        FMenuItem Item = FContentBrowserSteps::Action(FAssetThumbnails::GetTypeName(Type), EContentAction::ToggleFilterChip, true, Data.FilterChips.Contains(Type));
        Item.Value = FString(FAssetTypes::GetName(Type));
        Items.Add(Item);
    }
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

float FContentBrowser::GetFoldersWidth(const FContentBrowserData& Data, float Room)
{
    return FMath::Clamp(SUI::Scaled(Data.FoldersWidth), GetMinFolders(), FMath::Max(GetMinFolders(), Room * 0.45f));
}

float FContentBrowser::GetDetailsWidth(const FContentBrowserData& Data, float Room)
{
    const float Spacing = SUI::GetItemSpacing().X;
    return FMath::Clamp(SUI::Scaled(Data.DetailsWidth), GetMinDetails(), FMath::Max(GetMinDetails(), Room - GetFoldersWidth(Data, Room) - GetMinTiles() - Spacing * 2.0f));
}

float FContentBrowser::GetMinFolders()
{
    return SUI::Scaled(90.0f);
}

float FContentBrowser::GetMinDetails()
{
    return SUI::Scaled(160.0f);
}

float FContentBrowser::GetMinTiles()
{
    return SUI::Scaled(120.0f);
}

void FContentBrowser::SetFoldersWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.FoldersWidth = Width / SUI::Scaled(1.0f);
    if (bDone)
    {
        Editor.GetApplication().SetUserSetting(FContentBrowserSteps::FoldersWidthSetting, FString::Format("{}", FMath::Round(Data.FoldersWidth)));
    }
}

void FContentBrowser::SetDetailsWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.DetailsWidth = Width / SUI::Scaled(1.0f);
    if (bDone)
    {
        Editor.GetApplication().SetUserSetting(FContentBrowserSteps::DetailsWidthSetting, FString::Format("{}", FMath::Round(Data.DetailsWidth)));
    }
}

TArray<FContentFolderView> FContentBrowser::GetFolders(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentFolderView> Folders = FContentBrowserSteps::GatherFolders(Editor);
    for (FContentFolderView& Folder : Folders)
    {
        Folder.bSelected = Folder.Path == Data.Folder;
    }
    return Folders;
}

float FContentBrowser::GetFolderRowHeight(const FContentBrowserData& Data)
{
    return FUIStyles::GetMetrics(Data.bComfortableRows ? EUIDensity::Comfortable : EUIDensity::Compact).RowHeight;
}

TArray<FContentTileView> FContentBrowser::GetTiles(FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentTileView> Tiles;
    for (const FAssetEntry& Entry : Editor.GetApplication().GetAssetRegistry().GetEntries())
    {
        // In the shown folder or under it, of the chosen kind, with the search in its name or id
        const FString EntryFolder = FContentBrowserSteps::GetFolderOf(Editor, Entry);
        const bool bInFolder = Data.Folder.IsEmpty() || EntryFolder == Data.Folder || EntryFolder.StartsWith(FString::Format("{}/", Data.Folder));
        const bool bType = Data.TypeFilters.IsEmpty() || Data.TypeFilters.Contains(Entry.Type);
        const bool bSearch = Data.Search.IsEmpty() || FPath::GetFileName(Entry.SourcePath).Contains(Data.Search, ECaseSensitivity::Insensitive) || Entry.Id.ToString().Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (!bInFolder || !bType || !bSearch)
        {
            continue;
        }
        FContentTileView Tile{.Id = Entry.Id, .Name = FPath::GetFileName(Entry.SourcePath), .TypeName = FString(FAssetThumbnails::GetTypeName(Entry.Type))};
        Tile.Thumbnail = FAssetThumbnails::Describe(Editor.GetThumbnails(), Editor, Entry);
        Tile.bSelected = Entry.Id == Data.Selected;
        const FStringView Hint = FContentBrowserSteps::GetOpenHint(Entry.Type);
        Tile.Tooltip = Hint.IsEmpty() ? Entry.SourcePath : FString::Format("{}\n{}", Entry.SourcePath, Hint);
        Tiles.Add(MoveTemp(Tile));
    }
    return Tiles;
}

float FContentBrowser::GetTileMinWidth(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 62.0f : (Data.TileSize == EContentTileSize::Large ? 118.0f : 78.0f);
}

float FContentBrowser::GetPictureHeight(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 34.0f : (Data.TileSize == EContentTileSize::Large ? 82.0f : 48.0f);
}

FStringView FContentBrowser::GetNoTilesText(MEditor& Editor)
{
    return Editor.GetApplication().GetAssetRegistry().GetEntries().IsEmpty() ? FStringView("The project has no assets yet. Import a file, or put files in its Content folder.") : FStringView("Nothing here matches the filter.");
}

void FContentBrowser::Select(FContentBrowserData& Data, FAssetId Id)
{
    if (Data.Selected != Id)
    {
        FContentBrowserSteps::ResetSelectionState(Data);
    }
    Data.Selected = Id;
}