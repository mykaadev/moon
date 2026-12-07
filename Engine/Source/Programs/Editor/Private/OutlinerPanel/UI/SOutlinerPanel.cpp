#include "OutlinerPanel/UI/SOutlinerPanel.h"

#include "Application/MApplication.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

// The ids of the panels and of their menus
static constexpr FStringView OutlinerPanelId = "Scene.Outliner";
static constexpr FStringView ScenesPanelId = "Scene.Scenes";
static constexpr FStringView FilterMenuId = "Outliner.Filter";
static constexpr FStringView EntityMenuId = "Outliner.Entity";
static constexpr FStringView FolderMenuId = "Outliner.Folder";
static constexpr FStringView EmptyMenuId = "Outliner.Empty";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SOutlinerPanel::Start()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Register({
        .Id = FString(OutlinerPanelId),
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
    Panels.Register({
        .Id = FString(ScenesPanelId),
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
    FOutliner::RegisterCommands(Data, Editor);
}

void SOutlinerPanel::Stop()
{
    FOutliner::UnregisterCommands(Editor);
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(OutlinerPanelId);
    Panels.Unregister(ScenesPanelId);
}

void SOutlinerPanel::Draw()
{
    // The rows reach the panel's edges; the bar and the foot keep the usual margin
    const FOutlinerList List = FOutliner::GatherList(Data, Editor);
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
    if (SUI::Button(FOutliner::GetFilterLabel(Data), FOutliner::HasFilters(Data) ? EUIButton::Outline : EUIButton::Ghost))
    {
        SUI::OpenPopupMenu(FilterMenuId);
    }
    if (SUI::BeginPopupMenu(FilterMenuId))
    {
        DrawMenu(FOutliner::BuildFilterMenu(Data, Editor, List));
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    const FStringView WorldTag = FOutliner::GetWorldTag(Editor);
    const float TagWidth = SUI::MeasureText(WorldTag, EUIFont::Small) + SUI::Scaled(16.0f);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetFieldHeight() - TagWidth - SUI::GetItemSpacing().X * 2.0f - SUI::GetPanelMargin());
    FString Search = FOutliner::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search name, type or id"))
    {
        FOutliner::SetSearch(Data, Search);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Plus, "Create entity", EUIButton::Secondary))
    {
        FOutliner::AddEntity(Editor);
    }
    SUI::SameLine();
    SUI::Badge(WorldTag, FOutliner::GetWorldTagTone(Editor));
}

void SOutlinerPanel::DrawChips()
{
    // The filters on, as chips that take them off
    const TArray<FMenuItem> Chips = FOutliner::GetChips(Data);
    for (int32 Index = 0; Index < Chips.Num(); ++Index)
    {
        if (SUI::Button(Chips[Index].Label, Index + 1 < Chips.Num() ? EUIButton::Outline : EUIButton::Ghost))
        {
            (void)FOutliner::RunMenuItem(Data, Editor, Chips[Index], {.Index = Index});
        }
        if (Index + 1 < Chips.Num())
        {
            SUI::SameLine(4.0f);
        }
    }
}

void SOutlinerPanel::DrawTable(const FOutlinerList& List)
{
    // Visibility, label, type, id
    const float FootHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(10.0f);
    const FUIColumn Columns[] = {
        {.Label = "", .Width = 22.0f},
        {.Label = FOutliner::GetLabelHeader(Data), .Width = 0.0f},
        {.Label = "Type", .Width = 70.0f},
        {.Label = "Id", .Width = FOutliner::AreIdsShown(Data) ? 66.0f : 1.0f},
    };
    if (!SUI::BeginTable("Entities", Columns, SUI::GetAvailableSize().Y - FootHeight, true))
    {
        return;
    }
    for (const FOutlinerLine& Line : FOutliner::BuildLines(Data, Editor, List))
    {
        if (Line.bFolder)
        {
            DrawFolderRow(Line.Folder);
        }
        else
        {
            DrawEntityRow(Line.Entity, Line.Depth);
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
        DrawMenu(FOutliner::BuildEmptyMenu(Data, Editor));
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
    const FMenuItem Clear = FMenus::Action("Clear Filters", static_cast<int32>(EOutlinerAction::ClearFilters));
    if (SUI::Button(Clear.Label, EUIButton::Ghost))
    {
        (void)FOutliner::RunMenuItem(Data, Editor, Clear, {.Index = 0});
    }
}

void SOutlinerPanel::DrawFoot(const FOutlinerList& List)
{
    // What shows, what is unsaved, what is selected
    const FOutliner::FFoot Foot = FOutliner::DescribeFoot(Editor, List);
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
    // The library runs what was chosen; a command that answers says so
    const FMenuChoice Choice = SMenuList::Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    const FMenus::FRunResult Result = FOutliner::RunMenuItem(Data, Editor, Items[Choice.Index], Choice);
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
}

void SOutlinerPanel::DrawFolderRow(const FOutlinerFolderView& Folder)
{
    SUI::TableRow();
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Folder.{}", Folder.Folder), Folder.bSelected))
    {
        FOutliner::ClickFolder(Editor, Folder.Folder);
    }
    if (SUI::WasRightClicked())
    {
        FOutliner::ClickFolder(Editor, Folder.Folder);
        ContextFolder = Folder.Folder;
        OpenMenu = FolderMenuId;
    }
    SUI::TableColumn();
    if (SUI::IconButton(Folder.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Folder.bFolded ? "Show what it holds" : "Fold it"))
    {
        FOutliner::ToggleFolded(Data, FStringView(Folder.Folder));
    }
    SUI::SameLine(2.0f);
    SUI::Icon(Folder.bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, EUITone::Warning);
    SUI::SameLine(6.0f);
    SUI::Text(Folder.Folder);
    SUI::TableColumn();
    SUI::Text("Folder", EUITone::Faint);
    SUI::TableColumn();
    SUI::TextInFont(FString::Format("{}", Folder.Count), EUIFont::MonoSmall, EUITone::Dim);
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
        FOutliner::RightClick(Editor, Row.Entity);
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

    // The type and the id
    SUI::TableColumn();
    SUI::Text(Row.Kind, EUITone::Muted);
    SUI::TableColumn();
    SUI::TextInFont(Row.IdText, EUIFont::MonoSmall, EUITone::Faint);
}

void SOutlinerPanel::DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth)
{
    // A line down each level, a fold arrow when it has children, the icon, the name, a sign for a problem
    SUI::IndentGuides(Depth, 14.0f);
    SUI::Indent(static_cast<float>(Depth) * 14.0f);
    const float ArrowRoom = SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f;
    if (Row.bHasChildren)
    {
        if (SUI::IconButton(Row.bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, Row.bFolded ? "Show its children" : "Fold its children"))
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
