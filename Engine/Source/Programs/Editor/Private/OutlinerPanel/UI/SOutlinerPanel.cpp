#include "OutlinerPanel/UI/SOutlinerPanel.h"

#include "Commands/Library/FWorldCommands.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "Panels/FEditorPanels.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "UI/Widgets/SUI.h"

// The ids of the panels and of their menus
static constexpr FStringView FilterMenuId = "Outliner.Filter";
static constexpr FStringView MoreMenuId = "Outliner.More";
static constexpr FStringView EntityMenuId = "Outliner.Entity";
static constexpr FStringView FolderMenuId = "Outliner.Folder";
static constexpr FStringView EmptyMenuId = "Outliner.Empty";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FOutliner::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc OutlinerPanel = FUIPanelDesc(FEditorPanels::Outliner, "Outliner");
    OutlinerPanel.bSceneOnly = true;
    OutlinerPanel.OldIds = {"Level.Outliner"};
    OutlinerPanel.Group = FUIPanelGroups::Scene;
    OutlinerPanel.bMainSection = true;
    OutlinerPanel.MenuOrder = 20;
    OutlinerPanel.Icon = EUIIcon::Box;
    OutlinerPanel.DefaultDock = EUIDock::RightTop;
    OutlinerPanel.bOpenByDefault = true;
    OutlinerPanel.bEdgeToEdge = true;
    OutlinerPanel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(OutlinerPanel));

    FUIPanelDesc ScenesPanel = FUIPanelDesc(FEditorPanels::Scenes, "Scenes");
    ScenesPanel.OldIds = {"Level.Scenes"};
    ScenesPanel.Group = FUIPanelGroups::Scene;
    ScenesPanel.bMainSection = true;
    ScenesPanel.bListed = false;
    ScenesPanel.Icon = EUIIcon::Map;
    ScenesPanel.DefaultDock = EUIDock::RightTop;
    ScenesPanel.Draw = [this]()
    {
        DrawScenes();
    };
    RegisterPanel(MoveTemp(ScenesPanel));
}

void SOutlinerPanel::Draw()
{
    // The rows reach the panel's edges; the bar and the foot keep the usual margin
    FOutliner::Refresh(Data, Editor, SUI::IsPanelPressed());
    const FOutlinerList& List = Data.List;
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    DrawBar(List);
    SUI::Unindent(Margin / SUI::Scaled(1.0f));
    DrawTable(List);
    DrawMenus();
    DrawEmptyNote(List);
    DrawFoot(List);
}

void SOutlinerPanel::DrawBar(const FOutlinerList& List)
{
    // The search, the filters, + for a new entity, and More
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetFieldHeight() * 3.0f - SUI::GetItemSpacing().X * 3.0f
        - SUI::GetPanelMargin());
    FString Search = FOutliner::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search entities"))
    {
        FOutliner::SetSearch(Data, Search);
    }
    SUI::SameLine();
    const int32 Filters = FOutliner::CountFilters(Data);
    const FString FilterTip = Filters > 0 ? FString::Format("Filter\n{} on.", Filters) : FString("Filter");
    if (SUI::IconButton(EUIIcon::Funnel, FilterTip, Filters > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        SUI::OpenPopupMenu(FilterMenuId);
    }
    if (SUI::BeginPopupMenu(FilterMenuId))
    {
        DrawMenu(FOutliner::BuildFilterMenu(Data, Editor, List));
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Plus, "Create Entity", EUIButton::Secondary))
    {
        FOutliner::AddEntity(Editor);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Ellipsis, "More\nColumns, Show Folders, Collapse All and Expand All.", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu(MoreMenuId);
    }
    if (SUI::BeginPopupMenu(MoreMenuId))
    {
        DrawMenu(FOutliner::BuildMoreMenu(Data));
        SUI::EndPopupMenu();
    }
}

void SOutlinerPanel::DrawTable(const FOutlinerList& List)
{
    // Visibility and name, then the type and the id when More › Columns turns them on; no header row
    const bool bFoot = !FOutliner::GetFootText(Data, List).IsEmpty() || List.Rows.IsEmpty();
    const float FootHeight = bFoot ? SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(10.0f) : 0.0f;
    TArray<FUIColumn> Columns = {FUIColumn::Fixed("", 22.0f), FUIColumn::Stretched("Name")};
    if (FOutliner::AreTypesShown(Data))
    {
        Columns.Add(FUIColumn::Fixed("Type", 70.0f));
    }
    if (FOutliner::AreIdsShown(Data))
    {
        Columns.Add(FUIColumn::Fixed("Id", 66.0f));
    }
    const FString TableId = FString::Format("Entities##{}{}", FOutliner::AreTypesShown(Data), FOutliner::AreIdsShown(Data));
    if (!SUI::BeginTable(TableId, Columns, SUI::GetAvailableSize().Y - FootHeight, false))
    {
        return;
    }
    for (int32 Index = 0; Index < List.Lines.Num(); ++Index)
    {
        // A row out of view only takes its room, unless it is scrolled to or holds the rename field
        const FOutlinerLine& Line = List.Lines[Index];
        const bool bReveal = FOutliner::TakeReveal(Data, Index);
        SUI::TableRow();
        if (!SUI::IsRowVisible() && !bReveal && !FOutliner::IsRenaming(Data, Line))
        {
            continue;
        }
        if (Line.bFolder)
        {
            DrawFolderRow(FOutliner::DescribeFolder(Data, Editor, Line));
        }
        else
        {
            DrawEntityRow(FOutliner::DescribeEntity(Data, Editor, Line), Line.Depth);
        }
        if (bReveal)
        {
            SUI::RevealLast();
        }
    }
    SUI::EndTable();
}

