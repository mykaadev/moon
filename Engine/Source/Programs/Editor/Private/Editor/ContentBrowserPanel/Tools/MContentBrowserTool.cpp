#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"
#include "UI/Libraries/LUIStylesLibrary.h"

#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "EditorFramework/Thumbnails/Widgets/WAssetThumbnailWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUILongListWidget.h"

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

MContentBrowserTool::MContentBrowserTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LContentBrowserLibrary::Start(Data, Editor);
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

void MContentBrowserTool::Update()
{
    WMenuListWidget::Notify(LContentBrowserLibrary::TakeFiles(Data, Editor));
}

void MContentBrowserTool::BrowseTo(FAssetId Id)
{
    LContentBrowserLibrary::BrowseTo(Data, Editor, Id);
}

void MContentBrowserTool::Draw()
{
    LContentBrowserLibrary::Update(Data, Editor, LUILibrary::IsPanelPressed());
    RunKeys();
    DrawToolBar();

    // Three columns: folders, tiles and the selected asset's details, with draggable bars
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Spacing = LUILibrary::GetItemSpacing().X;
    const float Scale = LUILibrary::Scaled(1.0f);
    const float MinFolders = MinFoldersWidth * Scale;
    const float MinDetails = MinDetailsWidth * Scale;
    const float MinTiles = MinTilesWidth * Scale;
    float Folders = LMathLibrary::Clamp(LContentBrowserLibrary::GetFoldersWidth(Data) * Scale, MinFolders, LMathLibrary::Max(MinFolders, Room.X * 0.45f));
    const float DetailsMax = LMathLibrary::Max(MinDetails, Room.X - Folders - MinTiles - Spacing * 2.0f);
    float Details = LMathLibrary::Clamp(LContentBrowserLibrary::GetDetailsWidth(Data) * Scale, MinDetails, DetailsMax);
    DrawFolders(Folders, Room.Y);
    LUILibrary::SameLine(0.0f);
    const bool bFoldersDone = LUILibrary::Splitter("Folders", Folders, MinFolders, Room.X - Details - MinTiles - Spacing * 2.0f, Room.Y);
    LContentBrowserLibrary::SetFoldersWidth(Data, Editor, Folders / Scale, bFoldersDone);
    LUILibrary::SameLine(0.0f);
    DrawTiles(Room.X - Folders - Details - Spacing * 2.0f, Room.Y);
    LUILibrary::SameLine(0.0f);
    const bool bDetailsDone = LUILibrary::Splitter("Details", Details, MinDetails, Room.X - Folders - MinTiles - Spacing * 2.0f, Room.Y, true);
    LContentBrowserLibrary::SetDetailsWidth(Data, Editor, Details / Scale, bDetailsDone);
    LUILibrary::SameLine(0.0f);
    DrawDetails(Details, Room.Y);
}

void MContentBrowserTool::RunKeys()
{
    if (!LUILibrary::IsPanelFocused())
    {
        return;
    }

    // Held, so that Del or Ctrl Z here never changes the scene
    for (const FContentKeyView& Key : LContentBrowserLibrary::GetKeys(Editor))
    {
        LUILibrary::HoldShortcut(Key.Keys);
        if (LUILibrary::IsShortcutPressed(Key.Keys))
        {
            WMenuListWidget::Notify(LContentBrowserLibrary::Run(Data, Editor, Key.Action));
        }
    }
}

void MContentBrowserTool::DrawToolBar()
{
    DrawCrumbs();
    DrawSearchAndImport();
}

