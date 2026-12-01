#include "ContentBrowserPanel.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Audio/Sound.h"
#include "Commands.h"
#include "Editor.h"
#include "EditorMenus.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "SceneDialogs.h"
#include "SceneDocument.h"
#include "Platform/PlatformShell.h"
#include "Rendering/Texture.h"
#include "Transactions.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "World/Scene.h"
#include "WorldCommands.h"

// The id of the Content Browser panel
static constexpr FStringView ContentBrowserPanelId = "Assets.ContentBrowser";

SContentBrowserPanel::SContentBrowserPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SContentBrowserPanel::~SContentBrowserPanel() = default;

void SContentBrowserPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(ContentBrowserPanelId),
        .Title = "Content Browser",
        .Group = "Assets",
        .Icon = EUIIcon::Folder,
        .DefaultDock = EUIDock::Left,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SContentBrowserPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(ContentBrowserPanelId);
    Pictures.Clear();
}

void SContentBrowserPanel::BrowseTo(FAssetId Id)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Id);
    if (Entry == nullptr)
    {
        return;
    }
    Folder = GetFolderOf(*Entry);
    TypeFilter.Reset();
    Search.Clear();
    Selected = Id;
    bRenaming = false;
    bConfirmingDelete = false;
    Note.Clear();
}

EUITone SContentBrowserPanel::GetTone(EAssetType Type)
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
        return EUITone::Accent;
    case EAssetType::Prefab:
        return EUITone::Prefab;
    case EAssetType::Sound:
        return EUITone::Accent;
    }
    return EUITone::Muted;
}

FString SContentBrowserPanel::GetFolderOf(const FAssetEntry& Entry) const
{
    // A scene's folder is the scene itself, so it sits in the folder above
    const FString Path = FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry());
    const FString Directory = FPath::GetDirectory(Path);
    return FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(Directory) : Directory;
}

TArray<SContentBrowserPanel::FFolder> SContentBrowserPanel::GatherFolders(const TArray<FAssetEntry>& Entries) const
{
    // Content, then every folder that holds an asset and the folders above it, each with what is in it and under it
    TArray<FFolder> Folders{{FString(), Entries.Num()}};
    for (const FAssetEntry& Entry : Entries)
    {
        for (FString Path = GetFolderOf(Entry); !Path.IsEmpty() && Path != "."; Path = FPath::GetDirectory(Path))
        {
            bool bFound = false;
            for (FFolder& Existing : Folders)
            {
                if (Existing.Path == Path)
                {
                    ++Existing.Count;
                    bFound = true;
                }
            }
            if (!bFound)
            {
                Folders.Add({Path, 1});
            }
        }
    }
    Folders.Sort(
        [](const FFolder& Left, const FFolder& Right)
        {
            return Left.Path < Right.Path;
        });
    return Folders;
}

FString SContentBrowserPanel::Describe(const FAssetEntry& Entry)
{
    switch (Entry.Type)
    {
    case EAssetType::Texture:
    {
        const TSharedPtr<MTexture>* const Picture = Pictures.Find(Entry.Id);
        if (Picture != nullptr && Picture->IsValid())
        {
            const FVector2 Size = (*Picture)->GetSize();
            return FString::Format("{:.0f} \xC3\x97 {:.0f} px", Size.X, Size.Y);
        }
        return FString("an image that cannot be loaded");
    }
    case EAssetType::Font:
        return FString("TrueType font");
    case EAssetType::Data:
        return FString("authored values");
    case EAssetType::InputActions:
        return FString("input contexts, actions and bindings");
    case EAssetType::Sound:
    {
        const TSharedPtr<MSound> Sound = FindSound(Entry);
        return Sound.IsValid() ? FString::Format("{:.2f} s sound", Sound->GetDuration()) : FString("a sound that cannot be read");
    }
    case EAssetType::Prefab:
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FScene::GetObjectsDirectory(Entry.SourcePath));
        const int32 Count = Files.IsOk() ? Files->Num() : 0;
        return FString::Format("{} {}", Count, Count == 1 ? "entity" : "entities");
    }
    case EAssetType::Scene:
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FScene::GetObjectsDirectory(Entry.SourcePath));
        const int32 Count = Files.IsOk() ? Files->Num() : 0;
        return FString::Format("{} object {}", Count, Count == 1 ? "file" : "files");
    }
    }
    return FString();
}

