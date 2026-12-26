#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.h"
#include "Editor/ImportDialog/Tools/MImportDialogTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"
#include "EditorFramework/EditorSettings/Types/FContentBrowserSettings.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Libraries/LUILibrary.h"

void LContentBrowserLibrary::Start(FContentBrowserData& Data, MEditor& Editor)
{
    const FContentBrowserSettings& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings<FContentBrowserSettings>();
    Data.FoldersWidth = Settings.FoldersWidth;
    Data.DetailsWidth = Settings.DetailsWidth;
    Data.TileSize = Settings.Tiles == "Small" ? EContentTileSize::Small : (Settings.Tiles == "Large" ? EContentTileSize::Large : EContentTileSize::Medium);
}

void LContentBrowserLibrary::Update(FContentBrowserData& Data, MEditor& Editor, bool bPressed)
{
    LContentBrowserStepsLibrary::Refresh(Data, Editor, bPressed);
}

TResult<FString> LContentBrowserLibrary::TakeFiles(FContentBrowserData& Data, MEditor& Editor)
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

void LContentBrowserLibrary::BrowseTo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    if (Entry == nullptr)
    {
        return;
    }
    ShowPlace(Data, FContentPlace(LContentBrowserStepsLibrary::GetFolderOf(Editor, *Entry), Id));

    // It can have new contents, such as after an import in its place, so its facts are found again
    Data.ReferencesAt = UINT64_MAX;
}

void LContentBrowserLibrary::ShowFolder(FContentBrowserData& Data, FStringView Path)
{
    // What was selected does not show there, so it is not selected any more
    FContentPlace Place = FContentPlace(FString(Path), FAssetId());
    Place.TypeFilters = Data.TypeFilters;
    ShowPlace(Data, Place, false);
}

void LContentBrowserLibrary::ShowPlace(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal)
{
    const FContentPlace Current = LContentBrowserStepsLibrary::GetPlace(Data);
    if (Place != Current)
    {
        Data.BackPlaces.Add(Current);
        if (Data.BackPlaces.Num() > LContentBrowserStepsLibrary::MaxPlaces)
        {
            Data.BackPlaces.RemoveAt(0);
        }
        Data.ForwardPlaces.SetNum(0);
    }
    LContentBrowserStepsLibrary::Show(Data, Place, bReveal);
}

void LContentBrowserLibrary::GoBack(FContentBrowserData& Data)
{
    if (Data.BackPlaces.IsEmpty())
    {
        return;
    }
    Data.ForwardPlaces.Add(LContentBrowserStepsLibrary::GetPlace(Data));
    const FContentPlace Place = Data.BackPlaces.Last();
    Data.BackPlaces.RemoveAt(Data.BackPlaces.Num() - 1);
    LContentBrowserStepsLibrary::Show(Data, Place, true);
}

void LContentBrowserLibrary::GoForward(FContentBrowserData& Data)
{
    if (Data.ForwardPlaces.IsEmpty())
    {
        return;
    }
    Data.BackPlaces.Add(LContentBrowserStepsLibrary::GetPlace(Data));
    const FContentPlace Place = Data.ForwardPlaces.Last();
    Data.ForwardPlaces.RemoveAt(Data.ForwardPlaces.Num() - 1);
    LContentBrowserStepsLibrary::Show(Data, Place, true);
}

TArray<FContentCrumbView> LContentBrowserLibrary::GetCrumbs(const FContentBrowserData& Data)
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

TArray<FMenuItem> LContentBrowserLibrary::BuildFilterMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    // Each type the project has, with its count; several show together
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TArray<FAssetEntry> Entries = Registry.GetEntries();
    TArray<FMenuItem> Items = {LMenusLibrary::Section("Show only")};
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        int32 Count = 0;
        for (const FAssetEntry& Entry : Entries)
        {
            Count += Entry.Type == Type->Name ? 1 : 0;
        }
        if (Count > 0 || Data.TypeFilters.Contains(Type->Name))
        {
            FMenuItem Item = LMenusLibrary::Action(FString::Format("{}  ({})", Type->GetLabel(), Count),
                EContentAction::ToggleType, Data.TypeFilters.Contains(Type->Name), true);
            Item.Value = FString(Type->Name.GetText());
            Items.Add(MoveTemp(Item));
        }
    }
    if (HasFilters(Data))
    {
        Items.Add(LMenusLibrary::Separator());
        Items.Add(LMenusLibrary::Action("Clear Filters", EContentAction::ClearFilters));
    }
    return Items;
}

