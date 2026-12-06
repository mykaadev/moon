#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Platform/Library/FPlatformShell.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MTexture.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "Scenes/Library/FScene.h"
#include "Scenes/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "Transactions/MScopedTransaction.h"
#include "Transactions/MTransactions.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"


// The user settings that keep the panel's columns and view options
static constexpr FStringView FoldersWidthSetting = "editor.ContentBrowser.FoldersWidth";
static constexpr FStringView DetailsWidthSetting = "editor.ContentBrowser.DetailsWidth";
static constexpr FStringView RowsSetting = "editor.ContentBrowser.Rows";
static constexpr FStringView TilesSetting = "editor.ContentBrowser.Tiles";
static constexpr FStringView FiltersSetting = "editor.ContentBrowser.Filters";
static constexpr FStringView FilterChipsSetting = "editor.ContentBrowser.FilterChips";

// Every kind of asset, in the order of the filter chips
static constexpr EAssetType ContentTypes[] = {EAssetType::Scene, EAssetType::Prefab, EAssetType::Texture, EAssetType::Flipbook, EAssetType::Sound, EAssetType::Font, EAssetType::Data, EAssetType::InputActions, EAssetType::Widget, EAssetType::Style, EAssetType::Mesh};

// The steps the public functions share
class FContentBrowserSteps final
{
public: // Functions
    /** Opens the asset Entry in the Asset Viewer, through asset.view; a failure is the note */
    [[nodiscard]] static FMenus::FRunResult ViewAsset(MEditor& Editor, const FAssetEntry& Entry)
    {
        const TResult<FCommandResult> Result = Editor.GetCommands().Run("asset.view", MCommandArguments().Set("asset", Entry.Id.ToString()), EChangeSource::Editor);
        return Result.IsError() ? FMenus::FRunResult{.Message = Result.GetError().Message, .Kind = EUINotify::Warning} : FMenus::FRunResult{};
    }