void SContentBrowserPanel::Draw()
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
    const TArray<FAssetEntry> Entries = Registry.GetEntries();
    if (!Selected.IsValid() || Registry.Find(Selected) == nullptr)
    {
        Selected = FAssetId();
        bRenaming = false;
        bConfirmingDelete = false;
    }

    // A file picked for import goes into the shown folder
    if (const TOptional<FString> Picked = ImportDialog.TakeResult())
    {
        FCommandArguments Arguments;
        Arguments.Set("file", Picked.GetValue());
        if (!Folder.IsEmpty())
        {
            Arguments.Set("folder", Folder);
        }
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("asset.import", Arguments))
        {
            SUI::Notify(EUINotify::Success, Result->Message);
        }
    }
    if (const TOptional<FString> Error = ImportDialog.TakeError())
    {
        SUI::Notify(EUINotify::Warning, Error.GetValue());
    }

    DrawToolBar(Entries);

    // Three columns: the folders, the tiles and the selected asset's details
    const FVector2 Room = SUI::GetAvailableSize();
    const float FoldersWidth = FMath::Min(SUI::Scaled(170.0f), Room.X * 0.22f);
    const float DetailsWidth = FMath::Min(SUI::Scaled(270.0f), Room.X * 0.34f);
    const float Spacing = SUI::GetItemSpacing().X;
    DrawFolders(GatherFolders(Entries), FoldersWidth, Room.Y);
    SUI::SameLine();
    DrawTiles(Entries, Room.X - FoldersWidth - DetailsWidth - Spacing * 2.0f, Room.Y);
    SUI::SameLine();
    DrawDetails(DetailsWidth, Room.Y);
}

void SContentBrowserPanel::DrawToolBar(const TArray<FAssetEntry>& Entries)
{
    // The breadcrumb: Content, then each folder down to the shown one; a click goes there
    if (SUI::Button("Content", Folder.IsEmpty() ? EUIButton::Outline : EUIButton::Ghost))
    {
        Folder.Clear();
    }
    FString Walked;
    for (const FString& Part : Folder.Split("/", true))
    {
        Walked = Walked.IsEmpty() ? Part : FString::Format("{}/{}", Walked, Part);
        SUI::SameLine(2.0f);
        SUI::Text("/", EUITone::Faint);
        SUI::SameLine(2.0f);
        if (SUI::Button(FString::Format("{}##Crumb.{}", Part, Walked), Walked == Folder ? EUIButton::Outline : EUIButton::Ghost))
        {
            Folder = Walked;
        }
    }

    // A chip for each kind of asset that the project has
    SUI::SameLine(12.0f);
    if (SUI::Button("All", !TypeFilter.IsSet() ? EUIButton::Outline : EUIButton::Ghost))
    {
        TypeFilter.Reset();
    }
    for (const EAssetType Type : {EAssetType::Scene, EAssetType::Prefab, EAssetType::Texture, EAssetType::Sound, EAssetType::Font, EAssetType::Data, EAssetType::InputActions})
    {
        bool bPresent = false;
        for (const FAssetEntry& Entry : Entries)
        {
            bPresent = bPresent || Entry.Type == Type;
        }
        if (!bPresent)
        {
            continue;
        }
        SUI::SameLine(4.0f);
        const bool bOn = TypeFilter.IsSet() && TypeFilter.GetValue() == Type;
        const FStringView Name = Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Type);
        if (SUI::Button(FString::Format("{}##Type", Name), bOn ? EUIButton::Outline : EUIButton::Ghost))
        {
            if (bOn)
            {
                TypeFilter.Reset();
            }
            else
            {
                TypeFilter = Type;
            }
        }
    }

    // The search, then Import…
    SUI::SameLine(12.0f);
    const float ImportWidth = SUI::GetButtonWidth("Import\xE2\x80\xA6", EUIIcon::Plus);
    SUI::SetNextWidth(FMath::Max(SUI::GetAvailableSize().X - ImportWidth - SUI::GetItemSpacing().X, SUI::Scaled(80.0f)));
    (void)SUI::SearchBox("Search", Search, "Search assets");
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(Editor.IsPlaying() || ImportDialog.IsOpen());
        if (SUI::Button("Import\xE2\x80\xA6", EUIButton::Secondary, EUIIcon::Plus))
        {
            ImportDialog.OpenFile(Editor.GetApplication(), "Images, fonts, data and input", "png;ttf;toml;input");
        }
    }
    SUI::Tooltip(Folder.IsEmpty() ? FString("Copy a file into Content as a new asset") : FString::Format("Copy a file into {} as a new asset", Folder));
}