void SOutlinerPanel::DrawMenus()
{
    // The menus open here, outside the table, so they keep one id whichever row opened them
    if (SUI::WasBackgroundRightClicked())
    {
        OpenMenu = EmptyMenuId;
    }
    if (!OpenMenu.IsEmpty())
    {
        SUI::OpenPopupMenu(OpenMenu);
        OpenMenu = {};
    }
    if (SUI::BeginPopupMenu(EntityMenuId))
    {
        DrawMenu(FOutliner::BuildEntityMenu(Data, Editor, ContextEntity));
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu(FolderMenuId))
    {
        DrawMenu(FOutliner::BuildFolderMenu(Data, Editor, ContextFolder));
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu(EmptyMenuId))
    {
        DrawMenu(FOutliner::BuildEmptyMenu(Editor));
        SUI::EndPopupMenu();
    }
}

void SOutlinerPanel::DrawEmptyNote(const FOutlinerList& List)
{
    if (const FString Empty = FOutliner::GetEmptyMessage(Editor, List); !Empty.IsEmpty())
    {
        SUI::TextWrapped(Empty, EUITone::Faint);
        return;
    }
    if (!FOutliner::IsNothingShown(List))
    {
        return;
    }
    SUI::Text(FOutliner::GetNoMatchMessage(Data), EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Clear Filters", EUIButton::Ghost))
    {
        FOutliner::ClearFilters(Data);
    }
    SUI::Tooltip("Clear Filters\nTurns every filter off and clears the search.");
}

void SOutlinerPanel::DrawFoot(const FOutlinerList& List)
{
    // How many pass the search and the filters, only while they narrow the list
    const FString Foot = FOutliner::GetFootText(Data, List);
    if (Foot.IsEmpty())
    {
        return;
    }
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    SUI::TextInFont(Foot, EUIFont::Small, EUITone::Faint);
    SUI::Unindent(Margin / SUI::Scaled(1.0f));
}

void SOutlinerPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice& Choice)
    {
        return FOutliner::RunMenuItem(Data, Editor, Item, Choice);
    };
    SMenuList::DrawAndRun(Items, Run);
}

void SOutlinerPanel::DrawFolderRow(const FOutlinerFolderView& Folder)
{
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Folder.{}", Folder.Folder), Folder.bSelected))
    {
        FOutliner::ClickFolder(Data, Editor, Folder.Folder);
    }
    if (SUI::WasRightClicked())
    {
        FOutliner::ClickFolder(Data, Editor, Folder.Folder);
        ContextFolder = Folder.Folder;
        OpenMenu = FolderMenuId;
    }
    SUI::Tooltip(FString::Format("{}\nClick to select the folder. Right-click for more.", Folder.Folder));
    SUI::TableColumn();
    if (SUI::IconButton(Folder.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Folder.bFolded ? "Expand" : "Collapse"))
    {
        FOutliner::ToggleFolded(Data, FStringView(Folder.Folder));
    }
    SUI::SameLine(2.0f);
    SUI::Icon(Folder.bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, SUI::GetStyle().Colors.Folder);
    SUI::SameLine(6.0f);
    SUI::Text(Folder.Folder);
    if (FOutliner::AreTypesShown(Data))
    {
        SUI::TableColumn();
        SUI::Text("Folder", EUITone::Faint);
    }
    if (FOutliner::AreIdsShown(Data))
    {
        // A folder has no id
        SUI::TableColumn();
    }
}