    /** Opens the prefab Entry in a tab of its own, through prefab.edit */
    static void EditPrefab(MEditor& Editor, const FAssetEntry& Entry)
    {
        const FString Reference = FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry()));
        (void)Editor.RunCommand("prefab.edit", MCommandArguments().Set("prefab", Reference));
    }

    FContentBrowserSteps() = delete;

    /** The folder of Entry in Content: the directory of its file, or for a scene or a prefab the directory of its folder */
    [[nodiscard]] static FString GetFolderOf(MEditor& Editor, const FAssetEntry& Entry)
    {
        const FString Path = FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry());
        const FString Directory = FPath::GetDirectory(Path);
        return FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(Directory) : Directory;
    }


    /** The tone of a kind of asset */
    [[nodiscard]] static EUITone GetTone(EAssetType Type)
    {
        switch (Type)
        {
        case EAssetType::Texture:
            return EUITone::Ok;
        case EAssetType::Font:
            return EUITone::Muted;
        case EAssetType::Data:
            return EUITone::Normal;
        case EAssetType::InputActions:
            return EUITone::Warning;
        case EAssetType::Scene:
        case EAssetType::Sound:
            return EUITone::Accent;
        case EAssetType::Prefab:
            return EUITone::Prefab;
        case EAssetType::Widget:
        case EAssetType::Style:
            return EUITone::Agent;
        case EAssetType::Flipbook:
            return EUITone::Ok;
        case EAssetType::Mesh:
            return EUITone::Normal;
        }
        return EUITone::Muted;
    }

    /** A line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] static FString Describe(MEditor& Editor, const FAssetEntry& Entry)
    {
        switch (Entry.Type)
        {
        case EAssetType::Texture:
        {
            const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor.GetThumbnails(), Editor, Entry.Id);
            return Picture.IsValid() ? FString::Format("{:.0f} \xC3\x97 {:.0f} px", Picture->GetSize().X, Picture->GetSize().Y) : FString("an image that cannot be loaded");
        }
        case EAssetType::Font:
            return FString("TrueType font");
        case EAssetType::Data:
            return FString("authored values");
        case EAssetType::InputActions:
            return FString("input contexts, actions and bindings");
        case EAssetType::Widget:
            return FString("a screen of game UI");
        case EAssetType::Style:
            return FString("fonts and colors for game UI");
        case EAssetType::Flipbook:
            return FString("frames of a sprite sheet");
        case EAssetType::Mesh:
            return FString("a 3D model");
        case EAssetType::Sound:
        {
            const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor.GetThumbnails(), Editor, Entry.Id);
            return Sound.IsValid() ? FString::Format("{:.2f} s sound", Sound->GetDuration()) : FString("a sound that cannot be read");
        }
        case EAssetType::Prefab:
        case EAssetType::Scene:
        {
            const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FScene::GetObjectsDirectory(Entry.SourcePath));
            const int32 Count = Files.IsOk() ? Files->Num() : 0;
            return Entry.Type == EAssetType::Prefab ? FString::Format("{} {}", Count, Count == 1 ? "entity" : "entities") : FString::Format("{} object {}", Count, Count == 1 ? "file" : "files");
        }
        }
        return FString();
    }

    /** Finds what points at the selected asset and what it points at, when either may have changed */
    static void RefreshReferences(FContentBrowserData& Data, MEditor& Editor)
    {
        const uint64 Changes = Editor.GetTransactions().GetChangeCount();
        if (Data.ReferencesOf == Data.Selected && Data.ReferencesAt == Changes && !Data.bInfoPending)
        {
            return;
        }
        Data.ReferencesOf = Data.Selected;
        Data.ReferencesAt = Changes;
        const FAssetCommandContext Context = Editor.GetAssetContext();
        Data.References = FAssetCommands::FindReferences(Data.Selected, Context);
        Data.Dependencies = FAssetCommands::FindDependencies(Data.Selected, Context);
        const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
        Data.Info = Entry != nullptr ? Describe(Editor, *Entry) : FString();
        Data.InfoMore = FString();
        Data.InfoWarnings = FString();
        Data.bInfoPending = false;
        if (Entry != nullptr && Entry->Type == EAssetType::Mesh)
        {
            ReadMeshInfo(Data, Editor, Entry->Id);
        }
    }

    /** The lines about the mesh Id: what its file holds, then its collision, levels of detail and warnings; asks for its data while it is not read */
    static void ReadMeshInfo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
    {
        MAssetLoader& Loader = Editor.GetApplication().GetAssets().GetLoader();
        Loader.RequestMeshData(Id);
        const TSharedPtr<const FMeshData> Mesh = Loader.FindMeshData(Id);
        if (!Mesh.IsValid())
        {
            Data.bInfoPending = Loader.IsLoading(Id);
            Data.Info = Data.bInfoPending ? FString("reading\xE2\x80\xA6") : FString("a 3D model that cannot be read");
            return;
        }

        // The counts on the first line, then what it has of collision, simpler levels and warnings
        const TArray<FString> Lines = FContentBrowser::DescribeMesh(*Mesh);
        Data.Info = Lines[0];
        Data.InfoMore = Lines[1];
        for (const FString& Warning : Mesh->Warnings)
        {
            Data.InfoWarnings += Data.InfoWarnings.IsEmpty() ? Warning : FString::Format("\n{}", Warning);
        }
    }

    /** Count with a comma between each group of three digits, such as "12,480" */
    [[nodiscard]] static FString GroupDigits(int32 Count)
    {
        const FString Digits = FString::Format("{}", Count);
        FString Grouped;
        for (int32 Index = 0; Index < Digits.Len(); ++Index)
        {
            if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
            {
                Grouped += ",";
            }
            Grouped += Digits[Index];
        }
        return Grouped;
    }

    /** Runs the asset command Id on the selected asset with Arguments; keeps its message as the note */
    static void RunOnSelected(FContentBrowserData& Data, MEditor& Editor, FStringView Id, MCommandArguments Arguments)
    {
        Arguments.Set("asset", Data.Selected.ToString());
        const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
        Data.bNoteFailed = Result.IsError();
        Data.Note = Result.IsError() ? Result.GetError().Message : Result->Message;
        Data.ReferencesAt = UINT64_MAX;
    }

    /** The folders of Content that hold assets, with their counts, sorted by path */
    [[nodiscard]] static TArray<FContentFolderView> GatherFolders(MEditor& Editor)
    {
        const TArray<FAssetEntry> Entries = Editor.GetApplication().GetAssets().GetRegistry().GetEntries();
        TArray<FContentFolderView> Folders{{.Path = FString(), .Name = FString("Content"), .Count = Entries.Num()}};
        for (const FAssetEntry& Entry : Entries)
        {
            for (FString Path = GetFolderOf(Editor, Entry); !Path.IsEmpty() && Path != "."; Path = FPath::GetDirectory(Path))
            {
                FContentFolderView* const Existing = Folders.FindByPredicate([&Path](const FContentFolderView& Folder) { return Folder.Path == Path; });
                if (Existing != nullptr)
                {
                    ++Existing->Count;
                    continue;
                }
                Folders.Add({.Path = Path, .Name = FPath::GetFileName(Path), .Count = 1, .Depth = Path.Split("/", true).Num()});
            }
        }
        Folders.Sort([](const FContentFolderView& Left, const FContentFolderView& Right) { return Left.Path < Right.Path; });
        return Folders;
    }

    /** Plays the sound Entry once, ending the one heard before */
    [[nodiscard]] static FMenus::FRunResult PlaySound(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
    {
        MAudio& Audio = Editor.GetApplication().GetAudio();
        Audio.Stop(Data.Hearing);
        const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor.GetThumbnails(), Editor, Entry.Id);
        if (!Sound.IsValid())
        {
            return {.Message = FString::Format("{} cannot be read.", FPath::GetFileName(Entry.SourcePath)), .Kind = EUINotify::Warning};
        }
        Data.Hearing = Audio.Play(Sound);
        return {};
    }

    /** Opens the scene Entry, asking first when work would be lost */
    static void OpenScene(MEditor& Editor, const FAssetEntry& Entry)
    {
        FSceneDialogs::Open(Editor, FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry())));
    }

    /** Opens Path with the system's program for it */
    [[nodiscard]] static FMenus::FRunResult OpenWithSystem(FStringView Path)
    {
        if (const TResult<void> Opened = FPlatformShell::OpenFile(Path); Opened.IsError())
        {
            return {.Message = Opened.GetError().Message, .Kind = EUINotify::Warning};
        }
        return {};
    }

    /** Forgets what was being done to the asset, when another one is selected */
    static void ResetSelectionState(FContentBrowserData& Data)
    {
        Data.bRenaming = false;
        Data.bConfirmingDelete = false;
        Data.Note.Clear();
    }

    /** An item of the browser's own */
    [[nodiscard]] static FMenuItem Action(FStringView Label, EContentAction Action, bool bEnabled = true, bool bChecked = false, FStringView Tooltip = {})
    {
        FMenuItem Item = FMenus::Action(Label, static_cast<int32>(Action), bChecked, bEnabled);
        Item.Tooltip = FString(Tooltip);
        return Item;
    }
};

