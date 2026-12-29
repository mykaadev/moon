#include "Editor/OutlinerPanel/Widgets/WOutlinerPanelWidget.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUILongListWidget.h"

// The ids of the panels and of their menus
static constexpr FStringView FilterMenuId = "Outliner.Filter";
static constexpr FStringView MoreMenuId = "Outliner.More";
static constexpr FStringView EntityMenuId = "Outliner.Entity";
static constexpr FStringView FolderMenuId = "Outliner.Folder";
static constexpr FStringView EmptyMenuId = "Outliner.Empty";

WOutlinerPanelWidget::WOutlinerPanelWidget(MEditor& InEditor, FOutlinerData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WOutlinerPanelWidget::Draw()
{
    // The rows reach the panel's edges; the bar and the foot keep the usual margin
    LOutlinerLibrary::Refresh(Data, Editor, LUILibrary::IsPanelPressed());
    const FOutlinerList& List = Data.List;
    const float Margin = LUILibrary::GetPanelMargin();
    LUILibrary::Indent(Margin / LUILibrary::Scaled(1.0f));
    DrawBar();
    LUILibrary::Unindent(Margin / LUILibrary::Scaled(1.0f));
    DrawTable(List);
    DrawMenus();
    DrawEmptyNote(List);
    DrawFoot(List);
}

void WOutlinerPanelWidget::DrawBar()
{
    // The search, the filters, + for a new entity, and More
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - LUILibrary::GetFieldHeight() * 3.0f - LUILibrary::GetItemSpacing().X * 3.0f
        - LUILibrary::GetPanelMargin());
    FString Search = LOutlinerLibrary::GetSearch(Data);
    if (LUILibrary::SearchBox("Search", Search, "Search entities"))
    {
        LOutlinerLibrary::SetSearch(Data, Search);
    }
    LUILibrary::SameLine();
    const int32 Filters = LOutlinerLibrary::CountFilters(Data);
    const FString FilterTip = Filters > 0 ? FString::Format("Filter\n{} on.", Filters) : FString("Filter");
    if (LUILibrary::IconButton(EUIIcon::Funnel, FilterTip, Filters > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu(FilterMenuId);
    }
    if (LUILibrary::BeginPopupMenu(FilterMenuId))
    {
        DrawMenu(LOutlinerLibrary::BuildFilterMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Plus, "Create Entity", EUIButton::Secondary))
    {
        LOutlinerLibrary::AddEntity(Editor);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Ellipsis, "More\nColumns, Show Folders, Collapse All and Expand All.", EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu(MoreMenuId);
    }
    if (LUILibrary::BeginPopupMenu(MoreMenuId))
    {
        DrawMenu(LOutlinerLibrary::BuildMoreMenu(Data));
        LUILibrary::EndPopupMenu();
    }
}

void WOutlinerPanelWidget::DrawTable(const FOutlinerList& List)
{
    // Visibility and name, then the type and the id when More › Columns turns them on; no header row
    const bool bFoot = !LOutlinerLibrary::GetFootText(Data, List).IsEmpty() || List.Rows.IsEmpty();
    const float FootHeight = bFoot ? LUILibrary::GetLineHeight(EUIFont::Small) + LUILibrary::Scaled(10.0f) : 0.0f;
    TArray<FUIColumn> Columns = {FUIColumn::Fixed("", 22.0f), FUIColumn::Stretched("Name")};
    if (LOutlinerLibrary::AreTypesShown(Data))
    {
        Columns.Add(FUIColumn::Fixed("Type", 70.0f));
    }
    if (LOutlinerLibrary::AreIdsShown(Data))
    {
        Columns.Add(FUIColumn::Fixed("Id", 66.0f));
    }
    const FString TableId = FString::Format("Entities##{}{}", LOutlinerLibrary::AreTypesShown(Data), LOutlinerLibrary::AreIdsShown(Data));
    if (!LUILibrary::BeginTable(TableId, Columns, LUILibrary::GetAvailableSize().Y - FootHeight, false))
    {
        return;
    }

    // A row out of view only takes its room, unless it is scrolled to or holds the rename field
    int32 First = 0;
    int32 End = 0;
    WUILongListWidget::FindTableRows(List.Lines.Num(), IndexNone, First, End);
    End += First;
    LOutlinerLibrary::WidenLines(Data, First, End);
    WUILongListWidget::LeaveTableRows(First);
    for (int32 Index = First; Index < End; ++Index)
    {
        const FOutlinerLine& Line = List.Lines[Index];
        const bool bReveal = LOutlinerLibrary::TakeReveal(Data, Index);
        LUILibrary::TableRow();
        if (!LUILibrary::IsRowVisible() && !bReveal && !LOutlinerLibrary::IsRenaming(Data, Line))
        {
            continue;
        }
        if (Line.bFolder)
        {
            DrawFolderRow(LOutlinerLibrary::DescribeFolder(Data, Editor, Line));
        }
        else
        {
            DrawEntityRow(LOutlinerLibrary::DescribeEntity(Data, Editor, Line), Line.Depth);
        }
        if (bReveal)
        {
            LUILibrary::RevealLast();
        }
    }
    WUILongListWidget::LeaveTableRows(List.Lines.Num() - End);
    LUILibrary::EndTable();
}

void WOutlinerPanelWidget::DrawMenus()
{
    // The menus open here, outside the table, so they keep one id whichever row opened them
    if (LUILibrary::WasBackgroundRightClicked())
    {
        OpenMenu = EmptyMenuId;
    }
    if (!OpenMenu.IsEmpty())
    {
        LUILibrary::OpenPopupMenu(OpenMenu);
        OpenMenu = {};
    }
    if (LUILibrary::BeginPopupMenu(EntityMenuId))
    {
        DrawMenu(LOutlinerLibrary::BuildEntityMenu(Data, Editor, ContextEntity));
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::BeginPopupMenu(FolderMenuId))
    {
        DrawMenu(LOutlinerLibrary::BuildFolderMenu(Data, Editor, ContextFolder));
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::BeginPopupMenu(EmptyMenuId))
    {
        DrawMenu(LOutlinerLibrary::BuildEmptyMenu(Editor));
        LUILibrary::EndPopupMenu();
    }
}

void WOutlinerPanelWidget::DrawEmptyNote(const FOutlinerList& List)
{
    if (const FString Empty = LOutlinerLibrary::GetEmptyMessage(Editor, List); !Empty.IsEmpty())
    {
        LUILibrary::TextWrapped(Empty, EUITone::Faint);
        return;
    }
    if (!LOutlinerLibrary::IsNothingShown(List))
    {
        return;
    }
    LUILibrary::Text(LOutlinerLibrary::GetNoMatchMessage(Data), EUITone::Faint);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Clear Filters", EUIButton::Ghost))
    {
        LOutlinerLibrary::ClearFilters(Data);
    }
    LUILibrary::Tooltip("Clear Filters\nTurns every filter off and clears the search.");
}

void WOutlinerPanelWidget::DrawFoot(const FOutlinerList& List)
{
    // How many pass the search and the filters, only while they narrow the list
    const FString Foot = LOutlinerLibrary::GetFootText(Data, List);
    if (Foot.IsEmpty())
    {
        return;
    }
    const float Margin = LUILibrary::GetPanelMargin();
    LUILibrary::Indent(Margin / LUILibrary::Scaled(1.0f));
    LUILibrary::TextInFont(Foot, EUIFont::Small, EUITone::Faint);
    LUILibrary::Unindent(Margin / LUILibrary::Scaled(1.0f));
}

void WOutlinerPanelWidget::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice& Choice)
    {
        return LOutlinerLibrary::RunMenuItem(Data, Editor, Item, Choice);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void WOutlinerPanelWidget::DrawFolderRow(const FOutlinerFolderView& Folder)
{
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(FString::Format("Folder.{}", Folder.Folder), Folder.bSelected))
    {
        LOutlinerLibrary::ClickFolder(Data, Editor, Folder.Folder);
    }
    if (LUILibrary::WasRightClicked())
    {
        LOutlinerLibrary::ClickFolder(Data, Editor, Folder.Folder);
        ContextFolder = Folder.Folder;
        OpenMenu = FolderMenuId;
    }

    // The arrows of all rows have the same name
    const MUIIdScope Scope(Folder.Folder);
    LUILibrary::TableColumn();
    if (LUILibrary::IconButton(Folder.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Folder.bFolded ? "Expand" : "Collapse"))
    {
        LOutlinerLibrary::ToggleFolded(Data, FStringView(Folder.Folder));
    }
    LUILibrary::SameLine(2.0f);
    LUILibrary::Icon(Folder.bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, LUILibrary::GetStyle().Colors.Folder);
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text(Folder.Folder);
    if (LOutlinerLibrary::AreTypesShown(Data))
    {
        LUILibrary::TableColumn();
        LUILibrary::Text("Folder", EUITone::Faint);
    }
    if (LOutlinerLibrary::AreIdsShown(Data))
    {
        // A folder has no id
        LUILibrary::TableColumn();
    }
}

