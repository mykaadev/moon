#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "UI/Library/FUIStyles.h"

#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Panels/FEditorPanels.h"
#include "Thumbnails/UI/SAssetThumbnail.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUILongList.h"

/** The narrowest the folders may be, in pixels before scaling */
static constexpr float MinFoldersWidth = 90.0f;

/** The narrowest the details may be, in pixels before scaling */
static constexpr float MinDetailsWidth = 160.0f;

/** The type of drag that carries a folder's path, from its tile to another folder */
static constexpr FStringView FolderDrag = "Content.Folder";

/** The room the tiles keep between the folders and the details, in pixels before scaling */
static constexpr float MinTilesWidth = 120.0f;

/** The space around the content of a tile, in pixels before scaling */
static constexpr float TilePadding = 4.0f;

/** The space between a tile's picture and its name, in pixels before scaling */
static constexpr float TileNameGap = 3.0f;

SContentBrowserPanel::SContentBrowserPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FContentBrowser::Start(Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::ContentBrowser, "Content Browser");
    Panel.Group = FUIPanelGroups::Assets;
    Panel.bMainSection = true;
    Panel.MenuOrder = 10;
    Panel.ToggleCommand = "content.toggle";
    Panel.Icon = EUIIcon::Folder;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void SContentBrowserPanel::Update()
{
    SMenuList::Notify(FContentBrowser::TakeFiles(Data, Editor));
}

void SContentBrowserPanel::BrowseTo(FAssetId Id)
{
    FContentBrowser::BrowseTo(Data, Editor, Id);
}

void SContentBrowserPanel::Draw()
{
    FContentBrowser::Update(Data, Editor, SUI::IsPanelPressed());
    RunKeys();
    DrawToolBar();

    // Three columns: folders, tiles and the selected asset's details, with draggable bars
    const FVector2 Room = SUI::GetAvailableSize();
    const float Spacing = SUI::GetItemSpacing().X;
    const float Scale = SUI::Scaled(1.0f);
    const float MinFolders = MinFoldersWidth * Scale;
    const float MinDetails = MinDetailsWidth * Scale;
    const float MinTiles = MinTilesWidth * Scale;
    float Folders = FMath::Clamp(FContentBrowser::GetFoldersWidth(Data) * Scale, MinFolders, FMath::Max(MinFolders, Room.X * 0.45f));
    const float DetailsMax = FMath::Max(MinDetails, Room.X - Folders - MinTiles - Spacing * 2.0f);
    float Details = FMath::Clamp(FContentBrowser::GetDetailsWidth(Data) * Scale, MinDetails, DetailsMax);
    DrawFolders(Folders, Room.Y);
    SUI::SameLine(0.0f);
    const bool bFoldersDone = SUI::Splitter("Folders", Folders, MinFolders, Room.X - Details - MinTiles - Spacing * 2.0f, Room.Y);
    FContentBrowser::SetFoldersWidth(Data, Editor, Folders / Scale, bFoldersDone);
    SUI::SameLine(0.0f);
    DrawTiles(Room.X - Folders - Details - Spacing * 2.0f, Room.Y);
    SUI::SameLine(0.0f);
    const bool bDetailsDone = SUI::Splitter("Details", Details, MinDetails, Room.X - Folders - MinTiles - Spacing * 2.0f, Room.Y, true);
    FContentBrowser::SetDetailsWidth(Data, Editor, Details / Scale, bDetailsDone);
    SUI::SameLine(0.0f);
    DrawDetails(Details, Room.Y);
}

void SContentBrowserPanel::RunKeys()
{
    if (!SUI::IsPanelFocused())
    {
        return;
    }

    // Held, so that Del or Ctrl Z here never changes the scene
    for (const FContentKeyView& Key : FContentBrowser::GetKeys(Editor))
    {
        SUI::HoldShortcut(Key.Keys);
        if (SUI::IsShortcutPressed(Key.Keys))
        {
            SMenuList::Notify(FContentBrowser::Run(Data, Editor, Key.Action));
        }
    }
}

void SContentBrowserPanel::DrawToolBar()
{
    DrawCrumbs();
    DrawSearchAndImport();
}