void MContentBrowserTool::DrawCrumbs()
{
    // Back and Forward, by click or Alt Left and Alt Right while the panel has the keyboard
    const bool bFocused = LUILibrary::IsPanelFocused();
    {
        const MUIDisabledScope Disabled(!LContentBrowserLibrary::CanGoBack(Data));
        if (LUILibrary::Button("\xE2\x97\x80##Back", EUIButton::Ghost) || (bFocused && LUILibrary::IsShortcutPressed("Alt Left")))
        {
            LContentBrowserLibrary::GoBack(Data);
        }
        LUILibrary::Tooltip("Back (Alt Left)");
    }
    LUILibrary::SameLine(2.0f);
    {
        const MUIDisabledScope Disabled(!LContentBrowserLibrary::CanGoForward(Data));
        if (LUILibrary::Button("\xE2\x96\xB6##Forward", EUIButton::Ghost) || (bFocused && LUILibrary::IsShortcutPressed("Alt Right")))
        {
            LContentBrowserLibrary::GoForward(Data);
        }
        LUILibrary::Tooltip("Forward (Alt Right)");
    }
    LUILibrary::SameLine(6.0f);

    // A click on a folder of the breadcrumb goes there, and what is dropped on it moves there
    const TArray<FContentCrumbView> Crumbs = LContentBrowserLibrary::GetCrumbs(Data);
    for (int32 Index = 0; Index < Crumbs.Num(); ++Index)
    {
        if (Index > 0)
        {
            LUILibrary::SameLine(2.0f);
            LUILibrary::Text("/", EUITone::Faint);
            LUILibrary::SameLine(2.0f);
        }
        if (LUILibrary::Button(FString::Format("{}##Crumb.{}", Crumbs[Index].Label, Crumbs[Index].Path),
                Crumbs[Index].bCurrent ? EUIButton::Outline : EUIButton::Ghost))
        {
            LContentBrowserLibrary::ShowFolder(Data, Crumbs[Index].Path);
        }
        LUILibrary::Tooltip(FString::Format("{}\nShows this folder. Drop assets or folders on it to move them here.", Crumbs[Index].Label));
        TakeDrop(LUILibrary::GetDrop(FEditorMenus::AssetDrag.GetText()), LUILibrary::GetDrop(FolderDrag), Crumbs[Index].Path);
    }
}

