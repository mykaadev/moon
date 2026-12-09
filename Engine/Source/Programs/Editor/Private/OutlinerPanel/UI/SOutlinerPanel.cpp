#include "OutlinerPanel/UI/SOutlinerPanel.h"

#include "Application/MApplication.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

// The ids of the panels and of their menus
static constexpr FStringView FilterMenuId = "Outliner.Filter";
static constexpr FStringView MoreMenuId = "Outliner.More";
static constexpr FStringView EntityMenuId = "Outliner.Entity";
static constexpr FStringView FolderMenuId = "Outliner.Folder";
static constexpr FStringView EmptyMenuId = "Outliner.Empty";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : SEditorPanel(InEditor)
{
}

void SOutlinerPanel::OnStart()
{
    FOutliner::RegisterCommands(Data, Editor);
}

void SOutlinerPanel::OnStop()
{
    FOutliner::UnregisterCommands(Editor);
}

TArray<FUIPanelDesc> SOutlinerPanel::MakeTabs()
{
    TArray<FUIPanelDesc> Tabs;
    Tabs.Add({
        .Id = FString(FOutliner::PanelId),
        .OldIds = {"Level.Outliner"},
        .Title = "Outliner",
        .Group = "Scene",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::RightTop,
        .bOpenByDefault = true,
        .bEdgeToEdge = true,
        .Draw = [this]()
    {
        Draw();
    },
    });
    Tabs.Add({
        .Id = FString(FOutliner::ScenesPanelId),
        .OldIds = {"Level.Scenes"},
        .Title = "Scenes",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::RightTop,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        DrawScenes();
    },
    });
    return Tabs;
}

void SOutlinerPanel::Draw()
{
    // The rows reach the panel's edges; the bar and the foot keep the usual margin
    FOutliner::Refresh(Data, Editor);
    const FOutlinerList& List = Data.List;
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    DrawBar(List);
    DrawChips();
    SUI::Unindent(Margin / SUI::Scaled(1.0f));
    DrawTable(List);
    DrawMenus();
    DrawEmptyNote(List);
    DrawFoot(List);
}

void SOutlinerPanel::DrawBar(const FOutlinerList& List)
{
    // Filter, the search, + for a new entity, the world
    const int32 Filters = FOutliner::CountFilters(Data);
    const FString FilterLabel = Filters > 0 ? FString::Format("{}  Filter {}", SUI::IconText(EUIIcon::Filter), Filters)
                                            : FString::Format("{}  Filter", SUI::IconText(EUIIcon::Filter));
    if (SUI::Button(FilterLabel, Filters > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        SUI::OpenPopupMenu(FilterMenuId);
    }
    if (SUI::BeginPopupMenu(FilterMenuId))
    {
        DrawMenu(FOutliner::BuildFilterMenu(Data, Editor, List));
        SUI::EndPopupMenu();
    }
    SUI::SameLine();

    // The search fills the width; a tag only when the list is not the edit world; + and ⋯ at the right end
    const FStringView WorldTag = FOutliner::GetWorldTag(Editor);
    const float TagWidth = WorldTag.IsEmpty() ? 0.0f
                                              : SUI::MeasureText(WorldTag, EUIFont::Small) + SUI::Scaled(16.0f)
            + SUI::GetItemSpacing().X;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetFieldHeight() * 2.0f - TagWidth - SUI::GetItemSpacing().X * 2.0f
        - SUI::GetPanelMargin());
    FString Search = FOutliner::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search name, type or id"))
    {
        FOutliner::SetSearch(Data, Search);
    }
    if (!WorldTag.IsEmpty())
    {
        SUI::SameLine();
        SUI::Badge(WorldTag, FOutliner::GetWorldTagTone(Editor));
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Plus, "Create entity", EUIButton::Secondary))
    {
        FOutliner::AddEntity(Editor);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::More, "More"))
    {
        SUI::OpenPopupMenu(MoreMenuId);
    }
    if (SUI::BeginPopupMenu(MoreMenuId))
    {
        DrawMenu(FOutliner::BuildMoreMenu(Data));
        SUI::EndPopupMenu();
    }
}

void SOutlinerPanel::DrawChips()
{
    // The filters on, as chips that take them off
    const TArray<FMenuItem> Chips = FOutliner::GetChips(Data);
    for (int32 Index = 0; Index < Chips.Num(); ++Index)
    {
        if (SUI::Button(Chips[Index].Label, Index + 1 < Chips.Num() ? EUIButton::Outline : EUIButton::Ghost))
        {
            SMenuList::Notify(FOutliner::RunMenuItem(Data, Editor, Chips[Index], {.Index = Index}));
        }
        if (Index + 1 < Chips.Num())
        {
            SUI::SameLine(4.0f);
        }
    }
}

