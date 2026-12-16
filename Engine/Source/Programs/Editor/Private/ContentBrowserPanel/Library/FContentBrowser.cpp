#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "MEditor.h"
#include "Platform/MWindow.h"
#include "Settings/MSettings.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"

void FContentBrowser::Start(FContentBrowserData& Data, MEditor& Editor)
{
    MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
    Data.FoldersWidth =
        Settings
            .Register<float>({.Name = FString(FContentBrowserSteps::FoldersWidthSetting),
                                 .Description = "The width of the Content Browser's folders, in pixels before scaling",
                                 .Section = "Editor",
                                 .bPreference = true},
                170.0f)
            .Get();
    Data.DetailsWidth =
        Settings
            .Register<float>({.Name = FString(FContentBrowserSteps::DetailsWidthSetting),
                                 .Description = "The width of the Content Browser's details, in pixels before scaling",
                                 .Section = "Editor",
                                 .bPreference = true},
                270.0f)
            .Get();
    const FString Tiles =
        Settings
            .Register<FString>({.Name = FString(FContentBrowserSteps::TilesSetting),
                                   .Description = "How big the Content Browser's tiles are: Small, Medium or Large",
                                   .Section = "Editor",
                                   .bPreference = true},
                FString("Medium"))
            .Get();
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

FRunResult FContentBrowser::Update(FContentBrowserData& Data, MEditor& Editor)
{
    if (Data.Selected.IsValid() && Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected) == nullptr)
    {
        Data.Selected = FAssetId();
        FContentBrowserSteps::ResetSelectionState(Data);
    }

    // A file picked for import goes into the shown folder, or into Content when a module's is shown
    if (const TOptional<FString> Picked = Data.ImportDialog.TakeResult())
    {
        MCommandArguments Arguments;
        Arguments.SetArgument("file", Picked.GetValue());
        if (FContentBrowserSteps::IsInFolder(Data.Folder, FContentBrowserSteps::ProjectRoot))
        {
            Arguments.SetArgument("folder", Data.Folder);
        }
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("asset.import", Arguments))
        {
            return {.Message = Result->Message, .Type = EUINotify::Success};
        }
    }
    if (const TOptional<FString> Error = Data.ImportDialog.TakeError())
    {
        return {.Message = Error.GetValue(), .Type = EUINotify::Warning};
    }
    return {};
}

void FContentBrowser::BrowseTo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    if (Entry == nullptr)
    {
        return;
    }
    Data.TypeFilters.SetNum(0);
    Data.Search.Clear();
    ShowPlace(Data, {.Folder = FContentBrowserSteps::GetFolderOf(Editor, *Entry), .Selected = Id});
}

void FContentBrowser::ShowFolder(FContentBrowserData& Data, FStringView Path)
{
    ShowPlace(Data, {.Folder = FString(Path), .Selected = Data.Selected}, false);
}

void FContentBrowser::ShowPlace(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal)
{
    const FContentPlace Current{.Folder = Data.Folder, .Selected = Data.Selected};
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
    Data.ForwardPlaces.Add({.Folder = Data.Folder, .Selected = Data.Selected});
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
    Data.BackPlaces.Add({.Folder = Data.Folder, .Selected = Data.Selected});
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
        Crumbs.Add({.Label = Part, .Path = Walked, .bCurrent = Walked == Data.Folder});
    }
    return Crumbs;
}

TArray<FMenuItem> FContentBrowser::BuildFilterMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    // Each type the project has, with its count; several show together
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FAssetEntry> Entries = Registry.GetEntries();
    TArray<FMenuItem> Items{FMenus::Section("Show only")};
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
    return FString::Format("Copy a file into {} as a new asset", bOwn ? Data.Folder.View() : FContentBrowserSteps::ProjectRoot);
}

void FContentBrowser::Import(FContentBrowserData& Data, MEditor& Editor)
{
    Data.ImportDialog.OpenFile(Editor.GetApplication().GetSubsystem<MWindow>(), "Images, sounds, fonts, data and input", "png;wav;ogg;ttf;toml;input");
}

TArray<FMenuItem> FContentBrowser::BuildMoreMenu(const FContentBrowserData& Data)
{
    return {
        FMenus::SubmenuBegin("Tile Size"),
        FMenus::Action("Small", EContentAction::TilesSmall, Data.TileSize == EContentTileSize::Small, true),
        FMenus::Action("Medium", EContentAction::TilesMedium, Data.TileSize == EContentTileSize::Medium, true),
        FMenus::Action("Large", EContentAction::TilesLarge, Data.TileSize == EContentTileSize::Large, true),
        FMenus::SubmenuEnd(),
    };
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

TArray<FContentFolderView> FContentBrowser::GetFolders(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentFolderView> Folders = FContentBrowserSteps::GatherFolders(Editor);
    for (FContentFolderView& Folder : Folders)
    {
        Folder.bSelected = Folder.Path == Data.Folder;
    }
    return Folders;
}

TArray<FContentTileView> FContentBrowser::GetTiles(FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FContentTileView> Tiles;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FString Search = Data.Search.Replace(" ", "");

    // A search or a filter from the top looks through the modules too
    const bool bEverywhere = Data.Folder == FContentBrowserSteps::ProjectRoot && (!Search.IsEmpty() || HasFilters(Data));
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        // In the shown folder or under it, of the chosen type, with the search in its name (spaces aside) or id
        const bool bInFolder =
            bEverywhere || FContentBrowserSteps::IsInFolder(FContentBrowserSteps::GetFolderOf(Editor, Entry), Data.Folder);
        const bool bType = Data.TypeFilters.IsEmpty() || Data.TypeFilters.Contains(Entry.Type);
        const bool bSearch = Search.IsEmpty()
            || MAssetRegistry::GetDisplayName(Entry).Replace(" ", "").Contains(Search, ECaseSensitivity::Insensitive)
            || Entry.Id.ToString().Contains(Data.Search, ECaseSensitivity::Insensitive);
        if (!bInFolder || !bType || !bSearch)
        {
            continue;
        }
        FContentTileView Tile{.Id = Entry.Id,
            .Name = MAssetRegistry::GetDisplayName(Entry),
            .TypeName = Registry.GetLabel(Entry.Type)};
        Tile.Thumbnail = FAssetThumbnails::Describe(Editor, Entry);
        Tile.bSelected = Entry.Id == Data.Selected;

        Tile.Tooltip = Registry.Describe(Entry);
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
    return Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries().IsEmpty()
        ? FStringView("The project has no assets yet. Import a file, or put files in its Content folder.")
        : FStringView("Nothing here matches the filter.");
}

bool FContentBrowser::TakeReveal(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!Data.bRevealSelected || Tile.Id != Data.Selected)
    {
        return false;
    }
    Data.bRevealSelected = false;
    return true;
}

bool FContentBrowser::TakeRevealFolder(FContentBrowserData& Data, const FContentFolderView& Folder)
{
    if (!Data.bRevealFolder || !Folder.bSelected)
    {
        return false;
    }
    Data.bRevealFolder = false;
    return true;
}

void FContentBrowser::Select(FContentBrowserData& Data, FAssetId Id)
{
    if (Data.Selected != Id)
    {
        FContentBrowserSteps::ResetSelectionState(Data);
    }
    Data.Selected = Id;
    Data.bRevealSelected = false;
}