#include "OutlinerPanel.h"

#include "Application/Application.h"
#include "AssetCommands.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Commands.h"
#include "Editor.h"
#include "EditorDrawer.h"
#include "EditorMenus.h"
#include "FileSystem/Path.h"
#include "SceneDialogs.h"
#include "SceneDocument.h"
#include "Transactions.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "World/Prefab.h"
#include "WorldCommands.h"

// The ids of the panels
static constexpr FStringView OutlinerPanelId = "Scene.Outliner";
static constexpr FStringView ScenesPanelId = "Scene.Scenes";

SOutlinerPanel::SOutlinerPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SOutlinerPanel::Start()
{
    SUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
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
    Editor.GetCommands().Register({
        .Id = "outliner.rename",
        .Title = "Rename",
        .Category = "Entity",
        .Description = "Renames the selected entity in place, in the Outliner.",
        .Shortcut = "F2",
        .CanRun = [this]()
        { return !Editor.IsPlaying() && Editor.GetSelection().IsValid(); },
        .Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
        {
            StartRename();
            return FCommandResult{};
        },
    });
}

void SOutlinerPanel::Stop()
{
    Editor.GetCommands().Unregister("outliner.rename");
    SUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(OutlinerPanelId);
    Panels.Unregister(ScenesPanelId);
}