void SContentBrowserPanel::DrawCrumbs()
{
    // Back and Forward, by click or Alt Left and Alt Right while the panel has the keyboard
    const bool bFocused = SUI::IsPanelFocused();
    {
        const SUIDisabledScope Disabled(!FContentBrowser::CanGoBack(Data));
        if (SUI::Button("\xE2\x97\x80##Back", EUIButton::Ghost) || (bFocused && SUI::IsShortcutPressed("Alt Left")))
        {
            FContentBrowser::GoBack(Data);
        }
        SUI::Tooltip("Back (Alt Left)");
    }
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!FContentBrowser::CanGoForward(Data));
        if (SUI::Button("\xE2\x96\xB6##Forward", EUIButton::Ghost) || (bFocused && SUI::IsShortcutPressed("Alt Right")))
        {
            FContentBrowser::GoForward(Data);
        }
        SUI::Tooltip("Forward (Alt Right)");
    }
    SUI::SameLine(6.0f);

    // A click on a folder of the breadcrumb goes there, and what is dropped on it moves there
    const TArray<FContentCrumbView> Crumbs = FContentBrowser::GetCrumbs(Data);
    for (int32 Index = 0; Index < Crumbs.Num(); ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine(2.0f);
            SUI::Text("/", EUITone::Faint);
            SUI::SameLine(2.0f);
        }
        if (SUI::Button(FString::Format("{}##Crumb.{}", Crumbs[Index].Label, Crumbs[Index].Path),
                Crumbs[Index].bCurrent ? EUIButton::Outline : EUIButton::Ghost))
        {
            FContentBrowser::ShowFolder(Data, Crumbs[Index].Path);
        }
        SUI::Tooltip(FString::Format("{}\nShows this folder. Drop assets or folders on it to move them here.", Crumbs[Index].Label));
        TakeDrop(SUI::GetDrop(FEditorMenus::AssetDrag.GetText()), SUI::GetDrop(FolderDrag), Crumbs[Index].Path);
    }
}

void SContentBrowserPanel::DrawSearchAndImport()
{
    // The search fills the row before the filter, Import… and ⋯
    SUI::SameLine(12.0f);
    const float ImportWidth = SUI::GetButtonWidth("Import\xE2\x80\xA6", EUIIcon::Plus);
    const float Spacing = SUI::GetItemSpacing().X;
    SUI::SetNextWidth(FMath::Max(
        SUI::GetAvailableSize().X - ImportWidth - SUI::GetFieldHeight() * 2.0f - Spacing * 3.0f, SUI::Scaled(80.0f)));
    FString Search = FContentBrowser::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search assets"))
    {
        FContentBrowser::SetSearch(Data, Search);
    }
    SUI::SameLine();
    const int32 Filters = Data.TypeFilters.Num();
    const FString FilterTip = Filters > 0 ? FString::Format("Filter\n{} on.", Filters) : FString("Filter");
    if (SUI::IconButton(EUIIcon::Funnel, FilterTip, Filters > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Content.Filter");
    }
    if (SUI::BeginPopupMenu("Content.Filter"))
    {
        DrawMenu(FContentBrowser::BuildFilterMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(!FContentBrowser::CanImport(Data, Editor));
        if (SUI::Button("Import\xE2\x80\xA6", EUIButton::Secondary, EUIIcon::Plus))
        {
            FContentBrowser::Import(Data, Editor);
        }
    }
    SUI::Tooltip(FContentBrowser::GetImportTooltip(Data));
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nNew Folder, New, Tile Size.", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Content.More");
    }
    if (SUI::BeginPopupMenu("Content.More"))
    {
        DrawMenu(FContentBrowser::BuildMoreMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
}

void SContentBrowserPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FContentBrowser::RunMenuItem(Data, Editor, Item);
    };
    SMenuList::DrawAndRun(Items, Run);
}