bool LContentBrowserLibrary::CanImport(const FContentBrowserData& Data, MEditor& Editor)
{
    return !Editor.IsPlaying() && !Data.ImportDialog.IsOpen();
}

FString LContentBrowserLibrary::GetImportTooltip(const FContentBrowserData& Data)
{
    const bool bOwn = LContentBrowserStepsLibrary::IsInFolder(Data.Folder, LContentBrowserStepsLibrary::ProjectRoot);
    return FString::Format("Copy files into {} as assets. You can also drop them on the window", bOwn ? Data.Folder.View() : LContentBrowserStepsLibrary::ProjectRoot);
}

void LContentBrowserLibrary::Import(FContentBrowserData& Data, MEditor& Editor, FAssetId Replacing)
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
TArray<FMenuItem> LContentBrowserLibrary::BuildMoreMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    AddNewItems(Items, Data, Editor);
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::SubmenuBegin("Tile Size"));
    Items.Add(LMenusLibrary::Action("Small", EContentAction::TilesSmall, Data.TileSize == EContentTileSize::Small, true));
    Items.Add(LMenusLibrary::Action("Medium", EContentAction::TilesMedium, Data.TileSize == EContentTileSize::Medium, true));
    Items.Add(LMenusLibrary::Action("Large", EContentAction::TilesLarge, Data.TileSize == EContentTileSize::Large, true));
    Items.Add(LMenusLibrary::SubmenuEnd());
    return Items;
}

void LContentBrowserLibrary::AddNewItems(TArray<FMenuItem>& Items, const FContentBrowserData& Data, MEditor& Editor)
{
    // What goes into the shown folder; a module's folder takes nothing
    const bool bOwn = !Editor.IsPlaying() && LContentBrowserStepsLibrary::IsInFolder(Data.Folder, LContentBrowserStepsLibrary::ProjectRoot);
    FMenuItem Folder = LMenusLibrary::Action("New Folder", EContentAction::NewFolder, false, bOwn, {}, "Makes an empty folder here.");
    for (const FContentKeyView& Key : GetKeys(Editor))
    {
        if (Key.Action == EContentAction::NewFolder)
        {
            Folder.Shortcut = Key.Keys;
        }
    }
    Items.Add(MoveTemp(Folder));
    Items.Add(LMenusLibrary::SubmenuBegin("New", bOwn));
    for (const FAssetTypeDesc* const Type : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().GetSorted())
    {
        if (Type->NewText.IsSet())
        {
            Items.Add(LMenusLibrary::Action(Type->GetLabel(), EContentAction::NewAsset, false, bOwn, Type->Name.GetText(), Type->Summary));
        }
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
}

void LContentBrowserLibrary::SetFoldersWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.FoldersWidth = Width;
    if (bDone)
    {
        const FString Saved = FString::Format("{}", LMathLibrary::Round(Data.FoldersWidth));
        Editor.GetApplication().SetUserSetting(LContentBrowserStepsLibrary::FoldersWidthSetting, Saved);
    }
}

void LContentBrowserLibrary::SetDetailsWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.DetailsWidth = Width;
    if (bDone)
    {
        const FString Saved = FString::Format("{}", LMathLibrary::Round(Data.DetailsWidth));
        Editor.GetApplication().SetUserSetting(LContentBrowserStepsLibrary::DetailsWidthSetting, Saved);
    }
}

FAssetThumbnailView LContentBrowserLibrary::GetPicture(MEditor& Editor, const FContentTileView& Tile)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Tile.Id);
    return Entry != nullptr ? LAssetThumbnailsLibrary::Describe(Editor, *Entry) : FAssetThumbnailView();
}

