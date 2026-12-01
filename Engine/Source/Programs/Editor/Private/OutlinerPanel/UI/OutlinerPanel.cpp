#include "OutlinerPanel/UI/OutlinerPanel.h"

#include "OutlinerPanel/Library/Outliner.h"

#include "Application/Application.h"
#include "AssetCommands.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Commands.h"
#include "Editor.h"
#include "Common/UI/EditorMenus.h"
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
            FOutliner::StartRename(Data, Editor);
            return FCommandResult{};
        },
    });
}

void SOutlinerPanel::Stop()
{
    Editor.GetCommands().Unregister("outliner.rename");
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(OutlinerPanelId);
    Panels.Unregister(ScenesPanelId);
}

void SOutlinerPanel::Draw()
{
    // The list, gathered from the shown world through the library
    const FOutlinerList List = FOutliner::GatherList(Data, Editor);
    const TArray<FOutlinerRow>& Rows = List.Rows;

    // The bar: Filter with the number of filters on, the search, + for a new entity, the world. The rows reach the
    // panel's edges; the bar and the foot keep the usual margin
    const float Margin = SUI::GetPanelMargin();
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    const int32 FiltersOn = FOutliner::CountFilters(Data);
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
    FString Search = FOutliner::GetSearch(Data);
    if (SUI::SearchBox("Search", Search, "Search name, type or id"))
    {
        FOutliner::SetSearch(Data, Search);
    }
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
        struct FChip
        {
            EOutlinerOnly Only;
            FStringView Label;
        };
        static constexpr FChip Chips[] = {{EOutlinerOnly::Unsaved, "Unsaved \xC3\x97"}, {EOutlinerOnly::Problems, "Problems \xC3\x97"}, {EOutlinerOnly::Prefabs, "Prefab Instances \xC3\x97"}};
        for (const FChip& Chip : Chips)
        {
            if (FOutliner::IsOnly(Data, Chip.Only))
            {
                if (SUI::Button(Chip.Label, EUIButton::Outline))
                {
                    FOutliner::ToggleOnly(Data, Chip.Only);
                }
                SUI::SameLine(4.0f);
            }
        }
        const TArray<FString> HiddenKinds = FOutliner::GetHiddenKinds(Data);
        for (const FString& Kind : HiddenKinds)
        {
            if (SUI::Button(FString::Format("No {} \xC3\x97", Kind), EUIButton::Outline))
            {
                FOutliner::ToggleKind(Data, Kind);
            }
            SUI::SameLine(4.0f);
        }
        if (SUI::Button("Clear All", EUIButton::Ghost))
        {
            FOutliner::ClearFilters(Data);
        }
    }

    SUI::Unindent(Margin / SUI::Scaled(1.0f));

    // The table: visibility, label, type, id
    const float FootHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(10.0f);
    const FUIColumn Columns[] = {
        {.Label = "", .Width = 22.0f},
        {.Label = FOutliner::IsDescending(Data) ? FStringView("Label \xE2\x96\xBC") : FStringView("Label \xE2\x96\xB2"), .Width = 0.0f},
        {.Label = "Type", .Width = 70.0f},
        {.Label = "Id", .Width = FOutliner::AreIdsShown(Data) ? 66.0f : 1.0f},
    };
    if (SUI::BeginTable("Entities", Columns, SUI::GetAvailableSize().Y - FootHeight, true))
    {
        FOutliner::BeginRows(Data);
        if (FOutliner::IsFiltered(Data))
        {
            // A search or a filter shows the matching entities in one flat list
            for (const FOutlinerRow& Row : Rows)
            {
                if (Row.bMatches)
                {
                    DrawEntityRow({.Entity = Row.Entity, .Parent = FEntity(), .Kind = Row.Kind, .bMatches = true}, {}, 0);
                }
            }
        }
        else
        {
            // Folders first, with their roots; then the roots outside any folder, each with its children below
            for (const FString& Folder : List.Folders)
            {
                DrawFolderRow(Folder, FOutliner::CountRootsIn(Folder, Rows));
                if (!FOutliner::IsFolded(Data, FStringView(Folder)))
                {
                    for (const FOutlinerRow& Row : Rows)
                    {
                        if (!Row.Parent.IsValid() && Row.Entity.GetFolder() == Folder)
                        {
                            DrawEntityRow(Row, Rows, 1);
                        }
                    }
                }
            }
            for (const FOutlinerRow& Row : Rows)
            {
                if (!Row.Parent.IsValid() && (!FOutliner::AreFoldersShown(Data) || Row.Entity.GetFolder().IsEmpty()))
                {
                    DrawEntityRow(Row, Rows, 0);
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
    else if (List.Shown == 0)
    {
        SUI::Text("Nothing matches.", EUITone::Faint);
        SUI::SameLine();
        if (SUI::Button("Clear Filters", EUIButton::Ghost))
        {
            FOutliner::ClearFilters(Data);
        }
    }

    // The foot: what shows, what is unsaved, what is selected
    const FString Foot = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", List.Shown, Rows.Num(), List.Unsaved);
    const int32 SelectedCount = Editor.GetSelectedEntities().Num();
    const FString Selected = SelectedCount > 0 ? FString::Format("{} selected", SelectedCount) : (!Editor.GetSelectedFolder().IsEmpty() ? FString("1 selected") : FString("none selected"));
    SUI::Indent(Margin / SUI::Scaled(1.0f));
    SUI::TextInFont(Foot, EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(SUI::MeasureText(Selected, EUIFont::Small) + Margin);
    SUI::TextInFont(Selected, EUIFont::Small, EUITone::Faint);
    SUI::Unindent(Margin / SUI::Scaled(1.0f));
}

void SOutlinerPanel::DrawFilterMenu(const TArray<FOutlinerRow>& Rows)
{
    int32 UnsavedCount = 0;
    for (const FOutlinerRow& Row : Rows)
    {
        UnsavedCount += Editor.GetScene().IsUnsaved(Row.Entity) ? 1 : 0;
    }
    SUI::SectionLabel("Show only");
    if (SUI::MenuItem(FString::Format("Unsaved Changes  ({})", UnsavedCount), "", FOutliner::IsOnly(Data, EOutlinerOnly::Unsaved)))
    {
        FOutliner::ToggleOnly(Data, EOutlinerOnly::Unsaved);
    }
    if (SUI::MenuItem(FString::Format("Has Problems  ({})", Editor.GetProblems().Num()), "", FOutliner::IsOnly(Data, EOutlinerOnly::Problems)))
    {
        FOutliner::ToggleOnly(Data, EOutlinerOnly::Problems);
    }
    if (SUI::MenuItem(FString::Format("Prefab Instances  ({})", FOutliner::CountKind("Prefab", Rows)), "", FOutliner::IsOnly(Data, EOutlinerOnly::Prefabs)))
    {
        FOutliner::ToggleOnly(Data, EOutlinerOnly::Prefabs);
    }

    // The kinds that the scene has, with their counts
    SUI::Separator();
    SUI::SectionLabel("Types");
    for (const FStringView Kind : {FStringView("Camera"), FStringView("Sprite"), FStringView("Entity")})
    {
        const int32 Count = FOutliner::CountKind(Kind, Rows);
        if (Count > 0 && SUI::MenuItem(FString::Format("{}  ({})", Kind, Count), "", !FOutliner::GetHiddenKinds(Data).Contains(FString(Kind))))
        {
            FOutliner::ToggleKind(Data, Kind);
        }
    }

    SUI::Separator();
    SUI::SectionLabel("View");
    if (SUI::MenuItem("Show Folders", "", FOutliner::AreFoldersShown(Data)))
    {
        FOutliner::ToggleFolders(Data);
    }
    if (SUI::MenuItem("Show Id Column", "", FOutliner::AreIdsShown(Data)))
    {
        FOutliner::ToggleIds(Data);
    }
    if (SUI::MenuItem(FOutliner::IsDescending(Data) ? "Sort A to Z" : "Sort Z to A"))
    {
        FOutliner::ToggleSort(Data);
    }
}

void SOutlinerPanel::DrawFolderRow(FStringView Folder, int32 Count)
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
    const bool bFolded = FOutliner::IsFolded(Data, Folder);
    if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show what it holds" : "Fold it"))
    {
        FOutliner::ToggleFolded(Data, Folder);
    }
    SUI::SameLine(2.0f);
    SUI::Icon(bFolded ? EUIIcon::Folder : EUIIcon::FolderOpen, EUITone::Warning);
    SUI::SameLine(6.0f);
    SUI::Text(Folder);
    SUI::TableColumn();
    SUI::Text("Folder", EUITone::Faint);
    SUI::TableColumn();
    SUI::TextInFont(FString::Format("{}", Count), EUIFont::MonoSmall, EUITone::Dim);
}

void SOutlinerPanel::DrawEntityRow(const FOutlinerRow& Row, const TArray<FOutlinerRow>& Rows, int32 Depth)
{
    if (!FOutliner::IsNeeded(Row, Rows) && Rows.Num() > 0)
    {
        return;
    }
    const FEntity Entity = Row.Entity;
    SUI::TableRow();
    SUI::TableColumn();
    // A click selects the entity alone; with Ctrl it joins or leaves the selection; with Shift, the rows from the primary one to it
    FOutliner::AddRow(Data, Entity);
    if (SUI::SelectableRow(FString::Format("Entity.{}", Entity.GetNumber()), Editor.IsSelected(Entity)))
    {
        FOutliner::Click(Data, Editor, Entity, SUI::IsCtrlDown(), SUI::IsShiftDown());
    }
    if (SUI::WasRightClicked())
    {
        FOutliner::RightClick(Editor, Entity);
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
    const bool bHasChildren = FOutliner::HasChildren(Entity, Rows);
    SUI::IndentGuides(Depth, 14.0f);
    SUI::Indent(static_cast<float>(Depth) * 14.0f);
    const bool bFolded = FOutliner::IsFolded(Data, Entity);
    if (bHasChildren)
    {
        if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show its children" : "Fold its children"))
        {
            FOutliner::ToggleFolded(Data, Entity);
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
    if (FOutliner::IsRenaming(Data, Entity))
    {
        DrawRenameField(Entity);
    }
    else
    {
        SUI::Text(Entity.GetName(), bHidden ? EUITone::Faint : EUITone::Normal);
    }
    for (const FSceneProblem& Problem : Editor.GetProblems())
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
    if (FOutliner::AreIdsShown(Data))
    {
        SUI::TextInFont(Entity.GetId().IsValid() ? Entity.GetId().ToString().Left(8) : FString("\xE2\x80\x94"), EUIFont::MonoSmall, EUITone::Faint);
    }

    if (!bFolded)
    {
        for (const FOutlinerRow& Child : Rows)
        {
            if (Child.Parent == Entity)
            {
                DrawEntityRow(Child, Rows, Depth + 1);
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

void SOutlinerPanel::DrawRenameField(FEntity Entity)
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

void SOutlinerPanel::DrawEntityMenu(FEntity Entity)
{
    // What the menu is about, then the main actions, editing, creating, viewing, and the delete last
    // With several selected and the row among them, the menu acts on all of them
    const FString Reference = FWorldCommands::GetReference(Entity);
    const TArray<FEntity> Targeted = FOutliner::GetMenuTargets(Editor, Entity);
    const bool bMany = Targeted.Num() > 1;
    const FString Targets = FOutliner::JoinReferences(Targeted);
    SEditorMenus::Header(bMany ? FString::Format("{} selected", Targeted.Num()) : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), FOutliner::GetKind(Entity)));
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
    const TArray<FEntity> Targeted = Editor.IsSelected(Entity) ? Editor.GetSelectedEntities() : TArray<FEntity>{Entity};
    const FString Reference = FOutliner::JoinReferences(Targeted);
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
    FString NewFolder = FOutliner::GetNewFolder(Data);
    if (SUI::TextField("NewFolder", NewFolder, "Enemies"))
    {
        FOutliner::SetNewFolder(Data, NewFolder);
    }
    SUI::SameLine();
    if (SUI::Button("Move", EUIButton::Primary) && FOutliner::MoveToNewFolder(Data, Editor, Targeted))
    {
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
    if (SUI::MenuItem(FOutliner::IsFolded(Data, Folder) ? "Unfold" : "Fold"))
    {
        FOutliner::ToggleFolded(Data, Folder);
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
    if (SUI::MenuItem("Show Folders", "", FOutliner::AreFoldersShown(Data)))
    {
        FOutliner::ToggleFolders(Data);
    }
    if (SUI::MenuItem("Unfold All"))
    {
        FOutliner::UnfoldAll(Data);
    }
}
