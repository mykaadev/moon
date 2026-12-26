#include "Editor/OutlinerPanel/Tools/MOutlinerTool.h"

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/SceneDialogs/Libraries/LSceneDialogsLibrary.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Libraries/LUILibrary.h"

// The ids of the panels and of their menus
static constexpr FStringView FilterMenuId = "Outliner.Filter";
static constexpr FStringView MoreMenuId = "Outliner.More";
static constexpr FStringView EntityMenuId = "Outliner.Entity";
static constexpr FStringView FolderMenuId = "Outliner.Folder";
static constexpr FStringView EmptyMenuId = "Outliner.Empty";

MOutlinerTool::MOutlinerTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LOutlinerLibrary::RegisterCommands(*this, Data, Editor);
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

void MOutlinerTool::Draw()
{
    // The rows reach the panel's edges; the bar and the foot keep the usual margin
    LOutlinerLibrary::Refresh(Data, Editor, LUILibrary::IsPanelPressed());
    const FOutlinerList& List = Data.List;
    const float Margin = LUILibrary::GetPanelMargin();
    LUILibrary::Indent(Margin / LUILibrary::Scaled(1.0f));
    DrawBar(List);
    LUILibrary::Unindent(Margin / LUILibrary::Scaled(1.0f));
    DrawTable(List);
    DrawMenus();
    DrawEmptyNote(List);
    DrawFoot(List);
}

void MOutlinerTool::DrawBar(const FOutlinerList& List)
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
        DrawMenu(LOutlinerLibrary::BuildFilterMenu(Data, Editor, List));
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

void MOutlinerTool::DrawTable(const FOutlinerList& List)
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
    for (int32 Index = 0; Index < List.Lines.Num(); ++Index)
    {
        // A row out of view only takes its room, unless it is scrolled to or holds the rename field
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
    LUILibrary::EndTable();
}

void MOutlinerTool::DrawMenus()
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

void MOutlinerTool::DrawEmptyNote(const FOutlinerList& List)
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

void MOutlinerTool::DrawFoot(const FOutlinerList& List)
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

void MOutlinerTool::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice& Choice)
    {
        return LOutlinerLibrary::RunMenuItem(Data, Editor, Item, Choice);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void MOutlinerTool::DrawFolderRow(const FOutlinerFolderView& Folder)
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
    LUILibrary::Tooltip(FString::Format("{}\nClick to select the folder. Right-click for more.", Folder.Folder));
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

void MOutlinerTool::DrawEntityRow(const FOutlinerEntityView& Row, int32 Depth)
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
    LUILibrary::Tooltip(FString::Format("{}\nClick to select. Ctrl or Shift adds to the selection. Right-click for more.", Row.Name));
    if (Row.bUnsaved)
    {
        LUILibrary::MarkRowChanged();
    }

    // Visible in the viewport: an eye that hides it there, in the editor only
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if (LUILibrary::IconButton(Row.bHidden ? EUIIcon::EyeOff : EUIIcon::Eye, Row.bHidden ? "Show in Editor\nOnly hides it here; the game still draws it." : "Hide in Editor\nOnly hides it here; the game still draws it.",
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

void MOutlinerTool::DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth)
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

void MOutlinerTool::DrawRenameField(FEntity Entity)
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

void MOutlinerTool::DrawScenes()
{
    // The project's scenes: the open one marked; a click opens one
    const TArray<FSceneChoice> Scenes = LSceneDialogsLibrary::GetScenes(Editor);
    const bool bCanChange = LOutlinerLibrary::CanChangeScene(Editor);
    LUILibrary::TextInFont(LOutlinerLibrary::DescribeScenes(Scenes), EUIFont::Small, EUITone::Faint);
    for (const FSceneChoice& Scene : Scenes)
    {
        const bool bPicked = LUILibrary::MenuItem(Scene.Name, Scene.bOpen ? "open" : "", Scene.bOpen, bCanChange);
        LUILibrary::Tooltip(Scene.Path);
        if (bPicked)
        {
            LOutlinerLibrary::OpenScene(Editor, Scene.Id);
        }
    }
    if (const FStringView Note = LOutlinerLibrary::GetScenesNote(Editor); !Note.IsEmpty())
    {
        LUILibrary::Text(Note, EUITone::Faint);
    }
    LUILibrary::Space(4.0f);
    if (LUILibrary::Button("New Scene", EUIButton::Ghost, EUIIcon::Plus))
    {
        (void)LSceneDialogsLibrary::New(Editor);
    }
    LUILibrary::Tooltip("New Scene (Ctrl N)\nStarts an empty scene, and asks first when work would be lost.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Save Scene As\xE2\x80\xA6", EUIButton::Ghost))
    {
        LSceneDialogsLibrary::ShowSaveAs(Editor);
    }
    LUILibrary::Tooltip("Save Scene As\nAsks for a new name and saves the open scene under it.");
}
