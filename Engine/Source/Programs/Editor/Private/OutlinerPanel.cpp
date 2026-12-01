#include "OutlinerPanel.h"

#include "Application/Application.h"
#include "Commands.h"
#include "Editor.h"
#include "EditorDrawer.h"
#include "LevelDialogs.h"
#include "LevelDocument.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"

// The ids of the panels
static constexpr FStringView OutlinerPanelId = "Level.Outliner";
static constexpr FStringView ScenesPanelId = "Level.Scenes";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SOutlinerPanel::Start()
{
    SUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Register({
        .Id = FString(OutlinerPanelId),
        .Title = "Outliner",
        .Group = "Level",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::RightTop,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
    Panels.Register({
        .Id = FString(ScenesPanelId),
        .Title = "Scenes",
        .Group = "Level",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::RightTop,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawScenes();
        },
    });
}

void SOutlinerPanel::Stop()
{
    SUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(OutlinerPanelId);
    Panels.Unregister(ScenesPanelId);
}

FStringView SOutlinerPanel::GetKind(FEntity Entity)
{
    if (Entity.Has<FCameraComponent>())
    {
        return "Camera";
    }
    return Entity.Has<FSpriteComponent>() ? FStringView("Sprite") : FStringView("Entity");
}

bool SOutlinerPanel::IsNeeded(const FRow& Row, const TArray<FRow>& Rows)
{
    if (Row.bMatches)
    {
        return true;
    }
    for (const FRow& Child : Rows)
    {
        if (Child.Parent == Row.Entity && IsNeeded(Child, Rows))
        {
            return true;
        }
    }
    return false;
}

void SOutlinerPanel::Draw()
{
    MWorld& World = Editor.GetShownWorld();
    MLevelDocument& Level = Editor.GetLevel();
    const TArray<FLevelProblem>& Problems = Editor.GetDrawer().GetProblems();

    // Every entity, by label, with whether it passes the search and the filters
    TArray<FRow> Rows;
    World.Each<FNameComponent>(
        [&Rows](FEntity Entity, FNameComponent&)
        {
            // The level's settings show in World Settings, not here
            if (!Entity.Has<FLevelSettingsComponent>())
            {
                Rows.Add({Entity, Entity.GetParent(), GetKind(Entity)});
            }
        });
    Rows.Sort(
        [this](const FRow& Left, const FRow& Right)
        {
            const FString LeftName = FString(Left.Entity.GetName()).ToLower();
            const FString RightName = FString(Right.Entity.GetName()).ToLower();
            if (LeftName != RightName)
            {
                return bDescending ? LeftName > RightName : LeftName < RightName;
            }
            return Left.Entity.GetNumber() < Right.Entity.GetNumber();
        });
    int32 Shown = 0;
    int32 Unsaved = 0;
    for (FRow& Row : Rows)
    {
        const bool bUnsaved = !Editor.IsPlaying() && Level.IsUnsaved(Row.Entity);
        bool bProblem = false;
        for (const FLevelProblem& Problem : Problems)
        {
            bProblem = bProblem || Problem.Entity == Row.Entity;
        }
        const FString Text = FString::Format("{} {} {}", Row.Entity.GetName(), Row.Kind, Row.Entity.GetId().IsValid() ? Row.Entity.GetId().ToString() : FString());
        Row.bMatches = (Search.IsEmpty() || Text.Contains(Search, ECaseSensitivity::Insensitive)) && (!bOnlyUnsaved || bUnsaved) && (!bOnlyProblems || bProblem) && !HiddenKinds.Contains(FString(Row.Kind));
        Shown += Row.bMatches ? 1 : 0;
        Unsaved += bUnsaved ? 1 : 0;
    }

    // The bar: Filter with the number of filters on, the search, + for a new entity, the world
    const int32 FiltersOn = (bOnlyUnsaved ? 1 : 0) + (bOnlyProblems ? 1 : 0) + HiddenKinds.Num();
    const FString FilterLabel = FiltersOn > 0 ? FString::Format("{}  Filter {}", SUI::IconText(EUIIcon::Filter), FiltersOn) : FString::Format("{}  Filter", SUI::IconText(EUIIcon::Filter));
    if (SUI::Button(FilterLabel, FiltersOn > 0 ? EUIButton::Outline : EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Outliner.Filter");
    }
    if (SUI::BeginPopupMenu("Outliner.Filter"))
    {
        DrawFilterMenu(Rows);
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    const FStringView WorldTag = Editor.IsPlaying() ? FStringView("Play world") : FStringView("Edit world");
    const float TagWidth = SUI::MeasureText(WorldTag, EUIFont::Small) + SUI::Scaled(16.0f);
    const float AddWidth = SUI::GetFieldHeight();
    SUI::SetNextWidth(SUI::GetAvailableSize().X - AddWidth - TagWidth - SUI::GetItemSpacing().X * 2.0f);
    (void)SUI::SearchBox("Search", Search, "Search name, type or id");
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Plus, "Create entity", EUIButton::Secondary))
    {
        Editor.AddEntity(Editor.GetViewCenter());
    }
    SUI::SameLine();
    SUI::Badge(WorldTag, Editor.IsPlaying() ? EUITone::Warning : EUITone::Muted);

    // The filters on, as chips that take them off
    if (FiltersOn > 0)
    {
        if (bOnlyUnsaved && SUI::Button("Unsaved \xC3\x97", EUIButton::Outline))
        {
            bOnlyUnsaved = false;
        }
        SUI::SameLine(4.0f);
        if (bOnlyProblems && SUI::Button("Problems \xC3\x97", EUIButton::Outline))
        {
            bOnlyProblems = false;
        }
        SUI::SameLine(4.0f);
        for (int32 Index = 0; Index < HiddenKinds.Num(); ++Index)
        {
            if (SUI::Button(FString::Format("No {} \xC3\x97", HiddenKinds[Index]), EUIButton::Outline))
            {
                HiddenKinds.RemoveAt(Index);
                break;
            }
            SUI::SameLine(4.0f);
        }
        if (SUI::Button("Clear all", EUIButton::Ghost))
        {
            bOnlyUnsaved = false;
            bOnlyProblems = false;
            HiddenKinds.SetNum(0);
            Search.Clear();
        }
    }

    // The table: visibility, label, type, id
    const float FootHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(10.0f);
    const FUIColumn Columns[] = {
        {.Label = "", .Width = 22.0f},
        {.Label = bDescending ? FStringView("Label \xE2\x96\xBC") : FStringView("Label \xE2\x96\xB2"), .Width = 0.0f},
        {.Label = "Type", .Width = 70.0f},
        {.Label = "Id", .Width = bShowIds ? 66.0f : 1.0f},
    };
    if (SUI::BeginTable("Entities", Columns, SUI::GetAvailableSize().Y - FootHeight, true))
    {
        int32 Index = 0;
        const bool bFlat = !Search.IsEmpty() || FiltersOn > 0;
        if (bFlat)
        {
            // A search or a filter shows the matching entities in one flat list
            for (const FRow& Row : Rows)
            {
                if (Row.bMatches)
                {
                    DrawEntityRow({Row.Entity, FEntity(), Row.Kind, true}, {}, 0, Index);
                }
            }
        }
        else
        {
            // Folders first, with their roots; then the roots outside any folder, each with its children below
            TArray<FString> Folders;
            if (bShowFolders)
            {
                for (const FRow& Row : Rows)
                {
                    const FString Folder(Row.Entity.GetFolder());
                    if (!Row.Parent.IsValid() && !Folder.IsEmpty())
                    {
                        Folders.AddUnique(Folder);
                    }
                }
                Folders.Sort();
            }
            for (const FString& Folder : Folders)
            {
                int32 Count = 0;
                for (const FRow& Row : Rows)
                {
                    Count += !Row.Parent.IsValid() && Row.Entity.GetFolder() == Folder ? 1 : 0;
                }
                DrawFolderRow(Folder, Count, Index);
                if (!FoldedFolders.Contains(Folder))
                {
                    for (const FRow& Row : Rows)
                    {
                        if (!Row.Parent.IsValid() && Row.Entity.GetFolder() == Folder)
                        {
                            DrawEntityRow(Row, Rows, 1, Index);
                        }
                    }
                }
            }
            for (const FRow& Row : Rows)
            {
                if (!Row.Parent.IsValid() && (!bShowFolders || Row.Entity.GetFolder().IsEmpty()))
                {
                    DrawEntityRow(Row, Rows, 0, Index);
                }
            }
        }
        SUI::EndTable();
    }
    if (Rows.IsEmpty())
    {
        SUI::TextWrapped(Editor.IsPlaying() ? "The game's world is empty." : "The edit world is empty. Add an entity with +, or press Play to run the game.", EUITone::Faint);
    }
    else if (Shown == 0)
    {
        SUI::Text("Nothing matches.", EUITone::Faint);
        SUI::SameLine();
        if (SUI::Button("Clear filters", EUIButton::Ghost))
        {
            bOnlyUnsaved = false;
            bOnlyProblems = false;
            HiddenKinds.SetNum(0);
            Search.Clear();
        }
    }

    // The foot: what shows, what is unsaved, what is selected
    const FString Foot = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", Shown, Rows.Num(), Unsaved);
    const FString Selected = Editor.GetSelection().IsValid() || !Editor.GetSelectedFolder().IsEmpty() ? FString("1 selected") : FString("none selected");
    SUI::TextInFont(Foot, EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(SUI::MeasureText(Selected, EUIFont::Small));
    SUI::TextInFont(Selected, EUIFont::Small, EUITone::Faint);
}

void SOutlinerPanel::DrawFilterMenu(const TArray<FRow>& Rows)
{
    int32 UnsavedCount = 0;
    for (const FRow& Row : Rows)
    {
        UnsavedCount += Editor.GetLevel().IsUnsaved(Row.Entity) ? 1 : 0;
    }
    SUI::SectionLabel("Show only");
    if (SUI::MenuItem(FString::Format("Unsaved changes  ({})", UnsavedCount), "", bOnlyUnsaved))
    {
        bOnlyUnsaved = !bOnlyUnsaved;
    }
    if (SUI::MenuItem(FString::Format("Has problems  ({})", Editor.GetDrawer().GetProblems().Num()), "", bOnlyProblems))
    {
        bOnlyProblems = !bOnlyProblems;
    }
    (void)SUI::MenuItem("Prefab instances  (0)", "", false, false);
    SUI::Tooltip("Prefabs come with the CLI and asset step of the roadmap");

    // The kinds that the level has, with their counts
    SUI::Separator();
    SUI::SectionLabel("Types");
    for (const FStringView Kind : {FStringView("Camera"), FStringView("Sprite"), FStringView("Entity")})
    {
        int32 Count = 0;
        for (const FRow& Row : Rows)
        {
            Count += Row.Kind == Kind ? 1 : 0;
        }
        if (Count == 0)
        {
            continue;
        }
        const int32 Found = HiddenKinds.Find(FString(Kind));
        if (SUI::MenuItem(FString::Format("{}  ({})", Kind, Count), "", Found < 0))
        {
            if (Found >= 0)
            {
                HiddenKinds.RemoveAt(Found);
            }
            else
            {
                HiddenKinds.Add(FString(Kind));
            }
        }
    }

    SUI::Separator();
    SUI::SectionLabel("View");
    if (SUI::MenuItem("Show folders", "", bShowFolders))
    {
        bShowFolders = !bShowFolders;
    }
    if (SUI::MenuItem("Show Id column", "", bShowIds))
    {
        bShowIds = !bShowIds;
    }
    if (SUI::MenuItem(bDescending ? "Sort A to Z" : "Sort Z to A"))
    {
        bDescending = !bDescending;
    }
}

void SOutlinerPanel::DrawFolderRow(FStringView Folder, int32 Count, int32& Index)
{
    SUI::TableRow();
    SUI::TableColumn();
    const bool bSelected = Editor.GetSelectedFolder() == Folder;
    if (SUI::SelectableRow(FString::Format("Folder.{}", Folder), bSelected))
    {
        Editor.SelectFolder(Folder);
    }
    SUI::TableColumn();
    const bool bFolded = FoldedFolders.Contains(FString(Folder));
    if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show what it holds" : "Fold it"))
    {
        const int32 Found = FoldedFolders.Find(FString(Folder));
        if (Found >= 0)
        {
            FoldedFolders.RemoveAt(Found);
        }
        else
        {
            FoldedFolders.Add(FString(Folder));
        }
    }
    SUI::SameLine(2.0f);
    SUI::Icon(bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, EUITone::Warning);
    SUI::SameLine(6.0f);
    SUI::Text(Folder);
    SUI::TableColumn();
    SUI::Text("Folder", EUITone::Faint);
    SUI::TableColumn();
    SUI::TextInFont(FString::Format("{}", Count), EUIFont::MonoSmall, EUITone::Dim);
    ++Index;
}

void SOutlinerPanel::DrawEntityRow(const FRow& Row, const TArray<FRow>& Rows, int32 Depth, int32& Index)
{
    if (!IsNeeded(Row, Rows) && Rows.Num() > 0)
    {
        return;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FEntity Entity = Row.Entity;
    SUI::TableRow();
    SUI::TableColumn();
    if (SUI::SelectableRow(FString::Format("Entity.{}", Entity.GetNumber()), Entity == Editor.GetSelection()))
    {
        Editor.Select(Entity);
    }

    // Visible in the viewport: an eye that hides it there, in the editor only
    const bool bHidden = Editor.IsHiddenInEditor(Entity);
    if (SUI::IconButton(bHidden ? EUIIcon::Hidden : EUIIcon::Visible, "Visible in viewport (editor only)"))
    {
        Editor.ToggleHiddenInEditor(Entity);
    }

    // The label: a fold arrow when it has children, the icon, the name, a dot when unsaved, a sign for a problem
    SUI::TableColumn();
    bool bHasChildren = false;
    for (const FRow& Child : Rows)
    {
        bHasChildren = bHasChildren || Child.Parent == Entity;
    }
    SUI::Indent(static_cast<float>(Depth) * 14.0f);
    const bool bFolded = FoldedEntities.Contains(Entity.GetNumber());
    if (bHasChildren)
    {
        if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show its children" : "Fold its children"))
        {
            const int32 Found = FoldedEntities.Find(Entity.GetNumber());
            if (Found >= 0)
            {
                FoldedEntities.RemoveAt(Found);
            }
            else
            {
                FoldedEntities.Add(Entity.GetNumber());
            }
        }
        SUI::SameLine(2.0f);
    }
    else
    {
        SUI::Indent(SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f);
    }
    SUI::Icon(Row.Kind == "Camera" ? EUIIcon::Scene : (Row.Kind == "Sprite" ? EUIIcon::Sprite : EUIIcon::Entity), Entity == Editor.GetSelection() ? EUITone::Accent : EUITone::Faint);
    SUI::SameLine(6.0f);
    SUI::Text(Entity.GetName(), bHidden ? EUITone::Faint : EUITone::Normal);
    if (!Editor.IsPlaying() && Editor.GetLevel().IsUnsaved(Entity))
    {
        SUI::SameLine(5.0f);
        SUI::Dot(Colors.Accent);
        SUI::Tooltip("Unsaved changes");
    }
    for (const FLevelProblem& Problem : Editor.GetDrawer().GetProblems())
    {
        if (Problem.Entity == Entity)
        {
            SUI::SameLine(5.0f);
            SUI::Icon(EUIIcon::Warning, EUITone::Warning);
            SUI::Tooltip(FString::Format("{} {}", Problem.Path, Problem.Message));
            break;
        }
    }
    if (!bHasChildren)
    {
        SUI::Unindent(SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f);
    }
    SUI::Unindent(static_cast<float>(Depth) * 14.0f);

    // The type and the id
    SUI::TableColumn();
    SUI::Text(Row.Kind, EUITone::Muted);
    SUI::TableColumn();
    if (bShowIds)
    {
        SUI::TextInFont(Entity.GetId().IsValid() ? Entity.GetId().ToString().Left(8) : FString("\xE2\x80\x94"), EUIFont::MonoSmall, EUITone::Faint);
    }
    ++Index;

    if (!bFolded)
    {
        for (const FRow& Child : Rows)
        {
            if (Child.Parent == Entity)
            {
                DrawEntityRow(Child, Rows, Depth + 1, Index);
            }
        }
    }
}

void SOutlinerPanel::DrawScenes()
{
    // The project's levels: the open one marked, the startup one starred; a click opens one
    MLevelDocument& Level = Editor.GetLevel();
    const TArray<FString> Levels = Level.ListLevels();
    SUI::TextInFont(FString::Format("{} {} in Content/Levels", Levels.Num(), Levels.Num() == 1 ? "level" : "levels"), EUIFont::Small, EUITone::Faint);
    for (const FString& Reference : Levels)
    {
        const bool bOpen = Reference == Level.GetReference();
        if (SUI::MenuItem(Reference, bOpen ? "open" : "", bOpen, !Editor.IsPlaying()) && !bOpen)
        {
            Editor.GetLevelDialogs().Open(Reference);
        }
    }
    if (Level.IsUntitled())
    {
        SUI::Text("The open level is not saved yet.", EUITone::Faint);
    }
    SUI::Space(4.0f);
    if (SUI::Button("New Level", EUIButton::Ghost, EUIIcon::Plus))
    {
        Editor.GetLevelDialogs().New();
    }
    SUI::SameLine();
    if (SUI::Button("Save Level As\xE2\x80\xA6", EUIButton::Ghost))
    {
        Editor.GetLevelDialogs().ShowSaveAs();
    }
}