void SContentBrowserPanel::DrawFolders(const TArray<FFolder>& Folders, float Width, float Height)
{
    SUI::BeginRegion("Folders", {Width, Height}, true);
    for (const FFolder& Entry : Folders)
    {
        // Indented by depth, with the count at the end
        const int32 Depth = Entry.Path.IsEmpty() ? 0 : Entry.Path.Split("/", true).Num();
        const FString Name = Entry.Path.IsEmpty() ? FString("Content") : FPath::GetFileName(Entry.Path);
        if (SUI::SelectableRow(FString::Format("Folder.{}", Entry.Path), Entry.Path == Folder))
        {
            Folder = Entry.Path;
        }
        SUI::Indent(static_cast<float>(Depth) * 10.0f);
        SUI::Icon(Entry.Path == Folder ? EUIIcon::FolderOpen : EUIIcon::Folder, EUITone::Warning);
        SUI::SameLine(5.0f);
        SUI::Text(Name, Entry.Path == Folder ? EUITone::Normal : EUITone::Muted);
        const FString Count = FString::Format("{}", Entry.Count);
        SUI::SameLine();
        SUI::AlignRight(SUI::MeasureText(Count, EUIFont::MonoSmall));
        SUI::TextInFont(Count, EUIFont::MonoSmall, EUITone::Faint);
        SUI::Unindent(static_cast<float>(Depth) * 10.0f);
    }
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawTiles(const TArray<FAssetEntry>& Entries, float Width, float Height)
{
    SUI::BeginRegion("Tiles", {Width, Height});

    // Tiles at least 78 px wide fill the width
    const float Gap = SUI::Scaled(6.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(78.0f) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    int32 Shown = 0;
    for (const FAssetEntry& Entry : Entries)
    {
        const FString EntryFolder = GetFolderOf(Entry);
        const bool bInFolder = Folder.IsEmpty() || EntryFolder == Folder || EntryFolder.StartsWith(FString::Format("{}/", Folder));
        const bool bType = !TypeFilter.IsSet() || TypeFilter.GetValue() == Entry.Type;
        const bool bSearch = Search.IsEmpty() || FPath::GetFileName(Entry.SourcePath).Contains(Search, ECaseSensitivity::Insensitive) || Entry.Id.ToString().Contains(Search, ECaseSensitivity::Insensitive);
        if (!bInFolder || !bType || !bSearch)
        {
            continue;
        }
        if (Shown % Columns != 0)
        {
            SUI::SameLine(6.0f);
        }
        ++Shown;
        if (!DrawTile(Entry, TileWidth))
        {
            continue;
        }
        if (Entry.Type == EAssetType::Texture)
        {
            const TSharedPtr<MTexture>* const Picture = Pictures.Find(Entry.Id);
            PlaceSprite(Entry, Picture != nullptr && Picture->IsValid() ? (*Picture)->GetSize() : FVector2{100.0f, 100.0f});
        }
        else if (Entry.Type == EAssetType::Prefab && !Editor.IsPlaying())
        {
            (void)Editor.RunCommand("prefab.place", FCommandArguments().Set("prefab", Entry.Id.ToString()));
        }
        else if (Entry.Type == EAssetType::Sound)
        {
            PlaySound(Entry);
        }
        else if (Entry.Type == EAssetType::Scene && !Editor.IsPlaying())
        {
            Editor.GetSceneDialogs().Open(FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry())));
        }
    }
    if (Shown == 0)
    {
        SUI::TextWrapped(Entries.IsEmpty() ? "The project has no assets yet. Import a file, or put files in its Content folder." : "Nothing here matches the filter.", EUITone::Faint);
    }

    // The right-clicked asset's menu, opened in the same region as its tile
    if (bOpenAssetMenu)
    {
        SUI::OpenPopupMenu("Content.Asset");
        bOpenAssetMenu = false;
    }
    if (SUI::BeginPopupMenu("Content.Asset"))
    {
        if (const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Selected))
        {
            DrawAssetMenu(*Entry);
        }
        SUI::EndPopupMenu();
    }
    SUI::EndRegion();
}