void FContentBrowser::Start(FContentBrowserData& Data, MEditor& Editor)
{
    MSettings& Settings = Editor.GetApplication().GetSettings();
    Data.FoldersWidth = Settings.Register<float>({.Name = FString(FoldersWidthSetting), .Description = "The width of the Content Browser's folders, in pixels before scaling"}, 170.0f).Get();
    Data.DetailsWidth = Settings.Register<float>({.Name = FString(DetailsWidthSetting), .Description = "The width of the Content Browser's details, in pixels before scaling"}, 270.0f).Get();
    Data.bComfortableRows = Settings.Register<FString>({.Name = FString(RowsSetting), .Description = "How tall the Content Browser's folder rows are: Compact or Comfortable"}, FString("Compact")).Get() == "Comfortable";
    const FString Tiles = Settings.Register<FString>({.Name = FString(TilesSetting), .Description = "How big the Content Browser's tiles are: Small, Medium or Large"}, FString("Medium")).Get();
    Data.TileSize = Tiles == "Small" ? EContentTileSize::Small : (Tiles == "Large" ? EContentTileSize::Large : EContentTileSize::Medium);

    // The filter row is off at first; its chips are every kind until the user picks
    Data.bShowFilters = Settings.Register<bool>({.Name = FString(FiltersSetting), .Description = "True to show the Content Browser's row of filter chips"}, false).Get();
    const FString Chips = Settings.Register<FString>({.Name = FString(FilterChipsSetting), .Description = "The kinds of asset that have a chip in the Content Browser's filter row, separated by commas, such as Texture,Sound"}, FString()).Get();
    Data.FilterChips.SetNum(0);
    for (const EAssetType Type : ContentTypes)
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
    for (const FStringView Name : {FoldersWidthSetting, DetailsWidthSetting, RowsSetting, TilesSetting, FiltersSetting, FilterChipsSetting})
    {
        Editor.GetApplication().GetSettings().Unregister(Name);
    }
}

