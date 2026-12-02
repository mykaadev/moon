#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "MEditor.h"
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
#include "World/Library/FTopDownPlane.h"

#include <cfloat>

// The user settings that keep the panel's columns and view options
static constexpr FStringView FoldersWidthSetting = "editor.ContentBrowser.FoldersWidth";
static constexpr FStringView DetailsWidthSetting = "editor.ContentBrowser.DetailsWidth";
static constexpr FStringView RowsSetting = "editor.ContentBrowser.Rows";
static constexpr FStringView TilesSetting = "editor.ContentBrowser.Tiles";
static constexpr FStringView FiltersSetting = "editor.ContentBrowser.Filters";
static constexpr FStringView FilterChipsSetting = "editor.ContentBrowser.FilterChips";

// Every kind of asset, in the order of the filter chips
static constexpr EAssetType ContentTypes[] = {EAssetType::Scene, EAssetType::Prefab, EAssetType::Texture, EAssetType::Flipbook, EAssetType::Sound, EAssetType::Font, EAssetType::Data, EAssetType::InputActions, EAssetType::Widget, EAssetType::Style};

// The steps the public functions share
class FContentBrowserSteps final
{
public: // Functions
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

    /** The kind of an asset for people */
    [[nodiscard]] static FStringView GetTypeName(EAssetType Type) { return Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Type); }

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
        }
        return EUITone::Muted;
    }

    /** The texture of the asset Id, loaded once */
    [[nodiscard]] static TSharedPtr<MTexture> FindPicture(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
    {
        if (const TSharedPtr<MTexture>* const Found = Data.Pictures.Find(Id))
        {
            return *Found;
        }
        TResult<TSharedPtr<MTexture>> Loaded = Editor.GetApplication().GetAssets().LoadTexture(Id);
        return Data.Pictures.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MTexture>());
    }

    /** The icon of a kind of asset, on a tile without a picture */
    [[nodiscard]] static EUIIcon GetTypeIcon(EAssetType Type)
    {
        switch (Type)
        {
        case EAssetType::Scene:        return EUIIcon::Scene;
        case EAssetType::Prefab:       return EUIIcon::Prefab;
        case EAssetType::Texture:      return EUIIcon::Sprite;
        case EAssetType::Flipbook:     return EUIIcon::Film;
        case EAssetType::Sound:        return EUIIcon::Sound;
        case EAssetType::Font:         return EUIIcon::Type;
        case EAssetType::Data:         return EUIIcon::Braces;
        case EAssetType::InputActions: return EUIIcon::Gamepad;
        case EAssetType::Widget:       return EUIIcon::LayoutPanel;
        case EAssetType::Style:        return EUIIcon::Palette;
        }
        return EUIIcon::File;
    }

    /** The waveform of the sound Entry, found once */
    [[nodiscard]] static const TArray<float>& FindWaveform(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
    {
        if (const TArray<float>* const Found = Data.Waveforms.Find(Entry.Id))
        {
            return *Found;
        }
        const TSharedPtr<MSound> Sound = FindSound(Data, Editor, Entry);
        return Data.Waveforms.Add(Entry.Id, Sound.IsValid() ? Sound->GetPeaks(40) : TArray<float>());
    }

    /** Shows the flipbook Entry's frame of now on Tile: its sheet, and the frame's part of it */
    static void ShowFlipbook(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry, FContentTileView& Tile)
    {
        const FFlipbook* const Flipbook = Editor.GetApplication().GetAssets().FindFlipbook(Entry.Id);
        const TSharedPtr<MTexture> Sheet = Flipbook != nullptr ? FindPicture(Data, Editor, Flipbook->Texture) : TSharedPtr<MTexture>();
        if (!Sheet.IsValid())
        {
            return;
        }
        const FVector2 SheetSize = Sheet->GetSize();
        const int32 Frame = FFlipbooks::GetFrameAt(*Flipbook, static_cast<float>(Editor.GetApplication().GetRunSeconds()));
        const FVector2 Position = FFlipbooks::GetFramePosition(*Flipbook, Frame);
        Tile.PictureId = Sheet->GetUITextureId();
        Tile.PictureSize = Flipbook->FrameSize;
        Tile.PictureUvMin = {Position.X / SheetSize.X, Position.Y / SheetSize.Y};
        Tile.PictureUvMax = {(Position.X + Flipbook->FrameSize.X) / SheetSize.X, (Position.Y + Flipbook->FrameSize.Y) / SheetSize.Y};
    }

    /** Shows the prefab Entry's sprites on Tile, as the prefab places them, fitted into a square */
    static void ShowPrefab(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry, FContentTileView& Tile)
    {
        MPrefabLibrary& Prefabs = Editor.GetApplication().GetPrefabs();
        if (MWorld* const World = Prefabs.GetWorld(Entry.Id))
        {
            World->RefreshTransforms();
        }

        // Each shown sprite's box on the plane, with the screen's down as the plane's -Y; a prefab
        // whose sprites are all hidden until the game shows them, such as a flame, shows them anyway
        FVector2 Low{FLT_MAX, FLT_MAX};
        FVector2 High{-FLT_MAX, -FLT_MAX};
        TArray<FContentPicturePart> Parts;
        const TArray<FString> Paths = Prefabs.GetPaths(Entry.Id);
        const bool bAnyShown = Paths.ContainsByPredicate([&Prefabs, &Entry](const FString& Path)
        {
            const MEntity Member = Prefabs.FindPath(Entry.Id, Path);
            return Member.IsValid() && Member.Has<FSpriteComponent>() && Member.Get<FSpriteComponent>().bVisible;
        });
        for (const FString& Path : Paths)
        {
            const MEntity Member = Prefabs.FindPath(Entry.Id, Path);
            const FSpriteComponent* const Sprite = Member.IsValid() ? Member.Find<FSpriteComponent>() : nullptr;
            const FTransformComponent* const Transform = Member.IsValid() ? Member.Find<FTransformComponent>() : nullptr;
            const TSharedPtr<MTexture> Picture = Sprite != nullptr && (Sprite->bVisible || !bAnyShown) && Transform != nullptr ? FindPicture(Data, Editor, Sprite->Texture) : TSharedPtr<MTexture>();
            if (!Picture.IsValid())
            {
                continue;
            }
            const FVector2 Center = FTopDownPlane::ToPlane(Transform->World.Location);
            const FVector2 Half{Sprite->Size.X * Transform->World.Scale.X * 0.5f, Sprite->Size.Y * Transform->World.Scale.Y * 0.5f};
            FContentPicturePart Part{.PictureId = Picture->GetUITextureId(), .Min = {Center.X - Half.X, -Center.Y - Half.Y}, .Max = {Center.X + Half.X, -Center.Y + Half.Y}, .Tint = Sprite->Tint};
            if (Sprite->RegionSize.X > 0.0f && Sprite->RegionSize.Y > 0.0f)
            {
                const FVector2 Whole = Picture->GetSize();
                Part.UvMin = {Sprite->RegionPosition.X / Whole.X, Sprite->RegionPosition.Y / Whole.Y};
                Part.UvMax = {(Sprite->RegionPosition.X + Sprite->RegionSize.X) / Whole.X, (Sprite->RegionPosition.Y + Sprite->RegionSize.Y) / Whole.Y};
            }
            Low = {FMath::Min(Low.X, Part.Min.X), FMath::Min(Low.Y, Part.Min.Y)};
            High = {FMath::Max(High.X, Part.Max.X), FMath::Max(High.Y, Part.Max.Y)};
            Parts.Add(Part);
        }
        if (Parts.IsEmpty())
        {
            return;
        }

        // From the plane to the picture's box, from 0 to 1, keeping the prefab's shape
        const float Span = FMath::Max(FMath::Max(High.X - Low.X, High.Y - Low.Y), 1.0f);
        const FVector2 Offset{(Span - (High.X - Low.X)) * 0.5f, (Span - (High.Y - Low.Y)) * 0.5f};
        for (FContentPicturePart& Part : Parts)
        {
            Part.Min = (Part.Min - Low + Offset) * (1.0f / Span);
            Part.Max = (Part.Max - Low + Offset) * (1.0f / Span);
        }
        Tile.Parts = MoveTemp(Parts);
    }

    /** The sound of Entry, loaded once */
    [[nodiscard]] static TSharedPtr<MSound> FindSound(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
    {
        if (const TSharedPtr<MSound>* const Found = Data.Sounds.Find(Entry.Id))
        {
            return *Found;
        }
        TResult<TSharedPtr<MSound>> Loaded = Editor.GetApplication().GetAssets().LoadSound(Entry.Id);
        return Data.Sounds.Add(Entry.Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MSound>());
    }

    /** A line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] static FString Describe(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
    {
        switch (Entry.Type)
        {
        case EAssetType::Texture:
        {
            const TSharedPtr<MTexture> Picture = FindPicture(Data, Editor, Entry.Id);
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
        case EAssetType::Sound:
        {
            const TSharedPtr<MSound> Sound = FindSound(Data, Editor, Entry);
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
        if (Data.ReferencesOf == Data.Selected && Data.ReferencesAt == Changes)
        {
            return;
        }
        Data.ReferencesOf = Data.Selected;
        Data.ReferencesAt = Changes;
        const FAssetCommandContext Context = Editor.GetAssetContext();
        Data.References = FAssetCommands::FindReferences(Data.Selected, Context);
        Data.Dependencies = FAssetCommands::FindDependencies(Data.Selected, Context);
        const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Data.Selected);
        Data.Info = Entry != nullptr ? Describe(Data, Editor, *Entry) : FString();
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

    /** Adds an entity in the middle of the view with a sprite of the texture Entry, Size centimeters: in the edit world as one transaction of commands, in the play world at once */
    static void PlaceSprite(MEditor& Editor, const FAssetEntry& Entry, FVector2 Size)
    {
        const FString Name = FPath::GetBaseFileName(Entry.SourcePath);
        if (Editor.IsPlaying())
        {
            const MEntity Sprite = Editor.AddEntity(Editor.GetViewCenter());
            Sprite.Get<FNameComponent>().Name = Name;
            Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
            return;
        }
        const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", FPath::GetFileName(Entry.SourcePath)), EChangeSource::Editor);
        const FVector Location = Editor.GetViewCenter();
        const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", MCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
        if (!Created.IsSet())
        {
            return;
        }
        const FString Reference = FWorldCommands::GetReference(Created->Entity);
        (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "Sprite"));
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Texture").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Size").Set("value", FString::Format("[{}, {}]", Size.X, Size.Y)));
    }

    /** Plays the sound Entry once, ending the one heard before */
    [[nodiscard]] static FMenus::FRunResult PlaySound(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
    {
        MAudio& Audio = Editor.GetApplication().GetAudio();
        Audio.Stop(Data.Hearing);
        const TSharedPtr<MSound> Sound = FindSound(Data, Editor, Entry);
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
    for (const FStringView Name : {FoldersWidthSetting, DetailsWidthSetting, RowsSetting, TilesSetting, FiltersSetting, FilterChipsSetting})
    {
        Editor.GetApplication().GetSettings().Unregister(Name);
    }
    Data.Pictures.Clear();
    Data.Sounds.Clear();
    Data.Waveforms.Clear();
}

FMenus::FRunResult FContentBrowser::Update(FContentBrowserData& Data, MEditor& Editor)
{
    // A sound whose file changed is read again for its waveform; textures reload in place by themselves
    for (const FFileChange& Change : Editor.GetApplication().GetAssets().GetChangedFiles())
    {
        for (const FAssetEntry& Entry : Editor.GetApplication().GetAssets().GetRegistry().GetEntries())
        {
            if (Entry.Type == EAssetType::Sound && FPath::Normalize(Entry.SourcePath) == Change.Path)
            {
                Data.Sounds.Remove(Entry.Id);
                Data.Waveforms.Remove(Entry.Id);
            }
        }
    }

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
            Chips.Add({.Label = FString(FContentBrowserSteps::GetTypeName(Type)), .Type = Type, .Color = GetTypeColor(Type), .bOn = bOn});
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

FColor FContentBrowser::GetTypeColor(EAssetType Type)
{
    switch (Type)
    {
    case EAssetType::Scene:        return FColor::FromHex(0x86A9F4);
    case EAssetType::Prefab:       return FColor::FromHex(0x8FD3E0);
    case EAssetType::Texture:      return FColor::FromHex(0xA9D18E);
    case EAssetType::Flipbook:     return FColor::FromHex(0x7FD1B9);
    case EAssetType::Sound:        return FColor::FromHex(0xC2A6F4);
    case EAssetType::Font:         return FColor::FromHex(0xC5CAD3);
    case EAssetType::Data:         return FColor::FromHex(0xE6B061);
    case EAssetType::InputActions: return FColor::FromHex(0xF2A27E);
    case EAssetType::Widget:       return FColor::FromHex(0xE58AB5);
    case EAssetType::Style:        return FColor::FromHex(0xD9C27E);
    }
    return FColor::FromHex(0xC5CAD3);
}

FColor FContentBrowser::GetTypeBackground(EAssetType Type)
{
    // The kind's color, a sixth of the way from the panel's dark
    return FColor::Lerp(FColor::FromHex(0x15181D), GetTypeColor(Type), 0.16f);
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
    Data.ImportDialog.OpenFile(Editor.GetApplication(), "Images, fonts, data and input", "png;ttf;toml;input");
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
        FMenuItem Item = FContentBrowserSteps::Action(FContentBrowserSteps::GetTypeName(Type), EContentAction::ToggleFilterChip, true, Data.FilterChips.Contains(Type));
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
        FContentTileView Tile{.Id = Entry.Id, .Name = FPath::GetFileName(Entry.SourcePath), .TypeName = FString(FContentBrowserSteps::GetTypeName(Entry.Type))};
        Tile.Color = GetTypeColor(Entry.Type);
        Tile.Background = GetTypeBackground(Entry.Type);
        Tile.Icon = FContentBrowserSteps::GetTypeIcon(Entry.Type);
        Tile.bSelected = Entry.Id == Data.Selected;
        const FStringView Hint = Entry.Type == EAssetType::Texture ? FStringView("Double-click to place it as a sprite")
                                 : Entry.Type == EAssetType::Scene ? FStringView("Double-click to open it")
                                 : Entry.Type == EAssetType::Prefab ? FStringView("Double-click to edit it in a tab of its own")
                                 : Entry.Type == EAssetType::Sound ? FStringView("Double-click to hear it")
                                                                   : FStringView();
        Tile.Tooltip = Hint.IsEmpty() ? Entry.SourcePath : FString::Format("{}\n{}", Entry.SourcePath, Hint);
        // A picture of what the asset is: a texture's own, a flipbook's frame of now, a prefab's sprites, a sound's waveform
        if (Entry.Type == EAssetType::Texture)
        {
            if (const TSharedPtr<MTexture> Picture = FContentBrowserSteps::FindPicture(Data, Editor, Entry.Id); Picture.IsValid())
            {
                Tile.PictureId = Picture->GetUITextureId();
                Tile.PictureSize = Picture->GetSize();
            }
        }
        else if (Entry.Type == EAssetType::Flipbook)
        {
            FContentBrowserSteps::ShowFlipbook(Data, Editor, Entry, Tile);
        }
        else if (Entry.Type == EAssetType::Prefab)
        {
            FContentBrowserSteps::ShowPrefab(Data, Editor, Entry, Tile);
        }
        else if (Entry.Type == EAssetType::Sound)
        {
            Tile.Waveform = FContentBrowserSteps::FindWaveform(Data, Editor, Entry);
        }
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

FMenus::FRunResult FContentBrowser::Open(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Found = Editor.GetApplication().GetAssets().GetRegistry().Find(Id);
    if (Found == nullptr)
    {
        return {};
    }
    const FAssetEntry Entry = *Found;
    if (Entry.Type == EAssetType::Texture)
    {
        const TSharedPtr<MTexture> Picture = FContentBrowserSteps::FindPicture(Data, Editor, Id);
        FContentBrowserSteps::PlaceSprite(Editor, Entry, Picture.IsValid() ? Picture->GetSize() : FVector2{100.0f, 100.0f});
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
    Items.Add(FMenus::Header(FString::Format("{} \xC2\xB7 {}", FPath::GetFileName(Entry->SourcePath), FContentBrowserSteps::GetTypeName(Entry->Type))));
    if (Entry->Type == EAssetType::Scene)
    {
        Items.Add(FContentBrowserSteps::Action("Open Scene", EContentAction::OpenScene, bCanEdit));

        // A scene goes into another as an instance; not into itself
        const bool bOpen = FPath::Normalize(Entry->SourcePath) == FPath::Normalize(Editor.GetScene().GetSceneFile());
        Items.Add(FContentBrowserSteps::Action("Place in Scene", EContentAction::PlaceInScene, bCanEdit && !bOpen, false,
            bOpen ? "This scene is open: a scene cannot hold itself." : "Places this scene as an instance: its entities under a new root, without its World Settings. command: prefab.place"));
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
        (void)Editor.RunCommandInScene("prefab.place", MCommandArguments().Set("prefab", Entry.Id.ToString()));
        break;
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
    const FStringView TypeName = FContentBrowserSteps::GetTypeName(Entry.Type);
    View.bHasAsset = true;
    View.TypeTag = FString(TypeName).ToUpper();
    View.Tone = FContentBrowserSteps::GetTone(Entry.Type);
    View.Name = FPath::GetBaseFileName(Entry.SourcePath);
    View.Line = FString::Format("{} \xC2\xB7 {}", TypeName, Data.Info);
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