bool SContentBrowserPanel::DrawTile(const FAssetEntry& Entry, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Padding = SUI::Scaled(4.0f);
    const float PictureHeight = SUI::Scaled(48.0f);
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(3.0f) + SUI::GetLineHeight(EUIFont::Small) + SUI::GetLineHeight(EUIFont::Section);
    const SUICanvas Canvas(FString::Format("Asset.{}", Entry.Id.ToString()), {Width, Height});
    const FVector2 Size = Canvas.GetSize();
    const bool bSelected = Entry.Id == Selected;
    if (bSelected || Canvas.IsHovered())
    {
        Canvas.FillRect(FVector2::Zero(), Size, bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(4.0f));
    }
    if (bSelected)
    {
        Canvas.StrokeRect(FVector2::Zero(), Size, Colors.Accent, 1.0f, SUI::Scaled(4.0f));
    }

    // The picture: the texture itself, fitted, or a block with the kind of asset
    const FVector2 PictureMin{Padding, Padding};
    const FVector2 PictureMax{Size.X - Padding, Padding + PictureHeight};
    Canvas.FillRect(PictureMin, PictureMax, Colors.Picture, SUI::Scaled(3.0f));
    const FStringView TypeName = Entry.Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Entry.Type);
    const EUITone Tone = GetTone(Entry.Type);
    if (Entry.Type == EAssetType::Texture)
    {
        TSharedPtr<MTexture>* Picture = Pictures.Find(Entry.Id);
        if (Picture == nullptr)
        {
            TResult<TSharedPtr<MTexture>> Loaded = Editor.GetApplication().GetAssets().LoadTexture(Entry.Id);
            Picture = &Pictures.Add(Entry.Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MTexture>());
        }
        if (Picture->IsValid())
        {
            const FVector2 TextureSize = (*Picture)->GetSize();
            const FVector2 Room = PictureMax - PictureMin;
            const float Scale = FMath::Min(Room.X / FMath::Max(TextureSize.X, 1.0f), Room.Y / FMath::Max(TextureSize.Y, 1.0f));
            const FVector2 Fitted = TextureSize * Scale;
            const FVector2 Min = PictureMin + (Room - Fitted) * 0.5f;
            Canvas.Image((*Picture)->GetUITextureId(), Min, Min + Fitted);
        }
    }
    else
    {
        const SUIFontScope Section(EUIFont::Section);
        const FString Glyph = FString(TypeName).ToUpper();
        const float GlyphWidth = SUI::MeasureText(Glyph, EUIFont::Section);
        Canvas.Text({(Size.X - GlyphWidth) * 0.5f, Padding + (PictureHeight - SUI::GetLineHeight(EUIFont::Section)) * 0.5f}, Glyph, SUI::GetStyle().GetToneColor(Tone));
    }

    // The name, then the kind
    const float NameTop = PictureMax.Y + SUI::Scaled(3.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        Canvas.TextInBox({Padding, NameTop}, {Size.X - Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, FPath::GetFileName(Entry.SourcePath), Colors.Text);
    }
    {
        const SUIFontScope Section(EUIFont::Section);
        Canvas.Text({Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, TypeName, SUI::GetStyle().GetToneColor(Tone));
    }
    if (Canvas.WasRightClicked())
    {
        if (Selected != Entry.Id)
        {
            bRenaming = false;
            bConfirmingDelete = false;
            Note.Clear();
        }
        Selected = Entry.Id;
        bOpenAssetMenu = true;
    }
    if (Canvas.WasClicked() && Selected != Entry.Id)
    {
        Selected = Entry.Id;
        bRenaming = false;
        bConfirmingDelete = false;
        Note.Clear();
    }
    SUI::Tooltip(Entry.Type == EAssetType::Texture ? FString::Format("{}\nDouble-click to place it as a sprite", Entry.SourcePath)
                                                   : (Entry.Type == EAssetType::Scene ? FString::Format("{}\nDouble-click to open it", Entry.SourcePath)
                                                                                      : (Entry.Type == EAssetType::Prefab ? FString::Format("{}\nDouble-click to place an instance", Entry.SourcePath)
                                                                                                                                          : (Entry.Type == EAssetType::Sound ? FString::Format("{}\nDouble-click to hear it", Entry.SourcePath) : Entry.SourcePath))));
    return Canvas.WasDoubleClicked();
}

void SContentBrowserPanel::RefreshReferences()
{
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    if (ReferencesOf == Selected && ReferencesAt == Changes)
    {
        return;
    }
    ReferencesOf = Selected;
    ReferencesAt = Changes;
    const FAssetCommandContext Context = Editor.GetAssetContext();
    References = FAssetCommands::FindReferences(Selected, Context);
    Dependencies = FAssetCommands::FindDependencies(Selected, Context);
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssets().GetRegistry().Find(Selected);
    Info = Entry != nullptr ? Describe(*Entry) : FString();
}

void SContentBrowserPanel::RunOnSelected(FStringView Id, FCommandArguments Arguments)
{
    Arguments.Set("asset", Selected.ToString());
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    bNoteFailed = Result.IsError();
    Note = Result.IsError() ? Result.GetError().Message : Result->Message;
    ReferencesAt = UINT64_MAX;
}

void SContentBrowserPanel::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", {Width, Height}, true);
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
    const FAssetEntry* const Found = Registry.Find(Selected);
    if (Found == nullptr)
    {
        SUI::TextWrapped("Select an asset to see its identity and references.", EUITone::Faint);
        SUI::EndRegion();
        return;
    }
    const FAssetEntry Entry = *Found;
    RefreshReferences();

    // The kind, the name (which Rename turns into a field), and a line about it
    const FStringView TypeName = Entry.Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Entry.Type);
    SUI::Tag(FString(TypeName).ToUpper(), GetTone(Entry.Type));
    SUI::SameLine();
    if (bRenaming)
    {
        SUI::SetNextWidth(SUI::GetAvailableSize().X);
        if (SUI::TextField("Name", Draft, "New name"))
        {
            Note.Clear();
        }
    }
    else
    {
        SUI::Heading(FPath::GetBaseFileName(Entry.SourcePath));
    }
    SUI::TextInFont(FString::Format("{} \xC2\xB7 {}", TypeName, Info), EUIFont::Small, EUITone::Faint);

    // Where it is, its id, and the file that keeps the id
    SUI::Space(4.0f);
    if (SUI::BeginProperties("Identity"))
    {
        SUI::Property("Path");
        SUI::TextInFont(FAssetCommands::GetContentPath(Entry, Registry), EUIFont::MonoSmall, EUITone::Normal);
        SUI::Property("GUID");
        SUI::TextInFont(Entry.Id.ToString().Left(13), EUIFont::MonoSmall, EUITone::Normal);
        SUI::Tooltip(Entry.Id.ToString());
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Copy, "Copy the id"))
        {
            SUI::CopyToClipboard(Entry.Id.ToString());
            SUI::Notify(EUINotify::Success, "Copied the id.");
        }
        SUI::Property("Identity in");
        SUI::TextInFont(FPath::GetFileName(FString::Format("{}.meta", Entry.SourcePath)), EUIFont::MonoSmall, EUITone::Muted);
        SUI::Tooltip("The id lives in this file, which moves with the asset, so renames and moves keep every reference");
        SUI::EndProperties();
    }
    if (!Note.IsEmpty())
    {
        SUI::TextWrapped(Note, bNoteFailed ? EUITone::Error : EUITone::Ok);
    }

    // Rename, Duplicate, Move… and Delete; the open scene and a playing game keep their files
    SUI::Space(4.0f);
    {
        const SUIDisabledScope Disabled(Editor.IsPlaying());
        if (bRenaming)
        {
            if (SUI::Button("Rename", EUIButton::Primary))
            {
                RunOnSelected("asset.rename", FCommandArguments().Set("name", Draft));
                bRenaming = bNoteFailed;
            }
            SUI::SameLine();
            if (SUI::Button("Cancel", EUIButton::Ghost))
            {
                bRenaming = false;
            }
        }
        else
        {
            if (SUI::Button("Rename", EUIButton::Secondary))
            {
                bRenaming = true;
                bConfirmingDelete = false;
                Draft = FPath::GetBaseFileName(Entry.SourcePath);
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Duplicate", EUIButton::Secondary))
            {
                RunOnSelected("asset.duplicate", {});
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Move\xE2\x80\xA6", EUIButton::Secondary))
            {
                MoveTarget = GetFolderOf(Entry);
                SUI::OpenPopupMenu("Content.Move");
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Delete", EUIButton::Danger))
            {
                bConfirmingDelete = true;
            }
        }
    }
    if (SUI::BeginPopupMenu("Content.Move"))
    {
        SUI::SectionLabel("Move to");
        for (const FFolder& Target : GatherFolders(Registry.GetEntries()))
        {
            const FString Label = Target.Path.IsEmpty() ? FString("Content") : FString::Format("Content/{}", Target.Path);
            if (SUI::MenuItem(Label, "", Target.Path == GetFolderOf(Entry)) && Target.Path != GetFolderOf(Entry))
            {
                RunOnSelected("asset.move", FCommandArguments().Set("folder", Target.Path));
            }
        }
        SUI::Separator();
        SUI::TextInFont("Or a new folder in Content", EUIFont::Small, EUITone::Faint);
        SUI::SetNextWidth(SUI::Scaled(180.0f));
        (void)SUI::TextField("NewFolder", MoveTarget, "Sprites/Ships");
        SUI::SameLine();
        if (SUI::Button("Move", EUIButton::Primary))
        {
            RunOnSelected("asset.move", FCommandArguments().Set("folder", MoveTarget));
            SUI::ClosePopup();
        }
        SUI::EndPopupMenu();
    }
    if (bConfirmingDelete)
    {
        DrawDeleteConfirm(Entry);
    }

    // What points at it, and what it points at
    SUI::Space(6.0f);
    SUI::SectionLabel(FString::Format("Referenced by \xC2\xB7 {}", References.Num()));
    if (References.IsEmpty())
    {
        SUI::Text("Nothing uses this asset yet.", EUITone::Faint);
    }
    for (const FAssetReference& Reference : References)
    {
        SUI::Icon(EUIIcon::Reference, EUITone::Faint);
        SUI::SameLine(5.0f);
        SUI::Text(Reference.Where, EUITone::Normal);
        SUI::SameLine();
        SUI::AlignRight(SUI::MeasureText(Reference.Field, EUIFont::MonoSmall));
        SUI::TextInFont(Reference.Field, EUIFont::MonoSmall, EUITone::Faint);
    }
    SUI::Space(4.0f);
    SUI::SectionLabel("Depends on");
    if (Dependencies.IsEmpty())
    {
        SUI::Text("none", EUITone::Faint);
    }
    for (const FAssetId Dependency : Dependencies)
    {
        const FAssetEntry* const Used = Registry.Find(Dependency);
        if (Used != nullptr && SUI::SelectableRow(FString::Format("Dependency.{}", Dependency.ToString()), false))
        {
            Selected = Dependency;
        }
        if (Used != nullptr)
        {
            SUI::TextInFont(FAssetCommands::GetContentPath(*Used, Registry), EUIFont::MonoSmall, EUITone::Muted);
        }
    }
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawDeleteConfirm(const FAssetEntry& Entry)
{
    // A framed box: what will break, then Delete anyway or Cancel
    SUI::Space(4.0f);
    SUI::BeginFramedGroup();
    if (References.IsEmpty())
    {
        SUI::Text(FString::Format("Delete {}?", FPath::GetFileName(Entry.SourcePath)), EUITone::Normal);
        SUI::TextWrapped("Nothing uses it. Its files go to the project's Saved/Deleted folder.", EUITone::Muted);
    }
    else
    {
        SUI::Text(FString::Format("{} {} will break", References.Num(), References.Num() == 1 ? "reference" : "references"), EUITone::Error);
        SUI::TextWrapped("They keep pointing at this id and show up in Problems until you fix them. The files go to the project's Saved/Deleted folder, from where they can be put back.", EUITone::Muted);
        for (const FAssetReference& Reference : References)
        {
            SUI::TextInFont(FString::Format("\xE2\x80\xA2 {} ({})", Reference.Where, Reference.Field), EUIFont::Small, EUITone::Normal);
        }
    }
    if (SUI::Button(References.IsEmpty() ? FStringView("Delete") : FStringView("Delete Anyway"), EUIButton::Danger))
    {
        RunOnSelected("asset.delete", FCommandArguments().Set("force", "true"));
        bConfirmingDelete = false;
    }
    SUI::SameLine();
    if (SUI::Button("Cancel", EUIButton::Ghost))
    {
        bConfirmingDelete = false;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::EndFramedGroup(Colors.Raised, References.IsEmpty() ? Colors.Line : Colors.DangerLine);
}

void SContentBrowserPanel::PlaceSprite(const FAssetEntry& Entry, FVector2 Size)
{
    // The play world changes at once
    const FString Name = FPath::GetBaseFileName(Entry.SourcePath);
    if (Editor.IsPlaying())
    {
        const FEntity Sprite = Editor.AddEntity(Editor.GetViewCenter());
        Sprite.Get<FNameComponent>().Name = Name;
        Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
        return;
    }

    // The edit world changes through four commands in one transaction, which undo together
    const FScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", FPath::GetFileName(Entry.SourcePath)), EChangeSource::Editor);
    const FVector Location = Editor.GetViewCenter();
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", FCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
    if (!Created.IsSet())
    {
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Created->Entity);
    (void)Editor.RunCommand("component.add", FCommandArguments().Set("entity", Reference).Set("component", "Sprite"));
    (void)Editor.RunCommand("property.set", FCommandArguments().Set("entity", Reference).Set("path", "Sprite.Texture").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
    (void)Editor.RunCommand("property.set", FCommandArguments().Set("entity", Reference).Set("path", "Sprite.Size").Set("value", FString::Format("[{}, {}]", Size.X, Size.Y)));
}

TSharedPtr<MSound> SContentBrowserPanel::FindSound(const FAssetEntry& Entry)
{
    if (const TSharedPtr<MSound>* const Found = Sounds.Find(Entry.Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<MSound>> Loaded = Editor.GetApplication().GetAssets().LoadSound(Entry.Id);
    const TSharedPtr<MSound> Sound = Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MSound>();
    Sounds.Add(Entry.Id, Sound);
    return Sound;
}

void SContentBrowserPanel::PlaySound(const FAssetEntry& Entry)
{
    MAudio& Audio = Editor.GetApplication().GetAudio();
    Audio.Stop(Hearing);
    const TSharedPtr<MSound> Sound = FindSound(Entry);
    if (!Sound.IsValid())
    {
        SUI::Notify(EUINotify::Warning, FString::Format("{} cannot be read.", FPath::GetFileName(Entry.SourcePath)));
        return;
    }
    Hearing = Audio.Play(Sound);
}

void SContentBrowserPanel::DrawAssetMenu(const FAssetEntry& Entry)
{
    // What the menu is about, then opening, editing, creating, finding, and the delete last
    const FStringView TypeName = Entry.Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Entry.Type);
    SEditorMenus::Header(FString::Format("{} \xC2\xB7 {}", FPath::GetFileName(Entry.SourcePath), TypeName));
    if (Entry.Type == EAssetType::Scene)
    {
        if (SUI::MenuItem("Open Scene", "", false, !Editor.IsPlaying()))
        {
            Editor.GetSceneDialogs().Open(FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssets().GetRegistry())));
        }

        // A scene goes into another as an instance; not into itself
        const bool bOpen = FPath::Normalize(Entry.SourcePath) == FPath::Normalize(Editor.GetScene().GetSceneFile());
        if (SUI::MenuItem("Place in Scene", "", false, !Editor.IsPlaying() && !bOpen))
        {
            (void)Editor.RunCommand("prefab.place", FCommandArguments().Set("prefab", Entry.Id.ToString()));
        }
        SUI::Tooltip(bOpen ? "This scene is open: a scene cannot hold itself." : "Places this scene as an instance: its entities under a new root, without its World Settings. command: prefab.place");
    }
    else if (Entry.Type == EAssetType::Sound)
    {
        if (SUI::MenuItem("Play Sound"))
        {
            PlaySound(Entry);
        }
        SUI::Tooltip("Plays the sound once, to hear it");
    }
    else if (Entry.Type == EAssetType::Prefab)
    {
        if (SUI::MenuItem("Place in Scene", "", false, !Editor.IsPlaying()))
        {
            (void)Editor.RunCommand("prefab.place", FCommandArguments().Set("prefab", Entry.Id.ToString()));
        }
        SUI::Tooltip("command: prefab.place");
    }
    else if (SUI::MenuItem("Open in Default App"))
    {
        if (const TResult<void> Opened = FPlatformShell::OpenFile(Entry.SourcePath); Opened.IsError())
        {
            SUI::Notify(EUINotify::Warning, Opened.GetError().Message);
        }
    }
    if (SUI::MenuItem("Show in Folder"))
    {
        const FString Directory = FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(FPath::GetDirectory(Entry.SourcePath)) : FPath::GetDirectory(Entry.SourcePath);
        if (const TResult<void> Opened = FPlatformShell::OpenFile(Directory); Opened.IsError())
        {
            SUI::Notify(EUINotify::Warning, Opened.GetError().Message);
        }
    }
    const bool bCanEdit = !Editor.IsPlaying();
    if (SUI::MenuItem("Rename", "", false, bCanEdit))
    {
        bRenaming = true;
        bConfirmingDelete = false;
        Draft = FPath::GetBaseFileName(Entry.SourcePath);
    }
    SUI::Tooltip("command: asset.rename");
    if (SUI::MenuItem("Duplicate", "", false, bCanEdit))
    {
        RunOnSelected("asset.duplicate", {});
    }
    SUI::Tooltip("command: asset.duplicate");

    SUI::Separator();
    SEditorMenus::Unavailable("Reimport", "Assets load fresh from their files when the editor starts; reimport with import settings is not built yet");
    SEditorMenus::Unavailable("Reimport with New File\xE2\x80\xA6", "Reimport with import settings is not built yet");
    if (SUI::BeginMenu("Create"))
    {
        SEditorMenus::Unavailable("Sprite Sheet from This", "Sprite sheets are not built yet");
        SEditorMenus::Unavailable("Tileset from This", "Tilemaps are not built yet");
        SEditorMenus::Unavailable("Material Using This", "Materials are not built yet");
        SUI::EndMenu();
    }

    SUI::Separator();
    if (SUI::MenuItem("Show References"))
    {
        ReferencesAt = UINT64_MAX;
    }
    SUI::Tooltip("The details beside the tiles list what points at the asset");
    if (SUI::MenuItem("Copy GUID"))
    {
        SUI::CopyToClipboard(Entry.Id.ToString());
        SUI::Notify(EUINotify::Success, "Copied the id.");
    }

    SUI::Separator();
    if (SUI::ToneMenuItem("Delete", "", EUITone::Error, bCanEdit))
    {
        bConfirmingDelete = true;
        bRenaming = false;
    }
    SUI::Tooltip("command: asset.delete; asks first when references would break");
}