void SOutlinerPanel::DrawTable(const FOutlinerList& List)
{
    // Visibility and label, then the columns added from the More menu; a header only when there are some
    const float FootHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(10.0f);
    TArray<FUIColumn> Columns = {
        {.Label = "", .Width = 22.0f},
        {.Label = FOutliner::GetLabelHeader(Data), .Width = 0.0f},
    };
    if (FOutliner::AreTypesShown(Data))
    {
        Columns.Add({.Label = "Type", .Width = 70.0f});
    }
    if (FOutliner::AreIdsShown(Data))
    {
        Columns.Add({.Label = "Id", .Width = 66.0f});
    }
    if (!SUI::BeginTable("Entities", Columns, SUI::GetAvailableSize().Y - FootHeight, Columns.Num() > 2))
    {
        return;
    }
    for (int32 Index = 0; Index < List.Lines.Num(); ++Index)
    {
        const FOutlinerLine& Line = List.Lines[Index];
        if (Line.bFolder)
        {
            DrawFolderRow(FOutliner::DescribeFolder(Data, Editor, Line));
        }
        else
        {
            DrawEntityRow(FOutliner::DescribeEntity(Data, Editor, Line), Line.Depth);
        }
        if (FOutliner::TakeReveal(Data, Index))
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
    SUI::Text("Nothing matches.", EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Clear Filters", EUIButton::Ghost))
    {
        FOutliner::ClearFilters(Data);
    }
}

void SOutlinerPanel::DrawFoot(const FOutlinerList& List)
{
    // What shows, what is unsaved, what is selected
    const FOutlinerFootView Foot = FOutliner::DescribeFoot(Editor, List);
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    SUI::TextInFont(Foot.Left, EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(SUI::MeasureText(Foot.Right, EUIFont::Small) + Margin);
    SUI::TextInFont(Foot.Right, EUIFont::Small, EUITone::Faint);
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
    SUI::TableRow();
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
    SUI::TableColumn();
    if (SUI::IconButton(Folder.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Folder.bFolded ? "Expand" : "Collapse"))
    {
        FOutliner::ToggleFolded(Data, FStringView(Folder.Folder));
    }
    SUI::SameLine(2.0f);
    SUI::Icon(Folder.bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, EUITone::Warning);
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
    SUI::TableRow();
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
    if (Row.bUnsaved)
    {
        SUI::MarkRowChanged();
    }

    // Visible in the viewport: an eye that hides it there, in the editor only
    if (SUI::IconButton(Row.bHidden ? EUIIcon::Hidden : EUIIcon::Visible, "Visible in viewport (editor only)"))
    {
        FOutliner::ToggleHidden(Editor, Row.Entity);
    }

    SUI::TableColumn();
    DrawEntityLabel(Row, Depth);

    // The type and the id, when their columns show
    if (FOutliner::AreTypesShown(Data))
    {
        SUI::TableColumn();
        SUI::Text(Row.Kind, EUITone::Muted);
    }
    if (FOutliner::AreIdsShown(Data))
    {
        SUI::TableColumn();
        SUI::TextInFont(Row.IdText, EUIFont::MonoSmall, EUITone::Faint);
    }
}

void SOutlinerPanel::DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth)
{
    // A line down each level, a fold arrow when it has children, the icon, the name, a sign for a problem
    SUI::IndentGuides(Depth, 14.0f);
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
    SUI::Icon(Row.Icon, Row.IconTone);
    SUI::SameLine(6.0f);
    if (Row.bRenaming)
    {
        DrawRenameField(Row.Entity);
    }
    else
    {
        SUI::Text(Row.Name, Row.NameTone);
    }
    if (!Row.Problem.IsEmpty())
    {
        SUI::SameLine(5.0f);
        SUI::Icon(EUIIcon::Warning, EUITone::Warning);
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
    FString Draft = FOutliner::GetRenameDraft(Data);
    const EUIFieldEvent Event = SUI::RenameField(FString::Format("Rename.{}", Entity.GetNumber()), Draft, FOutliner::TakeRenameFocus(Data));
    FOutliner::SetRenameDraft(Data, Draft);
    if (Event != EUIFieldEvent::None)
    {
        FOutliner::EndRename(Data, Editor, Event == EUIFieldEvent::Submitted);
    }
}

void SOutlinerPanel::DrawScenes()
{
    // The project's scenes: the open one marked; a click opens one
    const TArray<FOutlinerScene> Scenes = FOutliner::GetScenes(Editor);
    const bool bCanChange = FOutliner::CanChangeScene(Editor);
    SUI::TextInFont(FOutliner::DescribeScenes(Scenes), EUIFont::Small, EUITone::Faint);
    for (const FOutlinerScene& Scene : Scenes)
    {
        if (SUI::MenuItem(Scene.Reference, Scene.bOpen ? "open" : "", Scene.bOpen, bCanChange))
        {
            FOutliner::OpenScene(Editor, Scene.Reference);
        }
    }
    if (const FStringView Note = FOutliner::GetScenesNote(Editor); !Note.IsEmpty())
    {
        SUI::Text(Note, EUITone::Faint);
    }
    SUI::Space(4.0f);
    if (SUI::Button("New Scene", EUIButton::Ghost, EUIIcon::Plus))
    {
        FOutliner::NewScene(Editor);
    }
    SUI::SameLine();
    if (SUI::Button("Save Scene as\xE2\x80\xA6", EUIButton::Ghost))
    {
        FOutliner::SaveSceneAs(Editor);
    }
}