void SContentBrowserPanel::DrawFolders(float Width, float Height)
{
    // A striped tree: a line down each level, then the folder's icon and name
    static constexpr float LevelStep = 14.0f;
    TOptional<FString> Shown;
    bool bOpenMenu = false;
    SUI::BeginRegion("Folders", FVector2(Width, Height), true);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Folder")};
    if (SUI::BeginTable("Folders", Columns, 0.0f, false))
    {
        for (const FContentFolderView& Folder : FContentBrowser::GetFolders(Data))
        {
            const bool bShown = Folder.Path == Data.Folder;
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(FString::Format("Folder.{}", Folder.Path), bShown))
            {
                Shown = Folder.Path;
            }
            TakeDrop(SUI::GetDrop(FEditorMenus::AssetDrag.GetText()), SUI::GetDrop(FolderDrag), Folder.Path);
            if (SUI::WasRightClicked())
            {
                FContentBrowser::SelectFolder(Data, Folder.Path);
                bOpenMenu = true;
            }
            SUI::Tooltip(FString::FormatCount(Folder.Count, "asset", "assets"));
            if (FContentBrowser::TakeRevealFolder(Data, Folder))
            {
                SUI::RevealLast();
            }
            SUI::IndentGuides(Folder.Depth, LevelStep);
            SUI::Indent(static_cast<float>(Folder.Depth) * LevelStep);
            SUI::Icon(bShown ? EUIIcon::FolderOpen : EUIIcon::Folder, bShown ? SUI::GetStyle().Colors.FolderCurrent : SUI::GetStyle().Colors.Folder);
            SUI::SameLine(5.0f);
            SUI::Text(Folder.Name, bShown ? EUITone::Normal : EUITone::Muted);
            SUI::Unindent(static_cast<float>(Folder.Depth) * LevelStep);
        }
        SUI::EndTable();
    }
    DrawPopupMenu("Content.TreeFolder", bOpenMenu, false);
    SUI::EndRegion();
    RunDrop();
    if (Shown.IsSet())
    {
        FContentBrowser::ShowFolder(Data, Shown.GetValue());
    }
}

void SContentBrowserPanel::TakeDrop(const FUIDrop& Asset, const FUIDrop& Folder, FStringView Into)
{
    // Kept until the folders are drawn, since the move finds them again
    if (Asset.bDropped || Folder.bDropped)
    {
        Dropped = Asset.bDropped ? Asset.Payload : Folder.Payload;
        DroppedInto = FString(Into);
        bDroppedFolder = !Asset.bDropped;
    }
}

void SContentBrowserPanel::RunDrop()
{
    if (DroppedInto.IsEmpty())
    {
        return;
    }
    SMenuList::Notify(bDroppedFolder ? FContentBrowser::DropFolder(Data, Editor, Dropped, DroppedInto)
                                     : FContentBrowser::DropAsset(Data, Editor, Dropped, DroppedInto));
    DroppedInto.Clear();
}

void SContentBrowserPanel::DrawPopupMenu(FStringView Id, bool bOpen, bool bGround)
{
    if (bOpen)
    {
        SUI::OpenPopupMenu(Id);
    }
    if (SUI::BeginPopupMenu(Id))
    {
        DrawMenu(FContentBrowser::BuildAssetMenu(Data, Editor, bGround));
        SUI::EndPopupMenu();
    }
}