FStringView SOutlinerPanel::GetKind(FEntity Entity)
{
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>(); Link != nullptr && Link->Path.IsEmpty())
    {
        return "Prefab";
    }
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
    MSceneDocument& Scene = Editor.GetScene();
    const TArray<FSceneProblem>& Problems = Editor.GetDrawer().GetProblems();

    // Every entity, by label, with whether it passes the search and the filters
    TArray<FRow> Rows;
    World.Each<FNameComponent>(
        [&Rows](FEntity Entity, FNameComponent&)
        {
            // The scene's settings show in World Settings, not here
            if (!Entity.Has<FSceneSettingsComponent>())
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
        const bool bUnsaved = !Editor.IsPlaying() && Scene.IsUnsaved(Row.Entity);
        bool bProblem = false;
        for (const FSceneProblem& Problem : Problems)
        {
            bProblem = bProblem || Problem.Entity == Row.Entity;
        }
        const FString Text = FString::Format("{} {} {}", Row.Entity.GetName(), Row.Kind, Row.Entity.GetId().IsValid() ? Row.Entity.GetId().ToString() : FString());
        Row.bMatches = (Search.IsEmpty() || Text.Contains(Search, ECaseSensitivity::Insensitive)) && (!bOnlyUnsaved || bUnsaved) && (!bOnlyProblems || bProblem) && (!bOnlyPrefabs || Row.Entity.Has<FPrefabLinkComponent>()) && !HiddenKinds.Contains(FString(Row.Kind));
        Shown += Row.bMatches ? 1 : 0;
        Unsaved += bUnsaved ? 1 : 0;
    }

    // The bar: Filter with the number of filters on, the search, + for a new entity, the world. The rows reach the
    // panel's edges; the bar and the foot keep the usual margin
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    const int32 FiltersOn = (bOnlyUnsaved ? 1 : 0) + (bOnlyProblems ? 1 : 0) + (bOnlyPrefabs ? 1 : 0) + HiddenKinds.Num();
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
    SUI::SetNextWidth(SUI::GetAvailableSize().X - AddWidth - TagWidth - SUI::GetItemSpacing().X * 2.0f - Margin);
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
        if (bOnlyPrefabs && SUI::Button("Prefab Instances \xC3\x97", EUIButton::Outline))
        {
            bOnlyPrefabs = false;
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
        if (SUI::Button("Clear All", EUIButton::Ghost))
        {
            bOnlyUnsaved = false;
            bOnlyProblems = false;
            bOnlyPrefabs = false;
            HiddenKinds.SetNum(0);
            Search.Clear();
        }
    }

    SUI::Unindent(Margin / SUI::Scaled(1.0f));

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
        LastDrawnRows = MoveTemp(DrawnRows);
        DrawnRows.SetNum(0);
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

    // The menus open here, outside the table, so they keep one id whichever row opened them
    if (SUI::WasBackgroundRightClicked())
    {
        bOpenEmptyMenu = true;
    }
    if (bOpenEntityMenu || bOpenFolderMenu || bOpenEmptyMenu)
    {
        SUI::OpenPopupMenu(bOpenEntityMenu ? "Outliner.Entity" : (bOpenFolderMenu ? "Outliner.Folder" : "Outliner.Empty"));
        bOpenEntityMenu = bOpenFolderMenu = bOpenEmptyMenu = false;
    }
    if (SUI::BeginPopupMenu("Outliner.Entity"))
    {
        if (ContextEntity.IsValid())
        {
            DrawEntityMenu(ContextEntity);
        }
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu("Outliner.Folder"))
    {
        DrawFolderMenu(ContextFolder);
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu("Outliner.Empty"))
    {
        DrawEmptyMenu();
        SUI::EndPopupMenu();
    }
    if (Rows.IsEmpty())
    {
        SUI::TextWrapped(Editor.IsPlaying() ? "The game's world is empty." : "The edit world is empty. Add an entity with +, or press Play to run the game.", EUITone::Faint);
    }
    else if (Shown == 0)
    {
        SUI::Text("Nothing matches.", EUITone::Faint);
        SUI::SameLine();
        if (SUI::Button("Clear Filters", EUIButton::Ghost))
        {
            bOnlyUnsaved = false;
            bOnlyProblems = false;
            bOnlyPrefabs = false;
            HiddenKinds.SetNum(0);
            Search.Clear();
        }
    }

    // The foot: what shows, what is unsaved, what is selected
    const FString Foot = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", Shown, Rows.Num(), Unsaved);
    const int32 SelectedCount = Editor.GetSelectedEntities().Num();
    const FString Selected = SelectedCount > 0 ? FString::Format("{} selected", SelectedCount) : (!Editor.GetSelectedFolder().IsEmpty() ? FString("1 selected") : FString("none selected"));
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    SUI::TextInFont(Foot, EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(SUI::MeasureText(Selected, EUIFont::Small) + Margin);
    SUI::TextInFont(Selected, EUIFont::Small, EUITone::Faint);
    SUI::Unindent(Margin / SUI::Scaled(1.0f));
}

void SOutlinerPanel::DrawFilterMenu(const TArray<FRow>& Rows)
{
    int32 UnsavedCount = 0;
    for (const FRow& Row : Rows)
    {
        UnsavedCount += Editor.GetScene().IsUnsaved(Row.Entity) ? 1 : 0;
    }
    SUI::SectionLabel("Show only");
    if (SUI::MenuItem(FString::Format("Unsaved Changes  ({})", UnsavedCount), "", bOnlyUnsaved))
    {
        bOnlyUnsaved = !bOnlyUnsaved;
    }
    if (SUI::MenuItem(FString::Format("Has Problems  ({})", Editor.GetDrawer().GetProblems().Num()), "", bOnlyProblems))
    {
        bOnlyProblems = !bOnlyProblems;
    }
    int32 PrefabCount = 0;
    for (const FRow& Row : Rows)
    {
        PrefabCount += Row.Kind == "Prefab" ? 1 : 0;
    }
    if (SUI::MenuItem(FString::Format("Prefab Instances  ({})", PrefabCount), "", bOnlyPrefabs))
    {
        bOnlyPrefabs = !bOnlyPrefabs;
    }

    // The kinds that the scene has, with their counts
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
    if (SUI::MenuItem("Show Folders", "", bShowFolders))
    {
        bShowFolders = !bShowFolders;
    }
    if (SUI::MenuItem("Show Id Column", "", bShowIds))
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
    if (SUI::WasRightClicked())
    {
        Editor.SelectFolder(Folder);
        ContextFolder = FString(Folder);
        bOpenFolderMenu = true;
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
    const FEntity Entity = Row.Entity;
    SUI::TableRow();
    SUI::TableColumn();
    // A click selects the entity alone; with Ctrl it joins or leaves the selection; with Shift, the rows from the primary one to it
    DrawnRows.Add(Entity);
    if (SUI::SelectableRow(FString::Format("Entity.{}", Entity.GetNumber()), Editor.IsSelected(Entity)))
    {
        if (SUI::IsCtrlDown())
        {
            Editor.ToggleSelected(Entity);
        }
        else if (SUI::IsShiftDown() && Editor.GetSelection().IsValid())
        {
            const int32 From = LastDrawnRows.Find(Editor.GetSelection());
            const int32 To = LastDrawnRows.Find(Entity);
            TArray<FEntity> Range;
            if (From != IndexNone && To != IndexNone)
            {
                for (int32 Shown = FMath::Min(From, To); Shown <= FMath::Max(From, To); ++Shown)
                {
                    if (LastDrawnRows[Shown] != Entity)
                    {
                        Range.Add(LastDrawnRows[Shown]);
                    }
                }
            }
            Range.Add(Entity);
            Editor.SelectMany(Range);
        }
        else
        {
            Editor.Select(Entity);
        }
    }
    if (SUI::WasRightClicked())
    {
        // A right click keeps a selection the row is part of, so the menu acts on all of it
        if (!Editor.IsSelected(Entity))
        {
            Editor.Select(Entity);
        }
        ContextEntity = Entity;
        bOpenEntityMenu = true;
    }
    if (!Editor.IsPlaying() && Editor.GetScene().IsUnsaved(Entity))
    {
        SUI::MarkRowChanged();
    }

    // Visible in the viewport: an eye that hides it there, in the editor only
    const bool bHidden = Editor.IsHiddenInEditor(Entity);
    if (SUI::IconButton(bHidden ? EUIIcon::Hidden : EUIIcon::Visible, "Visible in viewport (editor only)"))
    {
        Editor.ToggleHiddenInEditor(Entity);
    }

    // The label: a fold arrow when it has children, the icon, the name, a sign for a problem; an unsaved row has the changed mark at its left edge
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
    const EUIIcon KindIcon = Row.Kind == "Prefab" ? EUIIcon::Prefab : (Row.Kind == "Camera" ? EUIIcon::Scene : (Row.Kind == "Sprite" ? EUIIcon::Sprite : EUIIcon::Entity));
    SUI::Icon(KindIcon, Editor.IsSelected(Entity) ? EUITone::Accent : (Entity.Has<FPrefabLinkComponent>() ? EUITone::Prefab : EUITone::Faint));
    SUI::SameLine(6.0f);
    if (Renaming == Entity)
    {
        DrawRenameField(Entity);
    }
    else
    {
        SUI::Text(Entity.GetName(), bHidden ? EUITone::Faint : EUITone::Normal);
    }
    for (const FSceneProblem& Problem : Editor.GetDrawer().GetProblems())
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
    // The project's scenes: the open one marked, the startup one starred; a click opens one
    MSceneDocument& Scene = Editor.GetScene();
    const TArray<FString> Scenes = Scene.ListScenes();
    SUI::TextInFont(FString::Format("{} {} in Content/Scenes", Scenes.Num(), Scenes.Num() == 1 ? "scene" : "scenes"), EUIFont::Small, EUITone::Faint);
    for (const FString& Reference : Scenes)
    {
        const bool bOpen = Reference == Scene.GetReference();
        if (SUI::MenuItem(Reference, bOpen ? "open" : "", bOpen, !Editor.IsPlaying()) && !bOpen)
        {
            Editor.GetSceneDialogs().Open(Reference);
        }
    }
    if (Scene.IsUntitled())
    {
        SUI::Text("The open scene is not saved yet.", EUITone::Faint);
    }
    SUI::Space(4.0f);
    if (SUI::Button("New Scene", EUIButton::Ghost, EUIIcon::Plus))
    {
        Editor.GetSceneDialogs().New();
    }
    SUI::SameLine();
    if (SUI::Button("Save Scene as\xE2\x80\xA6", EUIButton::Ghost))
    {
        Editor.GetSceneDialogs().ShowSaveAs();
    }
}

void SOutlinerPanel::StartRename()
{
    Renaming = Editor.GetSelection();
    RenameDraft = FString(Renaming.IsValid() ? Renaming.GetName() : FStringView());
    bRenameFocus = Renaming.IsValid();
}

void SOutlinerPanel::DrawRenameField(FEntity Entity)
{
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    const EUIFieldEvent Event = SUI::RenameField(FString::Format("Rename.{}", Entity.GetNumber()), RenameDraft, bRenameFocus);
    bRenameFocus = false;
    if (Event == EUIFieldEvent::None)
    {
        return;
    }
    Renaming = FEntity();
    if (Event == EUIFieldEvent::Submitted && !RenameDraft.IsEmpty() && RenameDraft != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename", FCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("name", RenameDraft));
    }
}

void SOutlinerPanel::DrawEntityMenu(FEntity Entity)
{
    // What the menu is about, then the main actions, editing, creating, viewing, and the delete last
    // With several selected and the row among them, the menu acts on all of them
    const FString Reference = FWorldCommands::GetReference(Entity);
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const bool bMany = Selected.Num() > 1 && Editor.IsSelected(Entity);
    TArray<FString> References;
    for (const FEntity Member : bMany ? Selected : TArray<FEntity>{Entity})
    {
        References.Add(FWorldCommands::GetReference(Member));
    }
    const FString Targets = FString::Join(References, ",");
    SEditorMenus::Header(bMany ? FString::Format("{} selected", Selected.Num()) : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), GetKind(Entity)));
    if (!bMany)
    {
        SEditorMenus::Command(Editor, "outliner.rename");
    }
    SEditorMenus::Command(Editor, "entity.duplicate", bMany ? FCommandArguments() : FCommandArguments().Set("entity", Reference), "Duplicate");
    SEditorMenus::Command(Editor, "edit.copy", FCommandArguments().Set("entities", Targets));
    if (SUI::GetClipboard().StartsWith("# Moon entities"))
    {
        SEditorMenus::Command(Editor, "edit.paste", FCommandArguments().Set("parent", Reference), "Paste as Child");
    }
    else
    {
        SEditorMenus::Unavailable("Paste as Child", "The clipboard holds no entities: copy some first", "Ctrl V");
    }

    SUI::Separator();
    if (SUI::BeginMenu("Create Child", !Editor.IsPlaying()))
    {
        const FString Empty[] = {FString::Format("entity.create --parent={}", Reference)};
        SEditorMenus::Commands(Editor, "entity.create", "Empty Entity", Empty);
        const FString Sprite[] = {FString::Format("entity.create --parent={} --name=Sprite", Reference), FString("component.add --component=Sprite")};
        SEditorMenus::Commands(Editor, "entity.create", "Sprite", Sprite);
        if (SUI::BeginMenu("From Prefab"))
        {
            SEditorMenus::PrefabList(Editor, FString::Format("--parent={}", Reference));
            SUI::EndMenu();
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Move to Folder", !Editor.IsPlaying()))
    {
        DrawMoveMenu(Entity);
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Prefab"))
    {
        if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
        {
            SEditorMenus::Command(Editor, "content.browse", FCommandArguments().Set("asset", Link->Prefab.ToString()), "Select Prefab Asset");
            SEditorMenus::Command(Editor, "prefab.revert", FCommandArguments().Set("entity", Reference), "Revert Overrides");
            if (!Editor.GetApplication().GetPrefabs().IsScene(Link->Prefab))
            {
                SEditorMenus::Command(Editor, "prefab.apply", FCommandArguments().Set("entity", Reference));
            }
            SEditorMenus::Command(Editor, "prefab.unpack", FCommandArguments().Set("entity", Reference), "Unpack");
        }
        else
        {
            SEditorMenus::Command(Editor, "prefab.create", FCommandArguments().Set("entity", Reference), "Make Prefab from This");
            const FStringView Why = "This entity is not part of a prefab instance";
            SEditorMenus::Unavailable("Revert Overrides", Why);
            SEditorMenus::Unavailable("Apply Overrides to Prefab", Why);
            SEditorMenus::Unavailable("Unpack", Why);
        }
        SUI::EndMenu();
    }

    SUI::Separator();
    SEditorMenus::Command(Editor, "view.focus", {}, "Focus in Viewport");
    SEditorMenus::Command(Editor, "entity.references", FCommandArguments().Set("entity", Reference));
    SEditorMenus::Command(Editor, "entity.setActive", FCommandArguments().Set("entity", Reference).Set("active", Entity.IsActiveSelf() ? "false" : "true"), Entity.IsActiveSelf() ? "Switch Off" : "Switch On");

    SUI::Separator();
    SEditorMenus::Command(Editor, "entity.delete", FCommandArguments().Set("entities", Targets), "Delete", EUITone::Error);
}

void SOutlinerPanel::DrawMoveMenu(FEntity Entity)
{
    // The folders the scene has, out of its folder, or a new one; for every selected entity when the row is one of them
    TArray<FString> References;
    for (const FEntity Member : Editor.IsSelected(Entity) ? Editor.GetSelectedEntities() : TArray<FEntity>{Entity})
    {
        References.Add(FWorldCommands::GetReference(Member));
    }
    const FString Reference = FString::Join(References, ",");
    TArray<FString> Folders;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Folders](FEntity Other, FNameComponent&)
        {
            if (!Other.GetFolder().IsEmpty())
            {
                Folders.AddUnique(FString(Other.GetFolder()));
            }
        });
    Folders.Sort();
    for (const FString& Folder : Folders)
    {
        if (Folder != Entity.GetFolder())
        {
            SEditorMenus::Command(Editor, "entity.move", FCommandArguments().Set("entities", Reference).Set("folder", Folder), Folder);
        }
    }
    if (!Entity.GetFolder().IsEmpty())
    {
        SEditorMenus::Command(Editor, "entity.move", FCommandArguments().Set("entities", Reference), "Out of Its Folder");
    }
    if (Entity.GetParent().IsValid())
    {
        SUI::TextInFont("A child stays under its parent; only roots show in folders.", EUIFont::Small, EUITone::Faint);
    }
    SUI::Separator();
    SUI::TextInFont("New folder", EUIFont::Small, EUITone::Faint);
    SUI::SetNextWidth(SUI::Scaled(140.0f));
    (void)SUI::TextField("NewFolder", NewFolder, "Enemies");
    SUI::SameLine();
    if (SUI::Button("Move", EUIButton::Primary) && !NewFolder.IsEmpty())
    {
        (void)Editor.RunCommand("entity.move", FCommandArguments().Set("entities", Reference).Set("folder", NewFolder));
        NewFolder.Clear();
        SUI::ClosePopup();
    }
}

void SOutlinerPanel::DrawFolderMenu(FStringView Folder)
{
    SEditorMenus::Header(FString::Format("Folder \xC2\xB7 {}", Folder));
    TArray<FString> Members;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Members, Folder](FEntity Entity, FNameComponent&)
        {
            if (Entity.GetFolder() == Folder)
            {
                Members.Add(FWorldCommands::GetReference(Entity));
            }
        });
    if (SUI::MenuItem("Rename Folder\xE2\x80\xA6"))
    {
        Editor.SelectFolder(Folder);
        (void)Editor.RunCommand("panel.show", FCommandArguments().Set("panel", "Scene.Details"));
    }
    SUI::Tooltip("Details shows the folder's name, which renames it for every entity in it");
    const bool bFolded = FoldedFolders.Contains(FString(Folder));
    if (SUI::MenuItem(bFolded ? "Unfold" : "Fold"))
    {
        if (bFolded)
        {
            FoldedFolders.RemoveAt(FoldedFolders.Find(FString(Folder)));
        }
        else
        {
            FoldedFolders.Add(FString(Folder));
        }
    }
    SUI::Separator();
    SEditorMenus::Command(Editor, "entity.move", FCommandArguments().Set("entities", FString::Join(Members, ",")), "Remove Folder, Keep Entities", EUITone::Error);
}

void SOutlinerPanel::DrawEmptyMenu()
{
    SEditorMenus::Header("Outliner");
    SEditorMenus::Command(Editor, "entity.create", {}, "Create Entity");
    const FString Sprite[] = {FString("entity.create --name=Sprite"), FString("component.add --component=Sprite")};
    SEditorMenus::Commands(Editor, "entity.create", "Create Sprite", Sprite);
    if (SUI::GetClipboard().StartsWith("# Moon entities"))
    {
        SEditorMenus::Command(Editor, "edit.paste");
    }
    else
    {
        SEditorMenus::Unavailable("Paste", "The clipboard holds no entities: copy some first", "Ctrl V");
    }
    SUI::Separator();
    if (SUI::MenuItem("Show Folders", "", bShowFolders))
    {
        bShowFolders = !bShowFolders;
    }
    if (SUI::MenuItem("Unfold All"))
    {
        FoldedEntities.SetNum(0);
        FoldedFolders.SetNum(0);
    }
}