void SOutlinerPanel::DrawEntityRow(const FOutlinerEntityView& Row, int32 Depth)
{
    // A click selects; with Ctrl or Shift, the library adds to the selection
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Entity.{}", Row.Entity.GetNumber()), Row.bSelected))
    {
        FOutliner::Click(Data, Editor, Row.Entity, SUI::IsCtrlDown(), SUI::IsShiftDown());
    }
    if (SUI::WasRightClicked())
    {
        FOutliner::RightClick(Data, Editor, Row.Entity);
        ContextEntity = Row.Entity;
        OpenMenu = EntityMenuId;
    }
    SUI::Tooltip(FString::Format("{}\nClick to select. Ctrl or Shift adds to the selection. Right-click for more.", Row.Name));
    if (Row.bUnsaved)
    {
        SUI::MarkRowChanged();
    }

    // Visible in the viewport: an eye that hides it there, in the editor only
    const FUIColors& Colors = SUI::GetStyle().Colors;
    if (SUI::IconButton(Row.bHidden ? EUIIcon::EyeOff : EUIIcon::Eye, Row.bHidden ? "Show in Editor\nOnly hides it here; the game still draws it." : "Hide in Editor\nOnly hides it here; the game still draws it.",
            Row.bHidden ? Colors.TextMuted : Colors.TextFaint))
    {
        FOutliner::ToggleHidden(Editor, Row.Entity);
    }

    SUI::TableColumn();
    DrawEntityLabel(Row, Depth);

    // The type and the id, when their columns show
    if (FOutliner::AreTypesShown(Data))
    {
        SUI::TableColumn();
        SUI::Text(Row.Type, EUITone::Muted);
    }
    if (FOutliner::AreIdsShown(Data))
    {
        SUI::TableColumn();
        SUI::TextInFont(Row.IdText, EUIFont::MonoSmall, EUITone::Faint);
    }
}

void SOutlinerPanel::DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth)
{
    // An indent for each level, a fold arrow, the icon, the name and a problem sign
    SUI::Indent(static_cast<float>(Depth) * 14.0f);
    const float ArrowRoom = SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f;
    if (Row.bHasChildren)
    {
        if (SUI::IconButton(Row.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown,
                Row.bFolded ? "Expand" : "Collapse"))
        {
            FOutliner::ToggleFolded(Data, Row.Entity);
        }
        SUI::SameLine(2.0f);
    }
    else
    {
        SUI::Indent(ArrowRoom);
    }
    SUI::Icon(Row.Icon, Row.bHidden ? SUI::GetStyle().Colors.TextQuiet : Row.IconColor);
    SUI::SameLine(6.0f);
    if (Row.bRenaming)
    {
        DrawRenameField(Row.Entity);
    }
    else
    {
        SUI::Text(Row.Name, Row.NameTone);
    }
    if (Row.bLocked)
    {
        SUI::SameLine(5.0f);
        SUI::Icon(EUIIcon::Lock, EUITone::Faint);
        SUI::Tooltip("Locked: the viewport cannot pick it.");
    }
    if (!Row.Problem.IsEmpty())
    {
        SUI::SameLine(5.0f);
        SUI::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        SUI::Tooltip(Row.Problem);
    }
    if (!Row.bHasChildren)
    {
        SUI::Unindent(ArrowRoom);
    }
    SUI::Unindent(static_cast<float>(Depth) * 14.0f);
}

void SOutlinerPanel::DrawRenameField(MEntity Entity)
{
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    FString Name(Entity.GetName());
    FUIValueField Options;
    Options.bFocus = FOutliner::TakeRenameFocus(Data);
    Options.Check = FWorldCommands::CheckName;
    if (SUI::ValueField(FString::Format("Rename.{}", Entity.GetNumber()), Name, Options) != EUIFieldEvent::None)
    {
        FOutliner::EndRename(Data, Editor, Name);
    }
}

void SOutlinerPanel::DrawScenes()
{
    // The project's scenes: the open one marked; a click opens one
    const TArray<FSceneChoice> Scenes = FSceneDialogs::GetScenes(Editor);
    const bool bCanChange = FOutliner::CanChangeScene(Editor);
    SUI::TextInFont(FOutliner::DescribeScenes(Scenes), EUIFont::Small, EUITone::Faint);
    for (const FSceneChoice& Scene : Scenes)
    {
        const bool bPicked = SUI::MenuItem(Scene.Name, Scene.bOpen ? "open" : "", Scene.bOpen, bCanChange);
        SUI::Tooltip(Scene.Path);
        if (bPicked)
        {
            FOutliner::OpenScene(Editor, Scene.Id);
        }
    }
    if (const FStringView Note = FOutliner::GetScenesNote(Editor); !Note.IsEmpty())
    {
        SUI::Text(Note, EUITone::Faint);
    }
    SUI::Space(4.0f);
    if (SUI::Button("New Scene", EUIButton::Ghost, EUIIcon::Plus))
    {
        (void)FSceneDialogs::New(Editor);
    }
    SUI::Tooltip("New Scene (Ctrl N)\nStarts an empty scene, and asks first when work would be lost.");
    SUI::SameLine();
    if (SUI::Button("Save Scene As\xE2\x80\xA6", EUIButton::Ghost))
    {
        FSceneDialogs::ShowSaveAs(Editor);
    }
    SUI::Tooltip("Save Scene As\nAsks for a new name and saves the open scene under it.");
}
