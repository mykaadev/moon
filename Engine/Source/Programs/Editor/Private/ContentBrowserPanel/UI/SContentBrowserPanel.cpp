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

/** The narrowest the folders may be, in pixels before scaling */
static constexpr float MinFoldersWidth = 90.0f;

/** The narrowest the details may be, in pixels before scaling */
static constexpr float MinDetailsWidth = 160.0f;

/** The room the tiles keep between the folders and the details, in pixels before scaling */
static constexpr float MinTilesWidth = 120.0f;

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

SContentBrowserPanel::~SContentBrowserPanel()
{
    FContentBrowser::Stop(Editor);
}

void SContentBrowserPanel::BrowseTo(FAssetId Id)
{
    FContentBrowser::BrowseTo(Data, Editor, Id);
}

void SContentBrowserPanel::Draw()
{
    SMenuList::Notify(FContentBrowser::Update(Data, Editor));
    RunKeys();
    DrawToolBar();

    // Three columns: the folders, the tiles and the selected asset's details, with a bar between each that a drag moves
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

    // Held, so that Del here never deletes the entity selected in the scene
    for (const FContentKeyView& Key : FContentBrowser::GetKeys(Editor))
    {
        SUI::HoldShortcut(Key.Keys);
        if (SUI::IsShortcutPressed(Key.Keys))
        {
            SMenuList::Notify(FContentBrowser::RunKey(Data, Editor, Key.Action));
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

    // A click on a folder of the breadcrumb goes there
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
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nTile Size.", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Content.More");
    }
    if (SUI::BeginPopupMenu("Content.More"))
    {
        DrawMenu(FContentBrowser::BuildMoreMenu(Data));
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
    // A striped tree: a line down each level, then the folder's icon and name; its count is in the tooltip
    static constexpr float LevelStep = 14.0f;
    SUI::BeginRegion("Folders", {Width, Height}, true);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Folder")};
    if (SUI::BeginTable("Folders", Columns, 0.0f, false))
    {
        for (const FContentFolderView& Folder : FContentBrowser::GetFolders(Data, Editor))
        {
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(FString::Format("Folder.{}", Folder.Path), Folder.bSelected))
            {
                FContentBrowser::ShowFolder(Data, Folder.Path);
            }
            SUI::Tooltip(FString::FormatCount(Folder.Count, "asset", "assets"));
            if (FContentBrowser::TakeRevealFolder(Data, Folder))
            {
                SUI::RevealLast();
            }
            SUI::IndentGuides(Folder.Depth, LevelStep);
            SUI::Indent(static_cast<float>(Folder.Depth) * LevelStep);
            SUI::Icon(Folder.bSelected ? EUIIcon::FolderOpen : EUIIcon::Folder, Folder.bSelected ? SUI::GetStyle().Colors.FolderCurrent : SUI::GetStyle().Colors.Folder);
            SUI::SameLine(5.0f);
            SUI::Text(Folder.Name, Folder.bSelected ? EUITone::Normal : EUITone::Muted);
            SUI::Unindent(static_cast<float>(Folder.Depth) * LevelStep);
        }
        SUI::EndTable();
    }
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawTiles(float Width, float Height)
{
    SUI::BeginRegion("Tiles", {Width, Height});

    // Tiles at least as wide as their size asks fill the width
    const float Gap = SUI::Scaled(6.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(
        1, static_cast<int32>((Available + Gap) / (SUI::Scaled(FContentBrowser::GetTileMinWidth(Data)) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    const TArray<FContentTileView> Tiles = FContentBrowser::GetTiles(Data, Editor);

    // Enter opens the selected asset while the panel has the keyboard, as a double click does
    if (Data.Selected.IsValid() && SUI::IsPanelFocused() && SUI::IsShortcutPressed("Enter"))
    {
        SMenuList::Notify(FContentBrowser::Open(Editor, Data.Selected));
    }
    for (int32 Index = 0; Index < Tiles.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(6.0f);
        }
        if (DrawTile(Tiles[Index], TileWidth))
        {
            SMenuList::Notify(FContentBrowser::Open(Editor, Tiles[Index].Id));
        }
        if (FContentBrowser::TakeReveal(Data, Tiles[Index]))
        {
            SUI::RevealLast();
        }
    }
    if (Tiles.IsEmpty())
    {
        SUI::TextWrapped(FContentBrowser::GetNoTilesText(Editor), EUITone::Faint);
    }

    // The right-clicked asset's menu, opened in the same region as its tile
    if (bOpenAssetMenu)
    {
        SUI::OpenPopupMenu("Content.Asset");
        bOpenAssetMenu = false;
    }
    if (SUI::BeginPopupMenu("Content.Asset"))
    {
        DrawMenu(FContentBrowser::BuildAssetMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    SUI::EndRegion();
}

bool SContentBrowserPanel::DrawTile(const FContentTileView& Tile, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Padding = SUI::Scaled(4.0f);
    const float PictureHeight = SUI::Scaled(FContentBrowser::GetPictureHeight(Data));
    const float LineHeight = SUI::GetLineHeight(EUIFont::Small);
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(3.0f) + LineHeight * 3.0f;
    const SUICanvas Canvas(FString::Format("Asset.{}", Tile.Id.ToString()), {Width, Height});

    // Dragging the tile carries the asset to the view or to an asset field, its picture under the mouse
    const bool bDragging = Canvas.BeginDragSource(FEditorMenus::AssetDrag.GetText(), Tile.Id.ToString());
    if (bDragging)
    {
        {
            const float Side = SUI::Scaled(56.0f);
            const SUICanvas Preview("DragPicture", {Side, Side});
            SAssetThumbnail::Draw(Preview, Tile.Thumbnail, {0.0f, 0.0f}, {Side, Side}, SUI::Scaled(4.0f));
        }
        SUI::TextInFont(Tile.Name, EUIFont::Small, EUITone::Muted);
        SUI::EndDragSource();
    }
    const FVector2 Size = Canvas.GetSize();
    if (Tile.bSelected || Canvas.IsHovered())
    {
        Canvas.FillRect(FVector2::Zero(), Size, Tile.bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(4.0f));
    }
    if (Tile.bSelected)
    {
        Canvas.StrokeRect(FVector2::Zero(), Size, Colors.Accent, SUI::Scaled(2.0f), SUI::Scaled(4.0f));
    }

    // The picture of what the asset is
    const float PictureBottom = Padding + PictureHeight;
    SAssetThumbnail::Draw(Canvas, Tile.Thumbnail, {Padding, Padding}, {Size.X - Padding, PictureBottom}, SUI::Scaled(3.0f));

    // The name in up to two lines, then the type in its color
    const float NameTop = PictureBottom + SUI::Scaled(3.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        const float NameHeight =
            Canvas.TextLines({Padding, NameTop}, Size.X - Padding * 2.0f, 2, Tile.Name, Colors.Text);
        Canvas.TextInBox({Padding, NameTop + NameHeight}, {Size.X - Padding, NameTop + NameHeight + LineHeight},
            Tile.TypeName, Tile.Thumbnail.Color);
    }
    if (Canvas.WasRightClicked())
    {
        FContentBrowser::Select(Data, Tile.Id);
        bOpenAssetMenu = true;
    }
    if (Canvas.WasClicked())
    {
        FContentBrowser::Select(Data, Tile.Id);
    }
    if (!bDragging)
    {
        SUI::Tooltip(Tile.Tooltip);
    }
    return Canvas.WasDoubleClicked();
}

void SContentBrowserPanel::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", {Width, Height}, true);
    const FContentDetailsView Details = FContentBrowser::GetDetails(Data, Editor);
    if (!Details.bHasAsset)
    {
        SUI::EndRegion();
        return;
    }
    DrawDetailsHeader(Details);
    DrawIdentity(Details);
    DrawAssetButtons(Details);
    if (Details.bConfirmingDelete)
    {
        DrawDeleteConfirm(Details);
    }
    DrawReferences(Details);
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawDetailsHeader(const FContentDetailsView& Details)
{
    // The type, the name (which Rename turns into a field), and a line about it
    SUI::Tag(Details.TypeTag, Details.Tone);
    SUI::SameLine();
    if (Details.bRenaming)
    {
        SUI::SetNextWidth(SUI::GetAvailableSize().X);
        FString Draft = Details.Draft;
        if (SUI::TextField("Name", Draft, "New name"))
        {
            FContentBrowser::SetDraft(Data, Draft);
        }
    }
    else
    {
        SUI::Heading(Details.Name);
    }
    {
        // A mesh's numbers wrap in a narrow panel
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
}

void SContentBrowserPanel::DrawIdentity(const FContentDetailsView& Details)
{
    SUI::Space(4.0f);
    if (SUI::BeginProperties("Place"))
    {
        // Wrapped, so a long path keeps its name in view
        SUI::Property("Path");
        {
            const SUIFontScope Mono(EUIFont::MonoSmall);
            SUI::TextWrapped(Details.Path, EUITone::Normal);
        }
        SUI::EndProperties();
    }
    if (!Details.Note.IsEmpty())
    {
        SUI::TextWrapped(Details.Note, Details.bNoteFailed ? EUITone::Error : EUITone::Ok);
    }
}

void SContentBrowserPanel::DrawAssetButtons(const FContentDetailsView& Details)
{
    // A playing game keeps its files, and a module always: its asset can only be duplicated, into the project
    SUI::Space(4.0f);
    if (!Details.KeptText.IsEmpty())
    {
        {
            const SUIDisabledScope Disabled(!Details.bCanEdit);
            if (SUI::Button("Duplicate", EUIButton::Secondary))
            {
                FContentBrowser::Duplicate(Data, Editor);
            }
        }
        SUI::TextWrapped(Details.KeptText, EUITone::Faint);
        return;
    }
    {
        const SUIDisabledScope Disabled(!Details.bCanEdit);
        if (Details.bRenaming)
        {
            if (SUI::Button("Rename", EUIButton::Primary))
            {
                FContentBrowser::ConfirmRename(Data, Editor);
            }
            SUI::SameLine();
            if (SUI::Button("Cancel", EUIButton::Ghost))
            {
                FContentBrowser::CancelRename(Data);
            }
        }
        else
        {
            if (SUI::Button("Rename", EUIButton::Secondary))
            {
                FContentBrowser::StartRename(Data, Editor);
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Duplicate", EUIButton::Secondary))
            {
                FContentBrowser::Duplicate(Data, Editor);
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Move\xE2\x80\xA6", EUIButton::Secondary))
            {
                FContentBrowser::StartMove(Data, Editor);
                SUI::OpenPopupMenu("Content.Move");
            }
            SUI::SameLine(4.0f);
            if (SUI::Button("Delete", EUIButton::Danger))
            {
                FContentBrowser::AskDelete(Data);
            }
        }
    }
    if (SUI::BeginPopupMenu("Content.Move"))
    {
        DrawMoveMenu();
        SUI::EndPopupMenu();
    }
}

void SContentBrowserPanel::DrawReferences(const FContentDetailsView& Details)
{
    SUI::Space(6.0f);
    SUI::SectionLabel(Details.ReferencesTitle);
    if (Details.References.IsEmpty())
    {
        SUI::Text("Nothing uses this asset yet.", EUITone::Faint);
    }
    for (const FContentReferenceView& Reference : Details.References)
    {
        SUI::Icon(EUIIcon::Link, EUITone::Faint);
        SUI::SameLine(5.0f);
        SUI::Text(Reference.Where, EUITone::Normal);
        SUI::SameLine();
        SUI::AlignRight(SUI::MeasureText(Reference.Field, EUIFont::MonoSmall));
        SUI::TextInFont(Reference.Field, EUIFont::MonoSmall, EUITone::Faint);
    }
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
            FContentBrowser::SelectDependency(Data, Dependency.Id);
        }
        SUI::Tooltip(Dependency.Path);
        SUI::TextInFont(Dependency.Name, EUIFont::Small, EUITone::Muted);
    }
}

void SContentBrowserPanel::DrawMoveMenu()
{
    SUI::SectionLabel("Move to");
    for (const FContentMoveChoiceView& Choice : FContentBrowser::GetMoveChoices(Data, Editor))
    {
        if (SUI::MenuItem(Choice.Path, "", Choice.bCurrent))
        {
            FContentBrowser::MoveTo(Data, Editor, Choice.Path);
        }
    }
    SUI::Separator();
    SUI::TextInFont("Or a new folder in Content", EUIFont::Small, EUITone::Faint);
    SUI::SetNextWidth(SUI::Scaled(180.0f));
    FString Target = FContentBrowser::GetMoveTarget(Data);
    if (SUI::TextField("NewFolder", Target, "Content/Sprites/Ships"))
    {
        FContentBrowser::SetMoveTarget(Data, Target);
    }
    SUI::SameLine();
    if (SUI::Button("Move", EUIButton::Primary))
    {
        FContentBrowser::MoveTo(Data, Editor, FContentBrowser::GetMoveTarget(Data));
        SUI::ClosePopup();
    }
}

void SContentBrowserPanel::DrawDeleteConfirm(const FContentDetailsView& Details)
{
    // A framed box: what will break, then Delete or Cancel
    SUI::Space(4.0f);
    SUI::BeginFramedGroup();
    SUI::Text(Details.DeleteTitle, Details.bDeleteBreaks ? EUITone::Error : EUITone::Normal);
    SUI::TextWrapped(Details.DeleteText, EUITone::Muted);
    if (Details.bDeleteBreaks)
    {
        for (const FContentReferenceView& Reference : Details.References)
        {
            SUI::TextInFont(FString::Format("\xE2\x80\xA2 {} ({})", Reference.Where, Reference.Field), EUIFont::Small, EUITone::Normal);
        }
    }
    if (SUI::Button(Details.DeleteButton, EUIButton::Danger))
    {
        FContentBrowser::ConfirmDelete(Data, Editor);
    }
    SUI::SameLine();
    if (SUI::Button("Cancel", EUIButton::Ghost))
    {
        FContentBrowser::CancelDelete(Data);
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::EndFramedGroup(Colors.Raised, Details.bDeleteBreaks ? Colors.DangerLine : Colors.Line);
}