void SContentBrowserPanel::DrawTiles(float Width, float Height)
{
    SUI::BeginRegion("Tiles", FVector2(Width, Height));

    // Tiles at least as wide as their size asks fill the width
    const float Gap = SUI::Scaled(6.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(
        1, static_cast<int32>((Available + Gap) / (SUI::Scaled(FContentBrowser::GetTileMinWidth(Data)) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);

    // Enter opens the selected tile while the panel has the keyboard, like a double click
    const bool bEnter = !Data.bRenaming && SUI::IsPanelFocused() && SUI::IsShortcutPressed("Enter");
    const FContentTileView* Opened = nullptr;
    const TArray<FContentTileView>& Tiles = FContentBrowser::GetTiles(Data);
    bool bOpenMenu = false;

    // Only the rows in view are drawn, and those with a selected tile to open, to name or to scroll to
    const bool bNeedsSelected = bEnter || Data.bRenaming || Data.bRevealSelected;
    const float TileHeight = GetTileHeight();
    for (int32 First = 0; First < Tiles.Num(); First += Columns)
    {
        const int32 End = FMath::Min(First + Columns, Tiles.Num());
        bool bNeeded = false;
        for (int32 Index = First; bNeedsSelected && Index < End; ++Index)
        {
            bNeeded |= FContentBrowser::IsSelected(Data, Tiles[Index]);
        }
        if (!bNeeded && SUILongList::SkipRow(TileHeight))
        {
            continue;
        }
        for (int32 Index = First; Index < End; ++Index)
        {
            if (Index > First)
            {
                SUI::SameLine(6.0f);
            }
            const bool bDoubleClicked = DrawTile(Tiles[Index], TileWidth, bOpenMenu);
            if (bDoubleClicked || (bEnter && FContentBrowser::IsSelected(Data, Tiles[Index])))
            {
                Opened = &Tiles[Index];
            }
            if (FContentBrowser::TakeReveal(Data, Tiles[Index]))
            {
                SUI::RevealLast();
            }
        }
    }
    if (Tiles.IsEmpty())
    {
        SUI::TextWrapped(FContentBrowser::GetNoTilesText(Data, Editor), EUITone::Faint);
    }

    // The menus open in the same region as the tiles
    DrawPopupMenu("Content.Asset", bOpenMenu, false);
    DrawPopupMenu("Content.Ground", !bOpenMenu && SUI::WasBackgroundRightClicked(), true);
    SUI::EndRegion();
    RunDrop();
    if (Opened != nullptr)
    {
        SMenuList::Notify(FContentBrowser::Open(Data, Editor, FContentTileView(*Opened)));
    }
}

float SContentBrowserPanel::GetTileHeight() const
{
    // The picture, the name in up to two lines and the type
    return SUI::Scaled(TilePadding) + SUI::Scaled(FContentBrowser::GetPictureHeight(Data)) + SUI::Scaled(TilePadding)
        + SUI::Scaled(TileNameGap) + SUI::GetLineHeight(EUIFont::Small) * 3.0f;
}

bool SContentBrowserPanel::DrawTile(const FContentTileView& Tile, float Width, bool& bOutOpenMenu)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bFolder = !Tile.Folder.IsEmpty();
    const bool bRenaming = FContentBrowser::IsRenaming(Data, Tile);
    const float Padding = SUI::Scaled(TilePadding);
    const float PictureHeight = SUI::Scaled(FContentBrowser::GetPictureHeight(Data));
    const float PictureBottom = Padding + PictureHeight;
    const float LineHeight = SUI::GetLineHeight(EUIFont::Small);
    const float Height = bRenaming ? PictureBottom : GetTileHeight();
    SUI::BeginGroup();
    bool bDoubleClicked = false;
    {
        const SUICanvas Canvas(FString::Format("Asset.{}", bFolder ? Tile.Folder : Tile.Id.ToString()), FVector2(Width, Height));
        const FVector2 Size = Canvas.GetSize();
        const bool bSelected = FContentBrowser::IsSelected(Data, Tile);
        bool bDragging = false;
        if (Canvas.IsVisible())
        {
            const FAssetThumbnailView Picture = bFolder ? FAssetThumbnailView() : FContentBrowser::GetPicture(Editor, Tile);
            bDragging = DragTile(Canvas, Tile, Picture);
            if (bSelected || Canvas.IsHovered())
            {
                Canvas.FillRect(FVector2::Zero(), Size, bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(4.0f));
            }
            if (bFolder)
            {
                Canvas.Icon(EUIIcon::Folder, FVector2(Size.X * 0.5f, Padding + PictureHeight * 0.5f), PictureHeight * 0.8f, Colors.Folder);
            }
            else
            {
                SAssetThumbnail::Draw(Canvas, Picture, FVector2(Padding, Padding),
                    FVector2(Size.X - Padding, PictureBottom), SUI::Scaled(3.0f));
            }

            // The name in up to two lines, then the type in its color, or where it is
            if (!bRenaming)
            {
                const float NameTop = PictureBottom + SUI::Scaled(TileNameGap);
                const SUIFontScope Small(EUIFont::Small);
                const float NameHeight = Canvas.TextLines(FVector2(Padding, NameTop), Size.X - Padding * 2.0f, 2, Tile.Name, Colors.Text);
                Canvas.TextInBox(FVector2(Padding, NameTop + NameHeight), FVector2(Size.X - Padding, NameTop + NameHeight + LineHeight),
                    Tile.Detail, Tile.bShowsPlace ? Colors.TextFaint : Picture.Color);
            }
            if (FContentBrowser::IsCut(Data, Tile))
            {
                Canvas.FillRect(FVector2::Zero(), Size, Colors.Panel.WithAlpha(140));
            }
        }
        const FUIDrop Asset = bFolder ? Canvas.GetDrop(FEditorMenus::AssetDrag.GetText()) : FUIDrop();
        const FUIDrop Folder = bFolder ? Canvas.GetDrop(FolderDrag) : FUIDrop();
        TakeDrop(Asset, Folder, Tile.Folder);
        if (bSelected || Asset.bOver || Folder.bOver)
        {
            Canvas.StrokeRect(FVector2::Zero(), Size, Colors.Accent, SUI::Scaled(2.0f), SUI::Scaled(4.0f));
        }

        // A press selects, and of several selected tiles its release, as a drag takes them all
        if (Canvas.WasRightClicked())
        {
            FContentBrowser::RightClick(Data, Tile);
            bOutOpenMenu = true;
        }
        if (Canvas.WasClicked())
        {
            FContentBrowser::Press(Data, Tile, SUI::IsCtrlDown(), SUI::IsShiftDown());
        }
        else if (!Canvas.IsDragging(EUIMouseButton::Left))
        {
            FContentBrowser::Release(Data, Tile);
        }
        if (Canvas.IsHovered() && !bDragging)
        {
            SUI::Tooltip(FContentBrowser::GetTooltip(Editor, Tile));
        }
        bDoubleClicked = Canvas.WasDoubleClicked();
    }
    if (bRenaming)
    {
        DrawRenameField(Width);
    }
    SUI::EndGroup();
    return bDoubleClicked;
}

bool SContentBrowserPanel::DragTile(const SUICanvas& Canvas, const FContentTileView& Tile, const FAssetThumbnailView& Picture)
{
    // An asset goes to the view, an asset field or a folder; a folder goes to a folder
    const bool bFolder = !Tile.Folder.IsEmpty();
    if (!Canvas.BeginDragSource(bFolder ? FolderDrag : FEditorMenus::AssetDrag.GetText(), bFolder ? Tile.Folder : Tile.Id.ToString()))
    {
        return false;
    }
    FContentBrowser::BeginDrag(Data);
    if (!bFolder)
    {
        const float Side = SUI::Scaled(56.0f);
        const SUICanvas Preview("DragPicture", FVector2(Side, Side));
        SAssetThumbnail::Draw(Preview, Picture, FVector2(0.0f, 0.0f), FVector2(Side, Side), SUI::Scaled(4.0f));
    }
    const int32 Count = FContentBrowser::IsSelected(Data, Tile) ? Data.SelectedAssets.Num() : 1;
    SUI::TextInFont(Count > 1 ? FString::Format("{} assets", Count) : Tile.Name, EUIFont::Small, EUITone::Muted);
    SUI::EndDragSource();
    return true;
}

void SContentBrowserPanel::DrawRenameField(float Width)
{
    const SUIFontScope Small(EUIFont::Small);
    SUI::SetNextWidth(Width);
    FString Name = FContentBrowser::GetNameToChange(Data, Editor);
    FUIValueField Options;
    Options.bFocus = FContentBrowser::TakeRenameFocus(Data);
    Options.Check = [this](FStringView Typed)
    {
        return FContentBrowser::CheckName(Data, Editor, Typed);
    };
    if (SUI::ValueField("Rename", Name, Options) != EUIFieldEvent::None)
    {
        SMenuList::Notify(FContentBrowser::EndRename(Data, Editor, Name));
    }
}

void SContentBrowserPanel::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", FVector2(Width, Height), true);
    const FContentDetailsView Details = FContentBrowser::GetDetails(Data, Editor);
    if (Details.bHasSelection)
    {
        DrawDetailsHeader(Details);
        DrawAssetButtons(Details);
        if (Details.bConfirmingDelete)
        {
            DrawDeleteConfirm(Details);
        }
        DrawReferences(Details);
    }
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawDetailsHeader(const FContentDetailsView& Details)
{
    // The type, the name and a line about it; a mesh's numbers wrap in a narrow panel
    SUI::Tag(Details.TypeTag, Details.Tone);
    if (!Details.Name.IsEmpty())
    {
        SUI::SameLine();
        SUI::Heading(Details.Name);
    }
    {
        const SUIFontScope Small(EUIFont::Small);
        SUI::TextWrapped(Details.Line, EUITone::Faint);
        if (!Details.MoreLine.IsEmpty())
        {
            SUI::TextWrapped(Details.MoreLine, EUITone::Faint);
            if (!Details.MoreTooltip.IsEmpty())
            {
                SUI::Tooltip(Details.MoreTooltip);
            }
        }
    }

    // Wrapped, so a long path keeps its name in view
    SUI::Space(4.0f);
    if (!Details.Path.IsEmpty() && SUI::BeginProperties("Place"))
    {
        SUI::Property("Path");
        {
            const SUIFontScope Mono(EUIFont::MonoSmall);
            SUI::TextWrapped(Details.Path, EUITone::Normal);
        }
        SUI::EndProperties();
    }
}

void SContentBrowserPanel::DrawAssetButtons(const FContentDetailsView& Details)
{
    // A playing game keeps its files, and a module always; its asset can only be duplicated
    SUI::Space(4.0f);
    const bool bKept = !Details.KeptText.IsEmpty();
    TOptional<EContentAction> Action;
    const auto Button = [&Action](FStringView Label, FStringView Tip, EContentAction Does, EUIButton Type = EUIButton::Secondary)
    {
        if (SUI::Button(Label, Type))
        {
            Action = Does;
        }
        SUI::Tooltip(Tip);
        SUI::SameLine(4.0f);
    };
    if (!Details.bCanRename)
    {
        Button("Edit Together", "Edit Together\nShows the properties they share; a change goes to all of them.", EContentAction::EditTogether);
        SUI::Space(0.0f);
    }
    {
        const SUIDisabledScope Disabled(!Details.bCanEdit);
        if (Details.bCanRename && !bKept)
        {
            Button("Rename", "Rename\nGives it a new name; every reference keeps working.", EContentAction::Rename);
        }
        if (!Details.TypeTag.Equals("FOLDER"))
        {
            Button("Duplicate", "Duplicate\nMakes a copy beside it, named _2.", EContentAction::Duplicate);
        }
        if (!bKept)
        {
            if (SUI::Button("Move\xE2\x80\xA6", EUIButton::Secondary))
            {
                FContentBrowser::SetMoveTarget(Data, Data.Folder);
                SUI::OpenPopupMenu("Content.Move");
            }
            SUI::Tooltip("Move\nPicks a folder to move it to; every reference keeps working.");
            SUI::SameLine(4.0f);
            Button("Delete", "Delete\nMoves it to Saved/Deleted, and asks first when references would break.", EContentAction::Delete, EUIButton::Danger);
        }
    }
    SUI::Space(0.0f);
    if (bKept)
    {
        SUI::TextWrapped(Details.KeptText, EUITone::Faint);
    }
    if (SUI::BeginPopupMenu("Content.Move"))
    {
        DrawMoveMenu();
        SUI::EndPopupMenu();
    }
    if (Action.IsSet())
    {
        SMenuList::Notify(FContentBrowser::Run(Data, Editor, Action.GetValue()));
    }
}

void SContentBrowserPanel::DrawReferences(const FContentDetailsView& Details)
{
    // A click on a row shows that asset
    FAssetId Shown;
    SUI::Space(6.0f);
    SUI::SectionLabel(Details.ReferencesTitle);
    if (Details.References.IsEmpty())
    {
        SUI::Text("Nothing uses this yet.", EUITone::Faint);
    }
    for (int32 Index = 0; Index < Details.References.Num(); ++Index)
    {
        const FContentReferenceView& Reference = Details.References[Index];

        // A row to click is as tall as a field, another as its text. The last one can end the panel's content, so it is always drawn
        const float Height = Reference.Holder.IsValid() ? SUI::GetFieldHeight() : SUI::GetLineHeight(EUIFont::Text);
        if (Index + 1 < Details.References.Num() && SUILongList::SkipRow(Height))
        {
            continue;
        }
        if (Reference.Holder.IsValid())
        {
            if (SUI::SelectableRow(FString::Format("Reference.{}", Index), false))
            {
                Shown = Reference.Holder;
            }
            SUI::Tooltip(Reference.Reason.IsEmpty() ? FString::Format("Show {}", Reference.Where) : Reference.Reason);
        }
        const bool bUnread = !Reference.Reason.IsEmpty();
        SUI::Icon(bUnread ? EUIIcon::TriangleAlert : EUIIcon::Link, bUnread ? EUITone::Warning : EUITone::Faint);
        SUI::SameLine(5.0f);
        SUI::Text(Reference.Where, EUITone::Normal);
        SUI::SameLine();
        SUI::AlignRight(SUI::MeasureText(Reference.Field, EUIFont::MonoSmall));
        SUI::TextInFont(Reference.Field, EUIFont::MonoSmall, bUnread ? EUITone::Warning : EUITone::Faint);
    }
    if (Details.bOneAsset)
    {
        SUI::Space(4.0f);
        SUI::SectionLabel("Depends on");
        if (Details.Dependencies.IsEmpty())
        {
            SUI::Text("none", EUITone::Faint);
        }
        for (const FContentDependencyView& Dependency : Details.Dependencies)
        {
            if (SUI::SelectableRow(FString::Format("Dependency.{}", Dependency.Id.ToString()), false))
            {
                Shown = Dependency.Id;
            }
            SUI::Tooltip(Dependency.Path);
            SUI::TextInFont(Dependency.Name, EUIFont::Small, EUITone::Muted);
        }
    }
    if (Shown.IsValid())
    {
        FContentBrowser::BrowseTo(Data, Editor, Shown);
    }
}

void SContentBrowserPanel::DrawMoveMenu()
{
    TOptional<FString> Target;
    SUI::SectionLabel("Move to");
    for (const FContentMoveChoiceView& Choice : FContentBrowser::GetMoveChoices(Data, Editor))
    {
        if (SUI::MenuItem(Choice.Path, "", Choice.bCurrent))
        {
            Target = Choice.Path;
        }
    }
    SUI::Separator();
    SUI::TextInFont("Or a new folder in Content", EUIFont::Small, EUITone::Faint);
    SUI::SetNextWidth(SUI::Scaled(180.0f));
    FString Typed = FContentBrowser::GetMoveTarget(Data);
    if (SUI::TextField("NewFolder", Typed, "Content/Sprites/Ships"))
    {
        FContentBrowser::SetMoveTarget(Data, Typed);
    }
    const bool bEntered = SUI::WasEntered();
    SUI::SameLine();
    const bool bMove = SUI::Button("Move", EUIButton::Primary);
    SUI::Tooltip("Move (Enter)\nMoves it to the folder you typed, and makes the folder if it is new.");
    if (bMove || bEntered)
    {
        Target = Typed;
        SUI::ClosePopup();
    }
    if (Target.IsSet())
    {
        SMenuList::Notify(FContentBrowser::MoveTo(Data, Editor, Target.GetValue()));
    }
}

void SContentBrowserPanel::DrawDeleteConfirm(const FContentDetailsView& Details)
{
    // A framed box: what will break, then Delete or Cancel
    SUI::Space(4.0f);
    SUI::BeginFramedGroup();
    SUI::Text(Details.DeleteTitle, EUITone::Error);
    SUI::TextWrapped(Details.DeleteText, EUITone::Muted);
    for (const FContentReferenceView& Reference : Details.References)
    {
        SUI::TextInFont(FString::Format("\xE2\x80\xA2 {} ({})", Reference.Where, Reference.Field), EUIFont::Small, EUITone::Normal);
    }
    const bool bConfirmed = SUI::Button("Delete Anyway", EUIButton::Danger);
    SUI::Tooltip("Delete Anyway\nDeletes it even though the references above will break.");
    SUI::SameLine();
    if (SUI::Button("Cancel", EUIButton::Ghost))
    {
        FContentBrowser::CancelDelete(Data);
    }
    SUI::Tooltip("Cancel\nKeeps it and closes this question.");
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::EndFramedGroup(Colors.Raised, Colors.DangerLine);
    if (bConfirmed)
    {
        SMenuList::Notify(FContentBrowser::ConfirmDelete(Data, Editor));
    }
}