void WOutlinerPanelWidget::DrawEntityRow(const FOutlinerEntityView& Row, int32 Depth)
{
    // A click selects; with Ctrl or Shift, the library adds to the selection
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(FString::Format("Entity.{}", Row.Entity.GetNumber()), Row.bSelected))
    {
        LOutlinerLibrary::Click(Data, Editor, Row.Entity, LUILibrary::IsCtrlDown(), LUILibrary::IsShiftDown());
    }
    if (LUILibrary::WasRightClicked())
    {
        LOutlinerLibrary::RightClick(Data, Editor, Row.Entity);
        ContextEntity = Row.Entity;
        OpenMenu = EntityMenuId;
    }

    // The eyes and arrows of all rows have the same names
    const MUIIdScope Scope(FString::Format("{}", Row.Entity.GetNumber()));
    LUILibrary::Tooltip(FString::Format("{}\n{}", Row.Name, Row.Type));
    if (Row.bUnsaved)
    {
        LUILibrary::MarkRowChanged();
    }

    // Visible in the viewport: an eye that hides it there, in the editor only. It shows on the row under the mouse, and on hidden ones
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if ((Row.bHidden || LUILibrary::IsRowHovered()) && LUILibrary::IconButton(Row.bHidden ? EUIIcon::EyeOff : EUIIcon::Eye, Row.bHidden ? "Show in Editor\nOnly hides it here; the game still draws it." : "Hide in Editor\nOnly hides it here; the game still draws it.",
            Row.bHidden ? Colors.TextMuted : Colors.TextFaint))
    {
        LOutlinerLibrary::ToggleHidden(Editor, Row.Entity);
    }

    LUILibrary::TableColumn();
    DrawEntityLabel(Row, Depth);

    // The type and the id, when their columns show
    if (LOutlinerLibrary::AreTypesShown(Data))
    {
        LUILibrary::TableColumn();
        LUILibrary::Text(Row.Type, EUITone::Muted);
    }
    if (LOutlinerLibrary::AreIdsShown(Data))
    {
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Row.IdText, EUIFont::MonoSmall, EUITone::Faint);
    }
}