FMenus::FRunResult FContentBrowser::Update(FContentBrowserData& Data, MEditor& Editor)
{
    if (Data.Selected.IsValid() && Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected) == nullptr)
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
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Id);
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
    const TArray<FAssetEntry> Entries = Editor.GetApplication().GetAssets().GetRegistry().GetEntries();
    TArray<FContentTypeChipView> Chips;
    for (const EAssetType Type : ContentTypes)
    {
        const bool bOn = Data.TypeFilters.Contains(Type);
        const bool bWanted = Data.bShowFilters ? Data.FilterChips.Contains(Type) && Entries.ContainsByPredicate([Type](const FAssetEntry& Entry) { return Entry.Type == Type; }) : bOn;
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
    Data.ImportDialog.OpenFile(Editor.GetApplication(), "Images, sounds, fonts, data and input", "png;wav;ogg;ttf;toml;input");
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
    for (const EAssetType Type : ContentTypes)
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
        Editor.GetApplication().SetUserSetting(FoldersWidthSetting, FString::Format("{}", FMath::Round(Data.FoldersWidth)));
    }
}

void FContentBrowser::SetDetailsWidth(FContentBrowserData& Data, MEditor& Editor, float Width, bool bDone)
{
    Data.DetailsWidth = Width / SUI::Scaled(1.0f);
    if (bDone)
    {
        Editor.GetApplication().SetUserSetting(DetailsWidthSetting, FString::Format("{}", FMath::Round(Data.DetailsWidth)));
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
    for (const FAssetEntry& Entry : Editor.GetApplication().GetAssets().GetRegistry().GetEntries())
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
        const FStringView Hint = Entry.Type == EAssetType::Texture ? FStringView("Double-click to place it as a sprite, or drag it into the view")
                                 : Entry.Type == EAssetType::Flipbook ? FStringView("Double-click to place it as a sprite that plays it, or drag it into the view")
                                 : Entry.Type == EAssetType::Scene ? FStringView("Double-click to open it")
                                 : Entry.Type == EAssetType::Prefab ? FStringView("Double-click to edit it in a tab of its own, or drag it into the view")
                                 : Entry.Type == EAssetType::Mesh ? FStringView("Double-click to place it on the ground, or drag it into the view")
                                 : Entry.Type == EAssetType::Sound ? FStringView("Double-click to hear it")
                                                                   : FStringView();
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
    return Editor.GetApplication().GetAssets().GetRegistry().GetEntries().IsEmpty() ? FStringView("The project has no assets yet. Import a file, or put files in its Content folder.") : FStringView("Nothing here matches the filter.");
}

void FContentBrowser::Select(FContentBrowserData& Data, FAssetId Id)
{
    if (Data.Selected != Id)
    {
        FContentBrowserSteps::ResetSelectionState(Data);
    }
    Data.Selected = Id;
}

TArray<FString> FContentBrowser::DescribeMesh(const FMeshData& Mesh)
{
    // The full mesh: its triangles and draws, the images its materials show, and its nodes; and each level's triangles
    int32 Draws = 0;
    TArray<int32> LodTriangles;
    LodTriangles.Add(0);
    for (const FMeshSection& Section : Mesh.Sections)
    {
        while (LodTriangles.Num() <= Section.Lod)
        {
            LodTriangles.Add(0);
        }
        LodTriangles[Section.Lod] += static_cast<int32>(Section.IndexCount / 3);
        Draws += Section.Lod == 0 ? 1 : 0;
    }
    const int32 Triangles = LodTriangles[0];
    TArray<int32> Images;
    for (const FMeshMaterial& Material : Mesh.Materials)
    {
        for (const int32 Image : {Material.BaseColorImage, Material.MetalRoughImage, Material.NormalImage, Material.OcclusionImage, Material.EmissiveImage})
        {
            if (Image >= 0)
            {
                Images.AddUnique(Image);
            }
        }
    }
    int32 Sockets = 0;
    for (const FMeshNode& Node : Mesh.Nodes)
    {
        Sockets += Node.bSocket ? 1 : 0;
    }
    const FString Counts = FString::Format("{} {} \xC2\xB7 {} {} \xC2\xB7 {} {} \xC2\xB7 {} {} \xC2\xB7 {} {}", FContentBrowserSteps::GroupDigits(Triangles), Triangles == 1 ? "triangle" : "triangles",
        Draws, Draws == 1 ? "draw" : "draws", Images.Num(), Images.Num() == 1 ? "image" : "images", Mesh.Nodes.Num(), Mesh.Nodes.Num() == 1 ? "node" : "nodes",
        Sockets, Sockets == 1 ? "socket" : "sockets");

    // Then how a body collides on it, and only what it has of simpler levels and warnings
    TArray<FString> More;
    More.Add(Mesh.Collision.IsEmpty() ? FString("collides on its triangles, or a hull when moving")
                                      : FString::Format("{} collision {}", Mesh.Collision.Num(), Mesh.Collision.Num() == 1 ? "shape" : "shapes"));
    if (LodTriangles.Num() > 1)
    {
        TArray<FString> Levels;
        for (const int32 Count : LodTriangles)
        {
            Levels.Add(FContentBrowserSteps::GroupDigits(Count));
        }
        More.Add(FString::Format("{} LODs: {} triangles", LodTriangles.Num(), FString::Join(Levels, " / ")));
    }
    if (!Mesh.Parts.IsEmpty())
    {
        // Parts draw only on entities whose mesh component names them, so the list says which they are
        const TArray<FString> Names = FMeshes::GetPartNames(Mesh);
        More.Add(FString::Format("{} {} ({}), drawn only by entities that name them", Names.Num(), Names.Num() == 1 ? "part" : "parts", FString::Join(Names, ", ")));
    }
    if (!Mesh.Warnings.IsEmpty())
    {
        More.Add(FString::Format("{} {}", Mesh.Warnings.Num(), Mesh.Warnings.Num() == 1 ? "warning" : "warnings"));
    }
    return {Counts, FString::Join(More, " \xC2\xB7 ")};
}

FMenus::FRunResult FContentBrowser::Open(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Found = Editor.GetApplication().GetAssets().GetRegistry().Find(Id);
    if (Found == nullptr)
    {
        return {};
    }
    const FAssetEntry Entry = *Found;
    if (Entry.Type == EAssetType::Mesh)
    {
        return FContentBrowserSteps::ViewAsset(Editor, Entry);
    }
    if (Entry.Type == EAssetType::Texture || Entry.Type == EAssetType::Flipbook)
    {
        FAssetPlacement::Place(Editor, Entry, Editor.GetViewCenter());
    }
    else if (Entry.Type == EAssetType::Prefab && !Editor.IsPlaying())
    {
        FContentBrowserSteps::EditPrefab(Editor, Entry);
    }
    else if (Entry.Type == EAssetType::Sound)
    {
        return FContentBrowserSteps::PlaySound(Data, Editor, Entry);
    }
    else if (Entry.Type == EAssetType::Scene && !Editor.IsPlaying())
    {
        FContentBrowserSteps::OpenScene(Editor, Entry);
    }
    return {};
}

TArray<FMenuItem> FContentBrowser::BuildAssetMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
    if (Entry == nullptr)
    {
        return Items;
    }

    // What the menu is about, then opening, editing, creating, finding, and the delete last
    const bool bCanEdit = !Editor.IsPlaying();
    Items.Add(FMenus::Header(FString::Format("{} \xC2\xB7 {}", FPath::GetFileName(Entry->SourcePath), FAssetThumbnails::GetTypeName(Entry->Type))));
    if (Entry->Type == EAssetType::Scene)
    {
        Items.Add(FContentBrowserSteps::Action("Open Scene", EContentAction::OpenScene, bCanEdit));

        // A scene goes into another as an instance; not into itself
        const bool bOpen = FPath::Normalize(Entry->SourcePath) == FPath::Normalize(Editor.GetScene().GetSceneFile());
        Items.Add(FContentBrowserSteps::Action("Place in Scene", EContentAction::PlaceInScene, bCanEdit && !bOpen, false,
            bOpen ? "This scene is open: a scene cannot hold itself." : "Places this scene as an instance: its entities under a new root, without its World Settings. command: prefab.place"));
    }
    else if (Entry->Type == EAssetType::Mesh)
    {
        Items.Add(FContentBrowserSteps::Action("View Mesh", EContentAction::ViewAsset, true, false, "Opens the mesh in the Asset Viewer, on its own, with its collision and sockets. command: asset.view"));
        Items.Add(FContentBrowserSteps::Action("Place in Scene", EContentAction::PlaceInScene, bCanEdit, false, "Places the mesh in the middle of the view"));
        Items.Add(FContentBrowserSteps::Action("Open in Default App", EContentAction::OpenInApp));
    }
    else if (Entry->Type == EAssetType::Sound)
    {
        Items.Add(FContentBrowserSteps::Action("Play Sound", EContentAction::PlaySound, true, false, "Plays the sound once, to hear it"));
    }
    else if (Entry->Type == EAssetType::Prefab)
    {
        Items.Add(FContentBrowserSteps::Action("Edit Prefab", EContentAction::EditPrefab, bCanEdit, false, "Opens the prefab in a tab of its own. command: prefab.edit"));
        Items.Add(FContentBrowserSteps::Action("Place in Scene", EContentAction::PlaceInScene, bCanEdit, false, "command: prefab.place"));
    }
    else
    {
        Items.Add(FContentBrowserSteps::Action("Open in Default App", EContentAction::OpenInApp));
    }
    Items.Add(FContentBrowserSteps::Action("Show in Folder", EContentAction::ShowInFolder));
    Items.Add(FContentBrowserSteps::Action("Rename", EContentAction::Rename, bCanEdit, false, "command: asset.rename"));
    Items.Add(FContentBrowserSteps::Action("Duplicate", EContentAction::Duplicate, bCanEdit, false, "command: asset.duplicate"));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Unavailable("Reimport", "Assets load fresh from their files when the editor starts; reimport with import settings is not built yet"));
    Items.Add(FMenus::Unavailable("Reimport with New File\xE2\x80\xA6", "Reimport with import settings is not built yet"));
    Items.Add(FMenus::SubmenuBegin("Create"));
    Items.Add(FMenus::Unavailable("Sprite Sheet from This", "Sprite sheets are not built yet"));
    Items.Add(FMenus::Unavailable("Tileset from This", "Tilemaps are not built yet"));
    Items.Add(FMenus::Unavailable("Material Using This", "Materials are not built yet"));
    Items.Add(FMenus::SubmenuEnd());

    Items.Add(FMenus::Separator());
    Items.Add(FContentBrowserSteps::Action("Show References", EContentAction::ShowReferences, true, false, "The details beside the tiles list what points at the asset"));
    Items.Add(FContentBrowserSteps::Action("Copy GUID", EContentAction::CopyId));

    Items.Add(FMenus::Separator());
    FMenuItem Delete = FContentBrowserSteps::Action("Delete", EContentAction::Delete, bCanEdit, false, "command: asset.delete; asks first when references would break");
    Delete.Tone = EUITone::Error;
    Items.Add(MoveTemp(Delete));
    return Items;
}