FString LContentBrowserLibrary::GetTooltip(MEditor& Editor, const FContentTileView& Tile)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Tile.Id);
    return Entry != nullptr ? Registry.Describe(*Entry) : FString::Format("{}\n{}. Drop assets on it to move them.", Tile.Folder, Tile.Detail);
}

float LContentBrowserLibrary::GetTileMinWidth(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 62.0f : (Data.TileSize == EContentTileSize::Large ? 118.0f : 78.0f);
}

float LContentBrowserLibrary::GetPictureHeight(const FContentBrowserData& Data)
{
    return Data.TileSize == EContentTileSize::Small ? 34.0f : (Data.TileSize == EContentTileSize::Large ? 82.0f : 48.0f);
}

FStringView LContentBrowserLibrary::GetNoTilesText(const FContentBrowserData& Data, MEditor& Editor)
{
    if (Editor.GetApplication().GetSubsystem<MAssetRegistry>().Num() == 0)
    {
        return "The project has no assets yet. Import a file, or put files in its Content folder.";
    }
    return HasFilters(Data) || !Data.Search.IsEmpty() ? FStringView("Nothing here matches.")
                                                       : FStringView("This folder is empty. Import a file, or drop assets on it.");
}

bool LContentBrowserLibrary::TakeReveal(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!Data.bRevealSelected || !IsSelected(Data, Tile))
    {
        return false;
    }
    Data.bRevealSelected = false;
    return true;
}

bool LContentBrowserLibrary::TakeRevealFolder(FContentBrowserData& Data, const FContentFolderView& Folder)
{
    if (!Data.bRevealFolder || Folder.Path != Data.Folder)
    {
        return false;
    }
    Data.bRevealFolder = false;
    return true;
}

bool LContentBrowserLibrary::IsSelected(const FContentBrowserData& Data, const FContentTileView& Tile)
{
    return Tile.Id.IsValid() ? Data.SelectedSet.Contains(Tile.Id) : Tile.Folder == Data.SelectedFolder;
}

bool LContentBrowserLibrary::IsCut(const FContentBrowserData& Data, const FContentTileView& Tile)
{
    return !Data.CutText.IsEmpty() && Tile.Id.IsValid() && Data.CutText.Contains(Tile.Id.ToString());
}

void LContentBrowserLibrary::Press(FContentBrowserData& Data, const FContentTileView& Tile, bool bCtrl, bool bShift)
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
        for (int32 Index = LMathLibrary::Min(Start, End); Index <= LMathLibrary::Max(Start, End); ++Index)
        {
            if (Data.Tiles[Index].Id.IsValid())
            {
                Assets.Add(Data.Tiles[Index].Id);
            }
        }
        LContentBrowserStepsLibrary::SetSelection(Data, MoveTemp(Assets), Tile.Id);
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
        LContentBrowserStepsLibrary::SetSelection(Data, MoveTemp(Assets), Primary);
        return;
    }
    if (IsSelected(Data, Tile))
    {
        Data.Pressed = Tile.Id;
        return;
    }
    LContentBrowserStepsLibrary::SetSelection(Data, {Tile.Id}, Tile.Id);
}

void LContentBrowserLibrary::Release(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!Data.Pressed.IsValid() || Data.Pressed != Tile.Id)
    {
        return;
    }
    Data.Pressed = FAssetId();
    if (Data.SelectedAssets.Num() > 1)
    {
        LContentBrowserStepsLibrary::SetSelection(Data, {Tile.Id}, Tile.Id);
    }
}

void LContentBrowserLibrary::RightClick(FContentBrowserData& Data, const FContentTileView& Tile)
{
    if (!IsSelected(Data, Tile))
    {
        Press(Data, Tile, false, false);
    }
}

void LContentBrowserLibrary::SelectFolder(FContentBrowserData& Data, FStringView Path)
{
    if (Data.SelectedFolder != Path)
    {
        LContentBrowserStepsLibrary::SetSelection(Data, {}, FAssetId(), FString(Path));
    }
}

void LContentBrowserLibrary::ClearSelection(FContentBrowserData& Data)
{
    LContentBrowserStepsLibrary::SetSelection(Data, {}, FAssetId());
}