void MContentBrowserTool::DrawSearchAndImport()
{
    // The search fills the row before the filter, Import… and ⋯
    LUILibrary::SameLine(12.0f);
    const float ImportWidth = LUILibrary::GetButtonWidth("Import\xE2\x80\xA6", EUIIcon::Plus);
    const float Spacing = LUILibrary::GetItemSpacing().X;
    LUILibrary::SetNextWidth(LMathLibrary::Max(
        LUILibrary::GetAvailableSize().X - ImportWidth - LUILibrary::GetFieldHeight() * 2.0f - Spacing * 3.0f, LUILibrary::Scaled(80.0f)));
    FString Search = LContentBrowserLibrary::GetSearch(Data);
    if (LUILibrary::SearchBox("Search", Search, "Search assets"))
    {
        LContentBrowserLibrary::SetSearch(Data, Search);
    }
    LUILibrary::SameLine();
    const int32 Filters = Data.TypeFilters.Num();
    const FString FilterTip = Filters > 0 ? FString::Format("Filter\n{} on.", Filters) : FString("Filter");
    if (LUILibrary::IconButton(EUIIcon::Funnel, FilterTip, Filters > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu("Content.Filter");
    }
    if (LUILibrary::BeginPopupMenu("Content.Filter"))
    {
        DrawMenu(LContentBrowserLibrary::BuildFilterMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(!LContentBrowserLibrary::CanImport(Data, Editor));
        if (LUILibrary::Button("Import\xE2\x80\xA6", EUIButton::Secondary, EUIIcon::Plus))
        {
            LContentBrowserLibrary::Import(Data, Editor);
        }
    }
    LUILibrary::Tooltip(LContentBrowserLibrary::GetImportTooltip(Data));
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nNew Folder, New, Tile Size.", EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu("Content.More");
    }
    if (LUILibrary::BeginPopupMenu("Content.More"))
    {
        DrawMenu(LContentBrowserLibrary::BuildMoreMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
}

void MContentBrowserTool::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return LContentBrowserLibrary::RunMenuItem(Data, Editor, Item);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void MContentBrowserTool::DrawFolders(float Width, float Height)
{
    // A striped tree: a line down each level, then the folder's icon and name
    static constexpr float LevelStep = 14.0f;
    TOptional<FString> Shown;
    bool bOpenMenu = false;
    LUILibrary::BeginRegion("Folders", FVector2(Width, Height), true);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Folder")};
    if (LUILibrary::BeginTable("Folders", Columns, 0.0f, false))
    {
        for (const FContentFolderView& Folder : LContentBrowserLibrary::GetFolders(Data))
        {
            const bool bShown = Folder.Path == Data.Folder;
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            if (LUILibrary::SelectableRow(FString::Format("Folder.{}", Folder.Path), bShown))
            {
                Shown = Folder.Path;
            }
            TakeDrop(LUILibrary::GetDrop(FEditorMenus::AssetDrag.GetText()), LUILibrary::GetDrop(FolderDrag), Folder.Path);
            if (LUILibrary::WasRightClicked())
            {
                LContentBrowserLibrary::SelectFolder(Data, Folder.Path);
                bOpenMenu = true;
            }
            LUILibrary::Tooltip(FString::FormatCount(Folder.Count, "asset", "assets"));
            if (LContentBrowserLibrary::TakeRevealFolder(Data, Folder))
            {
                LUILibrary::RevealLast();
            }
            LUILibrary::IndentGuides(Folder.Depth, LevelStep);
            LUILibrary::Indent(static_cast<float>(Folder.Depth) * LevelStep);
            LUILibrary::Icon(bShown ? EUIIcon::FolderOpen : EUIIcon::Folder, bShown ? LUILibrary::GetStyle().Colors.FolderCurrent : LUILibrary::GetStyle().Colors.Folder);
            LUILibrary::SameLine(5.0f);
            LUILibrary::Text(Folder.Name, bShown ? EUITone::Normal : EUITone::Muted);
            LUILibrary::Unindent(static_cast<float>(Folder.Depth) * LevelStep);
        }
        LUILibrary::EndTable();
    }
    DrawPopupMenu("Content.TreeFolder", bOpenMenu, false);
    LUILibrary::EndRegion();
    RunDrop();
    if (Shown.IsSet())
    {
        LContentBrowserLibrary::ShowFolder(Data, Shown.GetValue());
    }
}

void MContentBrowserTool::TakeDrop(const FUIDrop& Asset, const FUIDrop& Folder, FStringView Into)
{
    // Kept until the folders are drawn, since the move finds them again
    if (Asset.bDropped || Folder.bDropped)
    {
        Dropped = Asset.bDropped ? Asset.Payload : Folder.Payload;
        DroppedInto = FString(Into);
        bDroppedFolder = !Asset.bDropped;
    }
}

void MContentBrowserTool::RunDrop()
{
    if (DroppedInto.IsEmpty())
    {
        return;
    }
    WMenuListWidget::Notify(bDroppedFolder ? LContentBrowserLibrary::DropFolder(Data, Editor, Dropped, DroppedInto)
                                     : LContentBrowserLibrary::DropAsset(Data, Editor, Dropped, DroppedInto));
    DroppedInto.Clear();
}

void MContentBrowserTool::DrawPopupMenu(FStringView Id, bool bOpen, bool bGround)
{
    if (bOpen)
    {
        LUILibrary::OpenPopupMenu(Id);
    }
    if (LUILibrary::BeginPopupMenu(Id))
    {
        DrawMenu(LContentBrowserLibrary::BuildAssetMenu(Data, Editor, bGround));
        LUILibrary::EndPopupMenu();
    }
}

void MContentBrowserTool::DrawTiles(float Width, float Height)
{
    LUILibrary::BeginRegion("Tiles", FVector2(Width, Height));

    // Tiles at least as wide as their size asks fill the width
    const float Gap = LUILibrary::Scaled(6.0f);
    const float Available = LUILibrary::GetAvailableSize().X;
    const int32 Columns = LMathLibrary::Max(
        1, static_cast<int32>((Available + Gap) / (LUILibrary::Scaled(LContentBrowserLibrary::GetTileMinWidth(Data)) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);

    // Enter opens the selected tile while the panel has the keyboard, like a double click
    const bool bEnter = !Data.bRenaming && LUILibrary::IsPanelFocused() && LUILibrary::IsShortcutPressed("Enter");
    const FContentTileView* Opened = nullptr;
    const TArray<FContentTileView>& Tiles = LContentBrowserLibrary::GetTiles(Data);
    bool bOpenMenu = false;

    // Only the rows in view are drawn, and those with a selected tile to open, to name or to scroll to
    const bool bNeedsSelected = bEnter || Data.bRenaming || Data.bRevealSelected;
    const float TileHeight = GetTileHeight();
    for (int32 First = 0; First < Tiles.Num(); First += Columns)
    {
        const int32 End = LMathLibrary::Min(First + Columns, Tiles.Num());
        bool bNeeded = false;
        for (int32 Index = First; bNeedsSelected && Index < End; ++Index)
        {
            bNeeded |= LContentBrowserLibrary::IsSelected(Data, Tiles[Index]);
        }
        if (!bNeeded && WUILongListWidget::SkipRow(TileHeight))
        {
            continue;
        }
        for (int32 Index = First; Index < End; ++Index)
        {
            if (Index > First)
            {
                LUILibrary::SameLine(6.0f);
            }
            const bool bDoubleClicked = DrawTile(Tiles[Index], TileWidth, bOpenMenu);
            if (bDoubleClicked || (bEnter && LContentBrowserLibrary::IsSelected(Data, Tiles[Index])))
            {
                Opened = &Tiles[Index];
            }
            if (LContentBrowserLibrary::TakeReveal(Data, Tiles[Index]))
            {
                LUILibrary::RevealLast();
            }
        }
    }
    if (Tiles.IsEmpty())
    {
        LUILibrary::TextWrapped(LContentBrowserLibrary::GetNoTilesText(Data, Editor), EUITone::Faint);
    }

    // The menus open in the same region as the tiles
    DrawPopupMenu("Content.Asset", bOpenMenu, false);
    DrawPopupMenu("Content.Ground", !bOpenMenu && LUILibrary::WasBackgroundRightClicked(), true);
    LUILibrary::EndRegion();
    RunDrop();
    if (Opened != nullptr)
    {
        WMenuListWidget::Notify(LContentBrowserLibrary::Open(Data, Editor, FContentTileView(*Opened)));
    }
}

float MContentBrowserTool::GetTileHeight() const
{
    // The picture, the name in up to two lines and the type
    return LUILibrary::Scaled(TilePadding) + LUILibrary::Scaled(LContentBrowserLibrary::GetPictureHeight(Data)) + LUILibrary::Scaled(TilePadding)
        + LUILibrary::Scaled(TileNameGap) + LUILibrary::GetLineHeight(EUIFont::Small) * 3.0f;
}

bool MContentBrowserTool::DrawTile(const FContentTileView& Tile, float Width, bool& bOutOpenMenu)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const bool bFolder = !Tile.Folder.IsEmpty();
    const bool bRenaming = LContentBrowserLibrary::IsRenaming(Data, Tile);
    const float Padding = LUILibrary::Scaled(TilePadding);
    const float PictureHeight = LUILibrary::Scaled(LContentBrowserLibrary::GetPictureHeight(Data));
    const float PictureBottom = Padding + PictureHeight;
    const float LineHeight = LUILibrary::GetLineHeight(EUIFont::Small);
    const float Height = bRenaming ? PictureBottom : GetTileHeight();
    LUILibrary::BeginGroup();
    bool bDoubleClicked = false;
    {
        const WUICanvasWidget Canvas(FString::Format("Asset.{}", bFolder ? Tile.Folder : Tile.Id.ToString()), FVector2(Width, Height));
        const FVector2 Size = Canvas.GetSize();
        const bool bSelected = LContentBrowserLibrary::IsSelected(Data, Tile);
        bool bDragging = false;
        if (Canvas.IsVisible())
        {
            const FAssetThumbnailView Picture = bFolder ? FAssetThumbnailView() : LContentBrowserLibrary::GetPicture(Editor, Tile);
            bDragging = DragTile(Canvas, Tile, Picture);
            if (bSelected || Canvas.IsHovered())
            {
                Canvas.FillRect(FVector2::Zero(), Size, bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, LUILibrary::Scaled(4.0f));
            }
            if (bFolder)
            {
                Canvas.Icon(EUIIcon::Folder, FVector2(Size.X * 0.5f, Padding + PictureHeight * 0.5f), PictureHeight * 0.8f, Colors.Folder);
            }
            else
            {
                WAssetThumbnailWidget::Draw(Canvas, Picture, FVector2(Padding, Padding),
                    FVector2(Size.X - Padding, PictureBottom), LUILibrary::Scaled(3.0f));
            }

            // The name in up to two lines, then the type in its color, or where it is
            if (!bRenaming)
            {
                const float NameTop = PictureBottom + LUILibrary::Scaled(TileNameGap);
                const MUIFontScope Small(EUIFont::Small);
                const float NameHeight = Canvas.TextLines(FVector2(Padding, NameTop), Size.X - Padding * 2.0f, 2, Tile.Name, Colors.Text);
                Canvas.TextInBox(FVector2(Padding, NameTop + NameHeight), FVector2(Size.X - Padding, NameTop + NameHeight + LineHeight),
                    Tile.Detail, Tile.bShowsPlace ? Colors.TextFaint : Picture.Color);
            }
            if (LContentBrowserLibrary::IsCut(Data, Tile))
            {
                Canvas.FillRect(FVector2::Zero(), Size, Colors.Panel.WithAlpha(140));
            }
        }
        const FUIDrop Asset = bFolder ? Canvas.GetDrop(FEditorMenus::AssetDrag.GetText()) : FUIDrop();
        const FUIDrop Folder = bFolder ? Canvas.GetDrop(FolderDrag) : FUIDrop();
        TakeDrop(Asset, Folder, Tile.Folder);
        if (bSelected || Asset.bOver || Folder.bOver)
        {
            Canvas.StrokeRect(FVector2::Zero(), Size, Colors.Accent, LUILibrary::Scaled(2.0f), LUILibrary::Scaled(4.0f));
        }

        // A press selects, and of several selected tiles its release, as a drag takes them all
        if (Canvas.WasRightClicked())
        {
            LContentBrowserLibrary::RightClick(Data, Tile);
            bOutOpenMenu = true;
        }
        if (Canvas.WasClicked())
        {
            LContentBrowserLibrary::Press(Data, Tile, LUILibrary::IsCtrlDown(), LUILibrary::IsShiftDown());
        }
        else if (!Canvas.IsDragging(EUIMouseButton::Left))
        {
            LContentBrowserLibrary::Release(Data, Tile);
        }
        if (Canvas.IsHovered() && !bDragging)
        {
            LUILibrary::Tooltip(LContentBrowserLibrary::GetTooltip(Editor, Tile));
        }
        bDoubleClicked = Canvas.WasDoubleClicked();
    }
    if (bRenaming)
    {
        DrawRenameField(Width);
    }
    LUILibrary::EndGroup();
    return bDoubleClicked;
}

bool MContentBrowserTool::DragTile(const WUICanvasWidget& Canvas, const FContentTileView& Tile, const FAssetThumbnailView& Picture)
{
    // An asset goes to the view, an asset field or a folder; a folder goes to a folder
    const bool bFolder = !Tile.Folder.IsEmpty();
    if (!Canvas.BeginDragSource(bFolder ? FolderDrag : FEditorMenus::AssetDrag.GetText(), bFolder ? Tile.Folder : Tile.Id.ToString()))
    {
        return false;
    }
    LContentBrowserLibrary::BeginDrag(Data);
    if (!bFolder)
    {
        const float Side = LUILibrary::Scaled(56.0f);
        const WUICanvasWidget Preview("DragPicture", FVector2(Side, Side));
        WAssetThumbnailWidget::Draw(Preview, Picture, FVector2(0.0f, 0.0f), FVector2(Side, Side), LUILibrary::Scaled(4.0f));
    }
    const int32 Count = LContentBrowserLibrary::IsSelected(Data, Tile) ? Data.SelectedAssets.Num() : 1;
    LUILibrary::TextInFont(Count > 1 ? FString::Format("{} assets", Count) : Tile.Name, EUIFont::Small, EUITone::Muted);
    LUILibrary::EndDragSource();
    return true;
}

void MContentBrowserTool::DrawRenameField(float Width)
{
    const MUIFontScope Small(EUIFont::Small);
    LUILibrary::SetNextWidth(Width);
    FString Name = LContentBrowserLibrary::GetNameToChange(Data, Editor);
    FUIValueField Options;
    Options.bFocus = LContentBrowserLibrary::TakeRenameFocus(Data);
    Options.Check = [this](FStringView Typed)
    {
        return LContentBrowserLibrary::CheckName(Data, Editor, Typed);
    };
    if (LUILibrary::ValueField("Rename", Name, Options) != EUIFieldEvent::None)
    {
        WMenuListWidget::Notify(LContentBrowserLibrary::EndRename(Data, Editor, Name));
    }
}

void MContentBrowserTool::DrawDetails(float Width, float Height)
{
    LUILibrary::BeginRegion("Details", FVector2(Width, Height), true);
    const FContentDetailsView Details = LContentBrowserLibrary::GetDetails(Data, Editor);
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
    LUILibrary::EndRegion();
}

void MContentBrowserTool::DrawDetailsHeader(const FContentDetailsView& Details)
{
    // The type, the name and a line about it; a mesh's numbers wrap in a narrow panel
    LUILibrary::Tag(Details.TypeTag, Details.Tone);
    if (!Details.Name.IsEmpty())
    {
        LUILibrary::SameLine();
        LUILibrary::Heading(Details.Name);
    }
    {
        const MUIFontScope Small(EUIFont::Small);
        LUILibrary::TextWrapped(Details.Line, EUITone::Faint);
        if (!Details.MoreLine.IsEmpty())
        {
            LUILibrary::TextWrapped(Details.MoreLine, EUITone::Faint);
            if (!Details.MoreTooltip.IsEmpty())
            {
                LUILibrary::Tooltip(Details.MoreTooltip);
            }
        }
    }

    // Wrapped, so a long path keeps its name in view
    LUILibrary::Space(4.0f);
    if (!Details.Path.IsEmpty() && LUILibrary::BeginProperties("Place"))
    {
        LUILibrary::Property("Path");
        {
            const MUIFontScope Mono(EUIFont::MonoSmall);
            LUILibrary::TextWrapped(Details.Path, EUITone::Normal);
        }
        LUILibrary::EndProperties();
    }
}

void MContentBrowserTool::DrawAssetButtons(const FContentDetailsView& Details)
{
    // A playing game keeps its files, and a module always; its asset can only be duplicated
    LUILibrary::Space(4.0f);
    const bool bKept = !Details.KeptText.IsEmpty();
    TOptional<EContentAction> Action;
    const auto Button = [&Action](FStringView Label, FStringView Tip, EContentAction Does, EUIButton Type = EUIButton::Secondary)
    {
        if (LUILibrary::Button(Label, Type))
        {
            Action = Does;
        }
        LUILibrary::Tooltip(Tip);
        LUILibrary::SameLine(4.0f);
    };
    if (!Details.bCanRename)
    {
        Button("Edit Together", "Edit Together\nShows the properties they share; a change goes to all of them.", EContentAction::EditTogether);
        LUILibrary::Space(0.0f);
    }
    {
        const MUIDisabledScope Disabled(!Details.bCanEdit);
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
            if (LUILibrary::Button("Move\xE2\x80\xA6", EUIButton::Secondary))
            {
                LContentBrowserLibrary::SetMoveTarget(Data, Data.Folder);
                LUILibrary::OpenPopupMenu("Content.Move");
            }
            LUILibrary::Tooltip("Move\nPicks a folder to move it to; every reference keeps working.");
            LUILibrary::SameLine(4.0f);
            Button("Delete", "Delete\nMoves it to Saved/Deleted, and asks first when references would break.", EContentAction::Delete, EUIButton::Danger);
        }
    }
    LUILibrary::Space(0.0f);
    if (bKept)
    {
        LUILibrary::TextWrapped(Details.KeptText, EUITone::Faint);
    }
    if (LUILibrary::BeginPopupMenu("Content.Move"))
    {
        DrawMoveMenu();
        LUILibrary::EndPopupMenu();
    }
    if (Action.IsSet())
    {
        WMenuListWidget::Notify(LContentBrowserLibrary::Run(Data, Editor, Action.GetValue()));
    }
}

void MContentBrowserTool::DrawReferences(const FContentDetailsView& Details)
{
    // A click on a row shows that asset
    FAssetId Shown;
    LUILibrary::Space(6.0f);
    LUILibrary::SectionLabel(Details.ReferencesTitle);
    if (Details.References.IsEmpty())
    {
        LUILibrary::Text("Nothing uses this yet.", EUITone::Faint);
    }
    for (int32 Index = 0; Index < Details.References.Num(); ++Index)
    {
        const FContentReferenceView& Reference = Details.References[Index];

        // A row to click is as tall as a field, another as its text. The last one can end the panel's content, so it is always drawn
        const float Height = Reference.Holder.IsValid() ? LUILibrary::GetFieldHeight() : LUILibrary::GetLineHeight(EUIFont::Text);
        if (Index + 1 < Details.References.Num() && WUILongListWidget::SkipRow(Height))
        {
            continue;
        }
        if (Reference.Holder.IsValid())
        {
            if (LUILibrary::SelectableRow(FString::Format("Reference.{}", Index), false))
            {
                Shown = Reference.Holder;
            }
            LUILibrary::Tooltip(Reference.Reason.IsEmpty() ? FString::Format("Show {}", Reference.Where) : Reference.Reason);
        }
        const bool bUnread = !Reference.Reason.IsEmpty();
        LUILibrary::Icon(bUnread ? EUIIcon::TriangleAlert : EUIIcon::Link, bUnread ? EUITone::Warning : EUITone::Faint);
        LUILibrary::SameLine(5.0f);
        LUILibrary::Text(Reference.Where, EUITone::Normal);
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::MeasureText(Reference.Field, EUIFont::MonoSmall));
        LUILibrary::TextInFont(Reference.Field, EUIFont::MonoSmall, bUnread ? EUITone::Warning : EUITone::Faint);
    }
    if (Details.bOneAsset)
    {
        LUILibrary::Space(4.0f);
        LUILibrary::SectionLabel("Depends on");
        if (Details.Dependencies.IsEmpty())
        {
            LUILibrary::Text("none", EUITone::Faint);
        }
        for (const FContentDependencyView& Dependency : Details.Dependencies)
        {
            if (LUILibrary::SelectableRow(FString::Format("Dependency.{}", Dependency.Id.ToString()), false))
            {
                Shown = Dependency.Id;
            }
            LUILibrary::Tooltip(Dependency.Path);
            LUILibrary::TextInFont(Dependency.Name, EUIFont::Small, EUITone::Muted);
        }
    }
    if (Shown.IsValid())
    {
        LContentBrowserLibrary::BrowseTo(Data, Editor, Shown);
    }
}

void MContentBrowserTool::DrawMoveMenu()
{
    TOptional<FString> Target;
    LUILibrary::SectionLabel("Move to");
    for (const FContentMoveChoiceView& Choice : LContentBrowserLibrary::GetMoveChoices(Data, Editor))
    {
        if (LUILibrary::MenuItem(Choice.Path, "", Choice.bCurrent))
        {
            Target = Choice.Path;
        }
    }
    LUILibrary::Separator();
    LUILibrary::TextInFont("Or a new folder in Content", EUIFont::Small, EUITone::Faint);
    LUILibrary::SetNextWidth(LUILibrary::Scaled(180.0f));
    FString Typed = LContentBrowserLibrary::GetMoveTarget(Data);
    if (LUILibrary::TextField("NewFolder", Typed, "Content/Sprites/Ships"))
    {
        LContentBrowserLibrary::SetMoveTarget(Data, Typed);
    }
    const bool bEntered = LUILibrary::WasEntered();
    LUILibrary::SameLine();
    const bool bMove = LUILibrary::Button("Move", EUIButton::Primary);
    LUILibrary::Tooltip("Move (Enter)\nMoves it to the folder you typed, and makes the folder if it is new.");
    if (bMove || bEntered)
    {
        Target = Typed;
        LUILibrary::ClosePopup();
    }
    if (Target.IsSet())
    {
        WMenuListWidget::Notify(LContentBrowserLibrary::MoveTo(Data, Editor, Target.GetValue()));
    }
}

void MContentBrowserTool::DrawDeleteConfirm(const FContentDetailsView& Details)
{
    // A framed box: what will break, then Delete or Cancel
    LUILibrary::Space(4.0f);
    LUILibrary::BeginFramedGroup();
    LUILibrary::Text(Details.DeleteTitle, EUITone::Error);
    LUILibrary::TextWrapped(Details.DeleteText, EUITone::Muted);
    for (const FContentReferenceView& Reference : Details.References)
    {
        LUILibrary::TextInFont(FString::Format("\xE2\x80\xA2 {} ({})", Reference.Where, Reference.Field), EUIFont::Small, EUITone::Normal);
    }
    const bool bConfirmed = LUILibrary::Button("Delete Anyway", EUIButton::Danger);
    LUILibrary::Tooltip("Delete Anyway\nDeletes it even though the references above will break.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Cancel", EUIButton::Ghost))
    {
        LContentBrowserLibrary::CancelDelete(Data);
    }
    LUILibrary::Tooltip("Cancel\nKeeps it and closes this question.");
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LUILibrary::EndFramedGroup(Colors.Raised, Colors.DangerLine);
    if (bConfirmed)
    {
        WMenuListWidget::Notify(LContentBrowserLibrary::ConfirmDelete(Data, Editor));
    }
}