FMenus::FRunResult FContentBrowser::RunMenuItem(FContentBrowserData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    const FAssetEntry* const Found = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
    const FAssetEntry Entry = Found != nullptr ? *Found : FAssetEntry();
    switch (static_cast<EContentAction>(Item.Action))
    {
    case EContentAction::OpenScene:
        FContentBrowserSteps::OpenScene(Editor, Entry);
        break;
    case EContentAction::EditPrefab:
        FContentBrowserSteps::EditPrefab(Editor, Entry);
        break;
    case EContentAction::PlaceInScene:
        if (Entry.Type == EAssetType::Mesh)
        {
            FAssetPlacement::Place(Editor, Entry, Editor.GetViewCenter());
            break;
        }
        (void)Editor.RunCommandInScene("prefab.place", MCommandArguments().Set("prefab", Entry.Id.ToString()));
        break;
    case EContentAction::ViewAsset:
        return FContentBrowserSteps::ViewAsset(Editor, Entry);
    case EContentAction::PlaySound:
        return FContentBrowserSteps::PlaySound(Data, Editor, Entry);
    case EContentAction::OpenInApp:
        return FContentBrowserSteps::OpenWithSystem(Entry.SourcePath);
    case EContentAction::ShowInFolder:
        return FContentBrowserSteps::OpenWithSystem(FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(FPath::GetDirectory(Entry.SourcePath)) : FPath::GetDirectory(Entry.SourcePath));
    case EContentAction::Rename:
        StartRename(Data, Editor);
        break;
    case EContentAction::Duplicate:
        Duplicate(Data, Editor);
        break;
    case EContentAction::ShowReferences:
        Data.ReferencesAt = UINT64_MAX;
        break;
    case EContentAction::CopyId:
        return CopyId(Data);
    case EContentAction::Delete:
        AskDelete(Data);
        break;
    case EContentAction::ToggleFilters:
        Data.bShowFilters = !Data.bShowFilters;
        Editor.GetApplication().SetUserSetting(FiltersSetting, Data.bShowFilters ? "true" : "false");
        break;
    case EContentAction::ToggleFilterChip:
    {
        const TOptional<EAssetType> Type = FAssetTypes::FromName(Item.Value);
        if (Type.IsSet())
        {
            if (Data.FilterChips.Contains(Type.GetValue()))
            {
                Data.FilterChips.Remove(Type.GetValue());
                Data.TypeFilters.Remove(Type.GetValue());
            }
            else
            {
                Data.FilterChips.Add(Type.GetValue());
            }
            TArray<FString> Names;
            for (const EAssetType Kind : ContentTypes)
            {
                if (Data.FilterChips.Contains(Kind))
                {
                    Names.Add(FString(FAssetTypes::GetName(Kind)));
                }
            }
            Editor.GetApplication().SetUserSetting(FilterChipsSetting, FString::Join(Names, ","));
        }
        break;
    }
    case EContentAction::ClearFilters:
        ClearFilters(Data);
        break;
    case EContentAction::RowsCompact:
    case EContentAction::RowsComfortable:
        Data.bComfortableRows = static_cast<EContentAction>(Item.Action) == EContentAction::RowsComfortable;
        Editor.GetApplication().SetUserSetting(RowsSetting, Data.bComfortableRows ? "Comfortable" : "Compact");
        break;
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    {
        static constexpr FStringView Names[] = {"Small", "Medium", "Large"};
        const int32 Index = static_cast<int32>(Item.Action) - static_cast<int32>(EContentAction::TilesSmall);
        Data.TileSize = static_cast<EContentTileSize>(Index);
        Editor.GetApplication().SetUserSetting(TilesSetting, Names[Index]);
        break;
    }
    }
    return {};
}