void WOutlinerPanelWidget::DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth)
{
    // An indent for each level, a fold arrow, the icon, the name and a problem sign
    LUILibrary::Indent(static_cast<float>(Depth) * 14.0f);
    const float ArrowRoom = LUILibrary::GetFieldHeight() / LUILibrary::Scaled(1.0f) + 2.0f;
    if (Row.bHasChildren)
    {
        if (LUILibrary::IconButton(Row.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown,
                Row.bFolded ? "Expand" : "Collapse"))
        {
            LOutlinerLibrary::ToggleFolded(Data, Row.Entity);
        }
        LUILibrary::SameLine(2.0f);
    }
    else
    {
        LUILibrary::Indent(ArrowRoom);
    }
    LUILibrary::Icon(Row.Icon, Row.bHidden ? LUILibrary::GetStyle().Colors.TextQuiet : Row.IconColor);
    LUILibrary::SameLine(6.0f);
    if (Row.bRenaming)
    {
        DrawRenameField(Row.Entity);
    }
    else
    {
        LUILibrary::Text(Row.Name, Row.NameTone);
    }
    if (Row.bLocked)
    {
        LUILibrary::SameLine(5.0f);
        LUILibrary::Icon(EUIIcon::Lock, EUITone::Faint);
        LUILibrary::Tooltip("Locked: the viewport cannot pick it.");
    }
    if (!Row.Problem.IsEmpty())
    {
        LUILibrary::SameLine(5.0f);
        LUILibrary::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        LUILibrary::Tooltip(Row.Problem);
    }
    if (!Row.bHasChildren)
    {
        LUILibrary::Unindent(ArrowRoom);
    }
    LUILibrary::Unindent(static_cast<float>(Depth) * 14.0f);
}

void WOutlinerPanelWidget::DrawRenameField(FEntity Entity)
{
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    FString Name(Entity.GetName());
    FUIValueField Options;
    Options.bFocus = LOutlinerLibrary::TakeRenameFocus(Data);
    Options.Check = LWorldCommandsLibrary::CheckName;
    if (LUILibrary::ValueField(FString::Format("Rename.{}", Entity.GetNumber()), Name, Options) != EUIFieldEvent::None)
    {
        LOutlinerLibrary::EndRename(Data, Editor, Name);
    }
}
