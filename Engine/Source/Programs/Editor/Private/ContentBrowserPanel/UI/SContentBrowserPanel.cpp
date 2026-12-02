#include "UI/Library/FUIStyles.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"

#include "Application/MApplication.h"
#include "Common/UI/SMenuList.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "MEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/MUIContext.h"

SContentBrowserPanel::SContentBrowserPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SContentBrowserPanel::~SContentBrowserPanel() = default;

void SContentBrowserPanel::Start()
{
    FContentBrowser::Start(Data, Editor);
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(FContentBrowser::PanelId),
        .Title = "Content Browser",
        .Group = "Assets",
        .Icon = EUIIcon::Folder,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SContentBrowserPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(FContentBrowser::PanelId);
    FContentBrowser::Stop(Data, Editor);
}

void SContentBrowserPanel::BrowseTo(FAssetId Id)
{
    FContentBrowser::BrowseTo(Data, Editor, Id);
}

void SContentBrowserPanel::Notify(const FMenus::FRunResult& Result)
{
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
}

void SContentBrowserPanel::Draw()
{
    Notify(FContentBrowser::Update(Data, Editor));
    DrawToolBar();

    // Three columns: the folders, the tiles and the selected asset's details, with a bar between each that a drag moves
    const FVector2 Room = SUI::GetAvailableSize();
    const float Spacing = SUI::GetItemSpacing().X;
    float Folders = FContentBrowser::GetFoldersWidth(Data, Room.X);
    float Details = FContentBrowser::GetDetailsWidth(Data, Room.X);
    DrawFolders(Folders, Room.Y);
    SUI::SameLine(0.0f);
    const bool bFoldersDone = SUI::Splitter("Folders", Folders, FContentBrowser::GetMinFolders(), Room.X - Details - FContentBrowser::GetMinTiles() - Spacing * 2.0f, Room.Y);
    FContentBrowser::SetFoldersWidth(Data, Editor, Folders, bFoldersDone);
    SUI::SameLine(0.0f);
    DrawTiles(Room.X - Folders - Details - Spacing * 2.0f, Room.Y);
    SUI::SameLine(0.0f);
    const bool bDetailsDone = SUI::Splitter("Details", Details, FContentBrowser::GetMinDetails(), Room.X - Folders - FContentBrowser::GetMinTiles() - Spacing * 2.0f, Room.Y, true);
    FContentBrowser::SetDetailsWidth(Data, Editor, Details, bDetailsDone);
    SUI::SameLine(0.0f);
    DrawDetails(Details, Room.Y);
}

void SContentBrowserPanel::DrawToolBar()
{
    // The breadcrumb: Content, then each folder down to the shown one; a click goes there
    const TArray<FContentCrumbView> Crumbs = FContentBrowser::GetCrumbs(Data);
    for (int32 Index = 0; Index < Crumbs.Num(); ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine(2.0f);
            SUI::Text("/", EUITone::Faint);
            SUI::SameLine(2.0f);
        }
        if (SUI::Button(FString::Format("{}##Crumb.{}", Crumbs[Index].Label, Crumbs[Index].Path), Crumbs[Index].bCurrent ? EUIButton::Outline : EUIButton::Ghost))
        {
            FContentBrowser::GoToFolder(Data, Crumbs[Index].Path);
        }
    }

    // The search, the view options, then Import…
    SUI::SameLine(12.0f);
    const float ImportWidth = SUI::GetButtonWidth("Import\xE2\x80\xA6", EUIIcon::Plus);
    SUI::SetNextWidth(FMath::Max(SUI::GetAvailableSize().X - ImportWidth - SUI::GetFieldHeight() - SUI::GetItemSpacing().X * 2.0f, SUI::Scaled(80.0f)));
    FString Search = FContentBrowser::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search assets"))
    {
        FContentBrowser::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Settings, "View options: folder rows, tile size and filters", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Content.View");
    }
    if (SUI::BeginPopupMenu("Content.View"))
    {
        DrawMenu(FContentBrowser::BuildViewMenu(Data));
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

    // The filter row: a chip for each chosen kind, in its color, filled while it filters
    if (FContentBrowser::IsFilterRowShown(Data))
    {
        const TArray<FContentTypeChipView> Chips = FContentBrowser::GetTypeChips(Data, Editor);
        for (int32 Index = 0; Index < Chips.Num(); ++Index)
        {
            if (Index > 0)
            {
                SUI::SameLine(4.0f);
            }
            if (SUI::ToggleChip(Chips[Index].Label, Chips[Index].Label, Chips[Index].Color, Chips[Index].bOn))
            {
                FContentBrowser::ChooseType(Data, Chips[Index]);
            }
        }
        if (!Data.TypeFilters.IsEmpty())
        {
            SUI::SameLine(8.0f);
            if (SUI::Button("Clear##Filters", EUIButton::Ghost))
            {
                FContentBrowser::ClearFilters(Data);
            }
        }
    }
    SUI::Tooltip(FContentBrowser::GetImportTooltip(Data));
}

void SContentBrowserPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const FMenuChoice Choice = SMenuList::Draw(Items);
    if (Choice.IsSet())
    {
        Notify(FContentBrowser::RunMenuItem(Data, Editor, Items[Choice.Index]));
    }
}

void SContentBrowserPanel::DrawFolders(float Width, float Height)
{
    // A striped tree: a line down each level, the folder's icon and name, and its count at the end
    static constexpr float LevelStep = 14.0f;
    const float RowHeight = FContentBrowser::GetFolderRowHeight(Data);
    SUI::BeginRegion("Folders", {Width, Height}, true);
    const FUIColumn Columns[] = {
        {.Label = "Folder", .Width = 0.0f},
        {.Label = "Assets", .Width = 28.0f},
    };
    if (SUI::BeginTable("Folders", Columns, 0.0f, false))
    {
        for (const FContentFolderView& Folder : FContentBrowser::GetFolders(Data, Editor))
        {
            SUI::TableRow(RowHeight);
            SUI::TableColumn();
            if (SUI::SelectableRow(FString::Format("Folder.{}", Folder.Path), Folder.bSelected))
            {
                FContentBrowser::ChooseFolder(Data, Folder.Path);
            }
            SUI::IndentGuides(Folder.Depth, LevelStep);
            SUI::Indent(static_cast<float>(Folder.Depth) * LevelStep);
            SUI::Icon(Folder.bSelected ? EUIIcon::FolderOpen : EUIIcon::Folder, EUITone::Warning);
            SUI::SameLine(5.0f);
            SUI::Text(Folder.Name, Folder.bSelected ? EUITone::Normal : EUITone::Muted);
            SUI::Unindent(static_cast<float>(Folder.Depth) * LevelStep);
            SUI::TableColumn();
            const FString Count = FString::Format("{}", Folder.Count);
            SUI::AlignRight(SUI::MeasureText(Count, EUIFont::MonoSmall));
            SUI::TextInFont(Count, EUIFont::MonoSmall, EUITone::Faint);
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
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(FContentBrowser::GetTileMinWidth(Data)) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    const TArray<FContentTileView> Tiles = FContentBrowser::GetTiles(Data, Editor);
    for (int32 Index = 0; Index < Tiles.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(6.0f);
        }
        if (DrawTile(Tiles[Index], TileWidth))
        {
            Notify(FContentBrowser::Open(Data, Editor, Tiles[Index].Id));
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
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(3.0f) + SUI::GetLineHeight(EUIFont::Small) + SUI::GetLineHeight(EUIFont::Section);
    const SUICanvas Canvas(FString::Format("Asset.{}", Tile.Id.ToString()), {Width, Height});
    const FVector2 Size = Canvas.GetSize();
    if (Tile.bSelected || Canvas.IsHovered())
    {
        Canvas.FillRect(FVector2::Zero(), Size, Tile.bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(4.0f));
    }
    if (Tile.bSelected)
    {
        Canvas.StrokeRect(FVector2::Zero(), Size, Colors.Accent, 1.0f, SUI::Scaled(4.0f));
    }

    // The picture: what the asset is, fitted, on its kind's tint, or its kind's icon
    const FVector2 PictureMin{Padding, Padding};
    const FVector2 PictureMax{Size.X - Padding, Padding + PictureHeight};
    const FVector2 Room = PictureMax - PictureMin;
    Canvas.FillRect(PictureMin, PictureMax, Tile.PictureId != 0 && Tile.Parts.IsEmpty() ? Colors.Picture : Tile.Background, SUI::Scaled(3.0f));
    if (!Tile.Parts.IsEmpty())
    {
        // A prefab's sprites, in a square in the middle
        const float Side = FMath::Min(Room.X, Room.Y) - SUI::Scaled(4.0f);
        const FVector2 Square = PictureMin + (Room - FVector2{Side, Side}) * 0.5f;
        for (const FContentPicturePart& Part : Tile.Parts)
        {
            Canvas.ImagePart(Part.PictureId, Square + Part.Min * Side, Square + Part.Max * Side, Part.UvMin, Part.UvMax, Part.Tint);
        }
    }
    else if (Tile.PictureId != 0)
    {
        const float Scale = FMath::Min(Room.X / FMath::Max(Tile.PictureSize.X, 1.0f), Room.Y / FMath::Max(Tile.PictureSize.Y, 1.0f));
        const FVector2 Fitted = Tile.PictureSize * Scale;
        const FVector2 Min = PictureMin + (Room - Fitted) * 0.5f;
        Canvas.ImagePart(Tile.PictureId, Min, Min + Fitted, Tile.PictureUvMin, Tile.PictureUvMax);
    }
    else if (!Tile.Waveform.IsEmpty())
    {
        // A sound's waveform: a bar for each part, as loud as its loudest sample, around the middle
        const float Inset = SUI::Scaled(6.0f);
        const float Step = (Room.X - Inset * 2.0f) / static_cast<float>(Tile.Waveform.Num());
        const float Middle = PictureMin.Y + Room.Y * 0.5f;
        for (int32 Index = 0; Index < Tile.Waveform.Num(); ++Index)
        {
            const float Half = FMath::Max(Tile.Waveform[Index] * (Room.Y * 0.5f - SUI::Scaled(4.0f)), 0.5f);
            const float X = PictureMin.X + Inset + Step * (static_cast<float>(Index) + 0.5f);
            Canvas.Line({X, Middle - Half}, {X, Middle + Half}, Tile.Color, FMath::Max(1.0f, Step * 0.6f));
        }
    }
    else
    {
        Canvas.Icon(Tile.Icon, PictureMin + Room * 0.5f, FMath::Min(Room.Y * 0.55f, SUI::Scaled(34.0f)), Tile.Color);
    }

    // The name, then the kind
    const float NameTop = PictureMax.Y + SUI::Scaled(3.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        Canvas.TextInBox({Padding, NameTop}, {Size.X - Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, Tile.Name, Colors.Text);
    }
    {
        const SUIFontScope Section(EUIFont::Section);
        Canvas.Text({Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, Tile.TypeName, Tile.Color);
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
    SUI::Tooltip(Tile.Tooltip);
    return Canvas.WasDoubleClicked();
}

void SContentBrowserPanel::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", {Width, Height}, true);
    const FContentDetailsView Details = FContentBrowser::GetDetails(Data, Editor);
    if (!Details.bHasAsset)
    {
        SUI::TextWrapped("Select an asset to see its identity and references.", EUITone::Faint);
        SUI::EndRegion();
        return;
    }

    // The kind, the name (which Rename turns into a field), and a line about it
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
    SUI::TextInFont(Details.Line, EUIFont::Small, EUITone::Faint);

    // Where it is, its id, and the file that keeps the id
    SUI::Space(4.0f);
    if (SUI::BeginProperties("Identity"))
    {
        SUI::Property("Path");
        SUI::TextInFont(Details.Path, EUIFont::MonoSmall, EUITone::Normal);
        SUI::Property("GUID");
        SUI::TextInFont(Details.ShortId, EUIFont::MonoSmall, EUITone::Normal);
        SUI::Tooltip(Details.FullId);
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Copy, "Copy the id"))
        {
            Notify(FContentBrowser::CopyId(Data));
        }
        SUI::Property("Identity in");
        SUI::TextInFont(Details.MetaFile, EUIFont::MonoSmall, EUITone::Muted);
        SUI::Tooltip("The id lives in this file, which moves with the asset, so renames and moves keep every reference");
        SUI::EndProperties();
    }
    if (!Details.Note.IsEmpty())
    {
        SUI::TextWrapped(Details.Note, Details.bNoteFailed ? EUITone::Error : EUITone::Ok);
    }

    // Rename, Duplicate, Move… and Delete; the open scene and a playing game keep their files
    SUI::Space(4.0f);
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
    if (Details.bConfirmingDelete)
    {
        DrawDeleteConfirm(Details);
    }

    // What points at it, and what it points at
    SUI::Space(6.0f);
    SUI::SectionLabel(Details.ReferencesTitle);
    if (Details.References.IsEmpty())
    {
        SUI::Text("Nothing uses this asset yet.", EUITone::Faint);
    }
    for (const FContentReferenceView& Reference : Details.References)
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
        SUI::TextInFont(Dependency.Path, EUIFont::MonoSmall, EUITone::Muted);
    }
    SUI::EndRegion();
}

void SContentBrowserPanel::DrawMoveMenu()
{
    SUI::SectionLabel("Move to");
    for (const FContentMoveChoiceView& Choice : FContentBrowser::GetMoveChoices(Data, Editor))
    {
        if (SUI::MenuItem(Choice.Label, "", Choice.bCurrent))
        {
            FContentBrowser::MoveTo(Data, Editor, Choice.Path);
        }
    }
    SUI::Separator();
    SUI::TextInFont("Or a new folder in Content", EUIFont::Small, EUITone::Faint);
    SUI::SetNextWidth(SUI::Scaled(180.0f));
    FString Target = FContentBrowser::GetMoveTarget(Data);
    if (SUI::TextField("NewFolder", Target, "Sprites/Ships"))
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