FContentDetailsView FContentBrowser::GetDetails(FContentBrowserData& Data, MEditor& Editor)
{
    FContentDetailsView View;
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
    const FAssetEntry* const Found = Registry.Find(Data.Selected);
    if (Found == nullptr)
    {
        return View;
    }
    const FAssetEntry Entry = *Found;
    FContentBrowserSteps::RefreshReferences(Data, Editor);

    // The kind, the name, a line about it, where it is, its id and the file that keeps the id
    const FStringView TypeName = FAssetThumbnails::GetTypeName(Entry.Type);
    View.bHasAsset = true;
    View.TypeTag = FString(TypeName).ToUpper();
    View.Tone = FContentBrowserSteps::GetTone(Entry.Type);
    View.Name = FPath::GetBaseFileName(Entry.SourcePath);
    View.Line = FString::Format("{} \xC2\xB7 {}", TypeName, Data.Info);
    View.MoreLine = Data.InfoMore;
    View.MoreTooltip = Data.InfoWarnings;
    View.Path = FAssetCommands::GetContentPath(Entry, Registry);
    View.FullId = Entry.Id.ToString();
    View.ShortId = View.FullId.Left(13);
    View.MetaFile = FPath::GetFileName(FString::Format("{}.meta", Entry.SourcePath));
    View.Note = Data.Note;
    View.bNoteFailed = Data.bNoteFailed;
    View.bCanEdit = !Editor.IsPlaying();
    View.bRenaming = Data.bRenaming;
    View.Draft = Data.Draft;

    // The delete's question: what will break
    View.bConfirmingDelete = Data.bConfirmingDelete;
    View.bDeleteBreaks = !Data.References.IsEmpty();
    View.DeleteTitle = View.bDeleteBreaks ? FString::Format("{} {} will break", Data.References.Num(), Data.References.Num() == 1 ? "reference" : "references") : FString::Format("Delete {}?", FPath::GetFileName(Entry.SourcePath));
    View.DeleteText = View.bDeleteBreaks ? FString("They keep pointing at this id and show up in Problems until you fix them. The files go to the project's Saved/Deleted folder, from where they can be put back.")
                                         : FString("Nothing uses it. Its files go to the project's Saved/Deleted folder.");
    View.DeleteButton = View.bDeleteBreaks ? FString("Delete Anyway") : FString("Delete");

    // What points at it, and what it points at
    View.ReferencesTitle = FString::Format("Referenced by \xC2\xB7 {}", Data.References.Num());
    for (const FAssetReference& Reference : Data.References)
    {
        View.References.Add({.Where = Reference.Where, .Field = Reference.Field});
    }
    for (const FAssetId Dependency : Data.Dependencies)
    {
        if (const FAssetEntry* const Used = Registry.Find(Dependency))
        {
            View.Dependencies.Add({.Id = Dependency, .Path = FAssetCommands::GetContentPath(*Used, Registry)});
        }
    }
    return View;
}

void FContentBrowser::StartRename(FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
    if (Entry == nullptr)
    {
        return;
    }
    Data.bRenaming = true;
    Data.bConfirmingDelete = false;
    Data.Draft = FPath::GetBaseFileName(Entry->SourcePath);
}

void FContentBrowser::SetDraft(FContentBrowserData& Data, FStringView Text)
{
    Data.Draft = FString(Text);
    Data.Note.Clear();
}

void FContentBrowser::ConfirmRename(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.rename", MCommandArguments().Set("name", Data.Draft));
    Data.bRenaming = Data.bNoteFailed;
}

void FContentBrowser::Duplicate(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.duplicate", {});
}

void FContentBrowser::StartMove(FContentBrowserData& Data, MEditor& Editor)
{
    if (const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected))
    {
        Data.MoveTarget = FContentBrowserSteps::GetFolderOf(Editor, *Entry);
    }
}

TArray<FContentMoveChoiceView> FContentBrowser::GetMoveChoices(const FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
    const FString Current = Entry != nullptr ? FContentBrowserSteps::GetFolderOf(Editor, *Entry) : FString();
    TArray<FContentMoveChoiceView> Choices;
    for (const FContentFolderView& Folder : FContentBrowserSteps::GatherFolders(Editor))
    {
        Choices.Add({.Label = Folder.Path.IsEmpty() ? FString("Content") : FString::Format("Content/{}", Folder.Path), .Path = Folder.Path, .bCurrent = Folder.Path == Current});
    }
    return Choices;
}

void FContentBrowser::MoveTo(FContentBrowserData& Data, MEditor& Editor, FStringView Folder)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
    if (Entry != nullptr && Folder != FContentBrowserSteps::GetFolderOf(Editor, *Entry))
    {
        FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.move", MCommandArguments().Set("folder", Folder));
    }
}

void FContentBrowser::AskDelete(FContentBrowserData& Data)
{
    Data.bConfirmingDelete = true;
    Data.bRenaming = false;
}

void FContentBrowser::ConfirmDelete(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.delete", MCommandArguments().Set("force", "true"));
    Data.bConfirmingDelete = false;
}

FMenus::FRunResult FContentBrowser::CopyId(const FContentBrowserData& Data)
{
    SUI::CopyToClipboard(Data.Selected.ToString());
    return {.Message = FString("Copied the id."), .Kind = EUINotify::Success};
}
