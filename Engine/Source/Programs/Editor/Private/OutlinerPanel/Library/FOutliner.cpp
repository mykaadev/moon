#include "OutlinerPanel/Library/FOutliner.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Commands/Library/FWorldCommands.h"

void FOutliner::RegisterCommands(FOutlinerData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "outliner.rename",
        .Title = "Rename",
        .Category = "Entity",
        .Description = "Renames the selected entity in place, in the Outliner.",
        .Shortcut = "F2",
        .CanRun = [&Editor]()
        { return CanRename(Editor); },
        .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
        {
            StartRename(Data, Editor);
            return FCommandResult{};
        },
    });
}

void FOutliner::UnregisterCommands(MEditor& Editor)
{
    Editor.GetCommands().Unregister("outliner.rename");
}

FOutlinerList FOutliner::GatherList(const FOutlinerData& Data, MEditor& Editor)
{
    // Every entity, by label, with whether it passes the search and the filters
    FOutlinerList List;
    TArray<FString> SortNames;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&List, &SortNames](MEntity Entity, const FNameComponent& Name)
        {
            // The scene's settings show in World Settings, not here, and generated entities nowhere
            if (!Entity.Has<FSceneSettingsComponent>() && !Entity.Has<FGeneratedComponent>())
            {
                List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = GetKind(Entity), .bMatches = true});
                SortNames.Add(Name.Name.ToLower());
            }
        });

    // Sorted through their places, so each name is lowered once
    TArray<int32> Order;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        Order.Add(Index);
    }
    Order.Sort(
        [&Data, &List, &SortNames](int32 Left, int32 Right)
        {
            if (SortNames[Left] != SortNames[Right])
            {
                return Data.bDescending ? SortNames[Left] > SortNames[Right] : SortNames[Left] < SortNames[Right];
            }
            return List.Rows[Left].Entity.GetNumber() < List.Rows[Right].Entity.GetNumber();
        });
    TArray<FOutlinerRow> Sorted;
    for (const int32 Index : Order)
    {
        Sorted.Add(MoveTemp(List.Rows[Index]));
    }
    List.Rows = MoveTemp(Sorted);

    // Each row's problem, unsaved state and match, and the place of each row by number
    TMap<uint32, FString> Problems;
    for (const FSceneProblem& Problem : Editor.GetProblems())
    {
        if (Problem.Entity.IsValid() && Problems.Find(Problem.Entity.GetNumber()) == nullptr)
        {
            Problems.Add(Problem.Entity.GetNumber(), FString::Format("{} {}", Problem.Path, Problem.Message));
        }
    }
    TMap<uint32, int32> Places;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        FOutlinerRow& Row = List.Rows[Index];
        Places.Add(Row.Entity.GetNumber(), Index);
        Row.bUnsaved = !Editor.IsPlaying() && Editor.GetActiveFile().IsUnsaved(Row.Entity);
        if (const FString* const Problem = Problems.Find(Row.Entity.GetNumber()))
        {
            Row.Problem = *Problem;
        }
        const FString Text = FString::Format("{} {} {}", Row.Entity.GetName(), Row.Kind, Row.Entity.GetId().IsValid() ? Row.Entity.GetId().ToString() : FString());
        Row.bMatches = (Data.Search.IsEmpty() || Text.Contains(Data.Search, ECaseSensitivity::Insensitive)) && (!Data.bOnlyUnsaved || Row.bUnsaved) && (!Data.bOnlyProblems || !Row.Problem.IsEmpty())
                       && (!Data.bOnlyPrefabs || Row.Entity.Has<FPrefabLinkComponent>()) && !Data.HiddenKinds.Contains(FString(Row.Kind));
        List.Shown += Row.bMatches ? 1 : 0;
        List.Unsaved += Row.bUnsaved ? 1 : 0;
    }

    // The children of each row, and the rows needed to reach a match, marked up from each match
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        FOutlinerRow& Row = List.Rows[Index];
        if (Row.Parent.IsValid())
        {
            List.Children.FindOrAdd(Row.Parent.GetNumber()).Add(Index);
        }
        for (int32 Up = Index; Up != IndexNone && Row.bMatches && !List.Rows[Up].bNeeded;)
        {
            List.Rows[Up].bNeeded = true;
            const MEntity Parent = List.Rows[Up].Parent;
            const int32* const Place = Parent.IsValid() ? Places.Find(Parent.GetNumber()) : nullptr;
            Up = Place != nullptr ? *Place : IndexNone;
        }
    }

    // The folders of the roots, when they group the list
    if (Data.bShowFolders && !HasFilters(Data) && Data.Search.IsEmpty())
    {
        for (const FOutlinerRow& Row : List.Rows)
        {
            const FString Folder(Row.Entity.GetFolder());
            if (!Row.Parent.IsValid() && !Folder.IsEmpty())
            {
                List.Folders.AddUnique(Folder);
            }
        }
        List.Folders.Sort();
    }
    return List;
}

// The steps of building lines, which need the list and the editor at every level of the tree
class FOutlinerLines final
{
public: // Functions
    FOutlinerLines() = delete;

    /** Adds the line of Row, Depth steps in, then its children's unless folded; bTree false for a flat list */
    static void Add(TArray<FOutlinerLine>& Lines, FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, const FOutlinerList& List, int32 Depth, bool bTree)
    {
        if (bTree ? !Row.bNeeded : !Row.bMatches)
        {
            return;
        }
        const TArray<int32>* const Children = bTree ? List.Children.Find(Row.Entity.GetNumber()) : nullptr;
        FOutlinerLine Line{.bFolder = false, .Depth = Depth};
        Line.Entity = Describe(Data, Editor, Row, Children != nullptr);
        Data.RowOrder.Add(Row.Entity);
        const bool bFolded = Line.Entity.bFolded;
        Lines.Add(MoveTemp(Line));
        if (!bTree || bFolded)
        {
            return;
        }
        for (const int32 Child : Children != nullptr ? *Children : TArray<int32>())
        {
            Add(Lines, Data, Editor, List.Rows[Child], List, Depth + 1, true);
        }
    }

    /** How the panel draws Row */
    [[nodiscard]] static FOutlinerEntityView Describe(const FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, bool bHasChildren)
    {
        const MEntity Entity = Row.Entity;
        FOutlinerEntityView View{.Entity = Entity, .Name = FString(Entity.GetName()), .Kind = Row.Kind};
        View.Icon = Row.Kind == "Prefab" ? EUIIcon::Prefab : (Row.Kind == "Camera" ? EUIIcon::Scene : (Row.Kind == "Sprite" ? EUIIcon::Sprite : EUIIcon::Entity));
        View.bSelected = Editor.IsSelected(Entity);
        View.IconTone = View.bSelected ? EUITone::Accent : (Entity.Has<FPrefabLinkComponent>() ? EUITone::Prefab : EUITone::Faint);
        View.bHidden = Editor.IsHiddenInEditor(Entity);
        View.NameTone = View.bHidden ? EUITone::Faint : EUITone::Normal;
        View.bUnsaved = Row.bUnsaved;
        View.bHasChildren = bHasChildren;
        View.bFolded = Data.FoldedEntities.Contains(Entity.GetNumber());
        View.bRenaming = Data.Renaming == Entity;
        View.Problem = Row.Problem;
        View.IdText = Data.bShowIds ? (Entity.GetId().IsValid() ? Entity.GetId().ToString().Left(8) : FString("\xE2\x80\x94")) : FString();
        return View;
    }
};

TArray<FOutlinerLine> FOutliner::BuildLines(FOutlinerData& Data, MEditor& Editor, const FOutlinerList& List)
{
    TArray<FOutlinerLine> Lines;
    Data.RowOrder.SetNum(0);
    if (HasFilters(Data) || !Data.Search.IsEmpty())
    {
        // A search or a filter shows the matching entities in one flat list
        for (const FOutlinerRow& Row : List.Rows)
        {
            FOutlinerLines::Add(Lines, Data, Editor, Row, List, 0, false);
        }
        return Lines;
    }

    // Folders first, with their roots; then the roots outside any folder, each with its children below
    TMap<FString, TArray<int32>> FolderRoots;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        if (!List.Rows[Index].Parent.IsValid() && !List.Rows[Index].Entity.GetFolder().IsEmpty())
        {
            FolderRoots.FindOrAdd(FString(List.Rows[Index].Entity.GetFolder())).Add(Index);
        }
    }
    for (const FString& Folder : List.Folders)
    {
        const TArray<int32>* const Roots = FolderRoots.Find(Folder);
        FOutlinerLine Line{.bFolder = true, .Depth = 0};
        Line.Folder = {.Folder = Folder, .Count = Roots != nullptr ? Roots->Num() : 0, .bSelected = Editor.GetSelectedFolder() == Folder, .bFolded = Data.FoldedFolders.Contains(Folder)};
        const bool bFolded = Line.Folder.bFolded;
        Lines.Add(MoveTemp(Line));
        if (bFolded || Roots == nullptr)
        {
            continue;
        }
        for (const int32 Root : *Roots)
        {
            FOutlinerLines::Add(Lines, Data, Editor, List.Rows[Root], List, 1, true);
        }
    }
    for (const FOutlinerRow& Row : List.Rows)
    {
        if (!Row.Parent.IsValid() && (!Data.bShowFolders || Row.Entity.GetFolder().IsEmpty()))
        {
            FOutlinerLines::Add(Lines, Data, Editor, Row, List, 0, true);
        }
    }
    return Lines;
}

FStringView FOutliner::GetKind(MEntity Entity)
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

FString FOutliner::GetEmptyMessage(MEditor& Editor, const FOutlinerList& List)
{
    if (!List.Rows.IsEmpty())
    {
        return {};
    }
    return FString(Editor.IsPlaying() ? FStringView("The game's world is empty.") : FStringView("The edit world is empty. Add an entity with +, or press Play to run the game."));
}

FOutliner::FFoot FOutliner::DescribeFoot(MEditor& Editor, const FOutlinerList& List)
{
    const int32 Selected = Editor.GetSelectedEntities().Num();
    return {
        .Left = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", List.Shown, List.Rows.Num(), List.Unsaved),
        .Right = Selected > 0 ? FString::Format("{} selected", Selected) : (!Editor.GetSelectedFolder().IsEmpty() ? FString("1 selected") : FString("none selected")),
    };
}

FString FOutliner::GetFilterLabel(const FOutlinerData& Data)
{
    const int32 On = (Data.bOnlyUnsaved ? 1 : 0) + (Data.bOnlyProblems ? 1 : 0) + (Data.bOnlyPrefabs ? 1 : 0) + Data.HiddenKinds.Num();
    return On > 0 ? FString::Format("{}  Filter {}", SUI::IconText(EUIIcon::Filter), On) : FString::Format("{}  Filter", SUI::IconText(EUIIcon::Filter));
}

bool FOutliner::HasFilters(const FOutlinerData& Data)
{
    return Data.bOnlyUnsaved || Data.bOnlyProblems || Data.bOnlyPrefabs || !Data.HiddenKinds.IsEmpty();
}

FStringView FOutliner::GetWorldTag(MEditor& Editor)
{
    return Editor.IsPlaying() ? FStringView("Play world") : (Editor.GetActiveFile().IsPrefab() ? FStringView("Prefab") : FStringView("Edit world"));
}

EUITone FOutliner::GetWorldTagTone(MEditor& Editor)
{
    return Editor.IsPlaying() ? EUITone::Warning : EUITone::Muted;
}

TArray<FMenuItem> FOutliner::GetChips(const FOutlinerData& Data)
{
    TArray<FMenuItem> Chips;
    if (!HasFilters(Data))
    {
        return Chips;
    }
    if (Data.bOnlyUnsaved)
    {
        Chips.Add(FMenus::Action("Unsaved \xC3\x97", static_cast<int32>(EOutlinerAction::ToggleOnlyUnsaved)));
    }
    if (Data.bOnlyProblems)
    {
        Chips.Add(FMenus::Action("Problems \xC3\x97", static_cast<int32>(EOutlinerAction::ToggleOnlyProblems)));
    }
    if (Data.bOnlyPrefabs)
    {
        Chips.Add(FMenus::Action("Prefab Instances \xC3\x97", static_cast<int32>(EOutlinerAction::ToggleOnlyPrefabs)));
    }
    for (const FString& Kind : Data.HiddenKinds)
    {
        Chips.Add(FMenus::Action(FString::Format("No {} \xC3\x97", Kind), static_cast<int32>(EOutlinerAction::ToggleKind), false, true, Kind));
    }
    Chips.Add(FMenus::Action("Clear All", static_cast<int32>(EOutlinerAction::ClearFilters)));
    return Chips;
}

FStringView FOutliner::GetLabelHeader(const FOutlinerData& Data)
{
    return Data.bDescending ? FStringView("Label \xE2\x96\xBC") : FStringView("Label \xE2\x96\xB2");
}

void FOutliner::AddEntity(MEditor& Editor)
{
    Editor.AddEntity(Editor.GetViewCenter());
}

void FOutliner::Click(const FOutlinerData& Data, MEditor& Editor, MEntity Entity, bool bCtrl, bool bShift)
{
    if (bCtrl)
    {
        Editor.ToggleSelected(Entity);
        return;
    }
    if (!bShift || !Editor.GetSelection().IsValid())
    {
        Editor.Select(Entity);
        return;
    }

    // The rows between the primary one and the clicked one, in the order they are drawn
    const int32 From = Data.RowOrder.Find(Editor.GetSelection());
    const int32 To = Data.RowOrder.Find(Entity);
    TArray<MEntity> Range;
    if (From != IndexNone && To != IndexNone)
    {
        for (int32 Shown = FMath::Min(From, To); Shown <= FMath::Max(From, To); ++Shown)
        {
            if (Data.RowOrder[Shown] != Entity)
            {
                Range.Add(Data.RowOrder[Shown]);
            }
        }
    }
    Range.Add(Entity);
    Editor.SelectMany(Range);
}

void FOutliner::RightClick(MEditor& Editor, MEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
    }
}

void FOutliner::ClickFolder(MEditor& Editor, FStringView Folder)
{
    Editor.SelectFolder(Folder);
}

void FOutliner::ToggleHidden(MEditor& Editor, MEntity Entity)
{
    Editor.ToggleHiddenInEditor(Entity);
}

void FOutliner::ToggleFolded(FOutlinerData& Data, MEntity Entity)
{
    if (Data.FoldedEntities.Remove(Entity.GetNumber()) == 0)
    {
        Data.FoldedEntities.Add(Entity.GetNumber());
    }
}

void FOutliner::ToggleFolded(FOutlinerData& Data, FStringView Folder)
{
    if (Data.FoldedFolders.Remove(FString(Folder)) == 0)
    {
        Data.FoldedFolders.Add(FString(Folder));
    }
}

TArray<FMenuItem> FOutliner::BuildFilterMenu(const FOutlinerData& Data, MEditor& Editor, const FOutlinerList& List)
{
    int32 Prefabs = 0;
    for (const FOutlinerRow& Row : List.Rows)
    {
        Prefabs += Row.Kind == "Prefab" ? 1 : 0;
    }
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Section("Show only"));
    Items.Add(FMenus::Action(FString::Format("Unsaved Changes  ({})", List.Unsaved), static_cast<int32>(EOutlinerAction::ToggleOnlyUnsaved), Data.bOnlyUnsaved));
    Items.Add(FMenus::Action(FString::Format("Has Problems  ({})", Editor.GetProblems().Num()), static_cast<int32>(EOutlinerAction::ToggleOnlyProblems), Data.bOnlyProblems));
    Items.Add(FMenus::Action(FString::Format("Prefab Instances  ({})", Prefabs), static_cast<int32>(EOutlinerAction::ToggleOnlyPrefabs), Data.bOnlyPrefabs));

    // The kinds that the scene has, with their counts
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("Types"));
    for (const FStringView Kind : {FStringView("Camera"), FStringView("Sprite"), FStringView("Entity")})
    {
        int32 Count = 0;
        for (const FOutlinerRow& Row : List.Rows)
        {
            Count += Row.Kind == Kind ? 1 : 0;
        }
        if (Count > 0)
        {
            Items.Add(FMenus::Action(FString::Format("{}  ({})", Kind, Count), static_cast<int32>(EOutlinerAction::ToggleKind), !Data.HiddenKinds.Contains(FString(Kind)), true, Kind));
        }
    }

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("View"));
    Items.Add(FMenus::Action("Show Folders", static_cast<int32>(EOutlinerAction::ToggleFolders), Data.bShowFolders));
    Items.Add(FMenus::Action("Show Id Column", static_cast<int32>(EOutlinerAction::ToggleIds), Data.bShowIds));
    Items.Add(FMenus::Action(Data.bDescending ? "Sort A to Z" : "Sort Z to A", static_cast<int32>(EOutlinerAction::ToggleSort)));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildEntityMenu(FOutlinerData& Data, MEditor& Editor, MEntity Entity)
{
    // What the menu acts on: every selected entity when Entity is one of several selected
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const TArray<MEntity> Targets = Selected.Num() > 1 && Editor.IsSelected(Entity) ? Selected : TArray<MEntity>{Entity};
    const bool bMany = Targets.Num() > 1;
    TArray<FString> TargetReferences;
    for (const MEntity Target : Targets)
    {
        TargetReferences.Add(FWorldCommands::GetReference(Target));
    }
    const FString TargetList = FString::Join(TargetReferences, ",");
    const FString Reference = FWorldCommands::GetReference(Entity);
    Data.MoveTargets = Targets;

    // What the menu is about, then the main actions, editing, creating, viewing, and the delete last
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header(bMany ? FString::Format("{} selected", Targets.Num()) : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), GetKind(Entity))));
    if (!bMany)
    {
        Items.Add(FMenus::Command(Editor, "outliner.rename"));
    }
    Items.Add(FMenus::Command(Editor, "entity.duplicate", bMany ? MCommandArguments() : MCommandArguments().Set("entity", Reference), "Duplicate"));
    Items.Add(FMenus::Command(Editor, "edit.copy", MCommandArguments().Set("entities", TargetList)));
    Items.Add(FMenus::Paste(Editor, "Paste as Child", Reference));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Create Child", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --parent={}", Reference)};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Empty Entity", Empty));
    const FString Sprite[] = {FString::Format("entity.create --parent={} --name=Sprite", Reference), FString("component.add --component=Sprite")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Sprite", Sprite));
    Items.Add(FMenus::SubmenuBegin("From Prefab"));
    FMenus::AddPrefabs(Items, Editor, FString::Format("--parent={}", Reference));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuEnd());

    // Move to Folder: the folders the scene has, out of its folder, or a new one
    Items.Add(FMenus::SubmenuBegin("Move to Folder", !Editor.IsPlaying()));
    TArray<FString> Folders;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Folders](MEntity Other, const FNameComponent&)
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
            Items.Add(FMenus::Command(Editor, "entity.move", MCommandArguments().Set("entities", TargetList).Set("folder", Folder), Folder));
        }
    }
    if (!Entity.GetFolder().IsEmpty())
    {
        Items.Add(FMenus::Command(Editor, "entity.move", MCommandArguments().Set("entities", TargetList), "Out of Its Folder"));
    }
    if (Entity.GetParent().IsValid())
    {
        Items.Add(FMenus::Note("A child stays under its parent; only roots show in folders."));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Note("New folder"));
    Items.Add(FMenus::Field("Enemies", Data.NewFolder, static_cast<int32>(EOutlinerAction::TypeNewFolder)));
    Items.Add(FMenus::Action("Move to New Folder", static_cast<int32>(EOutlinerAction::MoveToNewFolder), false, !Data.NewFolder.IsEmpty()));
    Items.Add(FMenus::SubmenuEnd());

    // Prefab: the instance's actions, or making one
    Items.Add(FMenus::SubmenuBegin("Prefab"));
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        Items.Add(FMenus::Command(Editor, "content.browse", MCommandArguments().Set("asset", Link->Prefab.ToString()), "Select Prefab Asset"));
        Items.Add(FMenus::Command(Editor, "prefab.revert", MCommandArguments().Set("entity", Reference), "Revert Overrides"));
        if (!Editor.GetApplication().GetPrefabs().IsScene(Link->Prefab))
        {
            Items.Add(FMenus::Command(Editor, "prefab.apply", MCommandArguments().Set("entity", Reference)));
        }
        Items.Add(FMenus::Command(Editor, "prefab.unpack", MCommandArguments().Set("entity", Reference), "Unpack"));
    }
    else
    {
        Items.Add(FMenus::Command(Editor, "prefab.create", MCommandArguments().Set("entity", Reference), "Make Prefab from This"));
        const FStringView Why = "This entity is not part of a prefab instance";
        Items.Add(FMenus::Unavailable("Revert Overrides", Why));
        Items.Add(FMenus::Unavailable("Apply Overrides to Prefab", Why));
        Items.Add(FMenus::Unavailable("Unpack", Why));
    }
    Items.Add(FMenus::SubmenuEnd());

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.focus", {}, "Focus in Viewport"));
    Items.Add(FMenus::Command(Editor, "entity.references", MCommandArguments().Set("entity", Reference)));
    Items.Add(FMenus::Command(Editor, "entity.setActive", MCommandArguments().Set("entity", Reference).Set("active", Entity.IsActiveSelf() ? "false" : "true"), Entity.IsActiveSelf() ? "Switch Off" : "Switch On"));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.delete", MCommandArguments().Set("entities", TargetList), "Delete", EUITone::Error));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildFolderMenu(const FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    TArray<FString> Members;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Members, Folder](MEntity Entity, const FNameComponent&)
        {
            if (Entity.GetFolder() == Folder)
            {
                Members.Add(FWorldCommands::GetReference(Entity));
            }
        });
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header(FString::Format("Folder \xC2\xB7 {}", Folder)));
    FMenuItem Rename = FMenus::Action("Rename Folder\xE2\x80\xA6", static_cast<int32>(EOutlinerAction::RenameFolder), false, true, Folder);
    Rename.Tooltip = "Details shows the folder's name, which renames it for every entity in it";
    Items.Add(MoveTemp(Rename));
    Items.Add(FMenus::Action(Data.FoldedFolders.Contains(FString(Folder)) ? "Unfold" : "Fold", static_cast<int32>(EOutlinerAction::ToggleFolded), false, true, Folder));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.move", MCommandArguments().Set("entities", FString::Join(Members, ",")), "Remove Folder, Keep Entities", EUITone::Error));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildEmptyMenu(const FOutlinerData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header("Outliner"));
    Items.Add(FMenus::Command(Editor, "entity.create", {}, "Create Entity"));
    const FString Sprite[] = {FString("entity.create --name=Sprite"), FString("component.add --component=Sprite")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Create Sprite", Sprite));
    Items.Add(FMenus::Paste(Editor, "Paste"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("Show Folders", static_cast<int32>(EOutlinerAction::ToggleFolders), Data.bShowFolders));
    Items.Add(FMenus::Action("Unfold All", static_cast<int32>(EOutlinerAction::UnfoldAll)));
    return Items;
}

FMenus::FRunResult FOutliner::RunMenuItem(FOutlinerData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    if (Item.Kind != EMenuItemKind::Action && Item.Kind != EMenuItemKind::Field)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EOutlinerAction>(Item.Action))
    {
    case EOutlinerAction::ToggleOnlyUnsaved:
        Data.bOnlyUnsaved = !Data.bOnlyUnsaved;
        break;
    case EOutlinerAction::ToggleOnlyProblems:
        Data.bOnlyProblems = !Data.bOnlyProblems;
        break;
    case EOutlinerAction::ToggleOnlyPrefabs:
        Data.bOnlyPrefabs = !Data.bOnlyPrefabs;
        break;
    case EOutlinerAction::ToggleKind:
        if (Data.HiddenKinds.Remove(Item.Value) == 0)
        {
            Data.HiddenKinds.Add(Item.Value);
        }
        break;
    case EOutlinerAction::ToggleFolders:
        Data.bShowFolders = !Data.bShowFolders;
        break;
    case EOutlinerAction::ToggleIds:
        Data.bShowIds = !Data.bShowIds;
        break;
    case EOutlinerAction::ToggleSort:
        Data.bDescending = !Data.bDescending;
        break;
    case EOutlinerAction::ToggleFolded:
        ToggleFolded(Data, Item.Value);
        break;
    case EOutlinerAction::UnfoldAll:
        Data.FoldedEntities.SetNum(0);
        Data.FoldedFolders.SetNum(0);
        break;
    case EOutlinerAction::ClearFilters:
        Data.bOnlyUnsaved = false;
        Data.bOnlyProblems = false;
        Data.bOnlyPrefabs = false;
        Data.HiddenKinds.SetNum(0);
        Data.Search.Clear();
        break;
    case EOutlinerAction::TypeNewFolder:
        Data.NewFolder = Choice.Value;
        break;
    case EOutlinerAction::MoveToNewFolder:
    {
        TArray<FString> References;
        for (const MEntity Target : Data.MoveTargets)
        {
            References.Add(FWorldCommands::GetReference(Target));
        }
        if (!Data.NewFolder.IsEmpty())
        {
            (void)Editor.RunCommand("entity.move", MCommandArguments().Set("entities", FString::Join(References, ",")).Set("folder", Data.NewFolder));
            Data.NewFolder.Clear();
        }
        break;
    }
    case EOutlinerAction::RenameFolder:
        Editor.SelectFolder(Item.Value);
        (void)Editor.RunCommand("panel.show", MCommandArguments().Set("panel", "Scene.Details"));
        break;
    }
    return {};
}

void FOutliner::StartRename(FOutlinerData& Data, MEditor& Editor)
{
    Data.Renaming = Editor.GetSelection();
    Data.RenameDraft = FString(Data.Renaming.IsValid() ? Data.Renaming.GetName() : FStringView());
    Data.bRenameFocus = Data.Renaming.IsValid();
}

bool FOutliner::CanRename(MEditor& Editor)
{
    return !Editor.IsPlaying() && Editor.GetSelection().IsValid();
}

bool FOutliner::TakeRenameFocus(FOutlinerData& Data)
{
    const bool bFocus = Data.bRenameFocus;
    Data.bRenameFocus = false;
    return bFocus;
}

void FOutliner::EndRename(FOutlinerData& Data, MEditor& Editor, bool bSubmitted)
{
    const MEntity Entity = Data.Renaming;
    Data.Renaming = MEntity();
    if (bSubmitted && Entity.IsValid() && !Data.RenameDraft.IsEmpty() && Data.RenameDraft != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename", MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("name", Data.RenameDraft));
    }
}

TArray<FOutlinerScene> FOutliner::GetScenes(MEditor& Editor)
{
    MSceneDocument& Scene = Editor.GetActiveFile();
    TArray<FOutlinerScene> Scenes;
    for (const FString& Reference : Scene.ListScenes())
    {
        Scenes.Add({.Reference = Reference, .bOpen = Reference == Scene.GetReference()});
    }
    return Scenes;
}

FString FOutliner::DescribeScenes(TArrayView<const FOutlinerScene> Scenes)
{
    return FString::Format("{} {} in Content/Scenes", Scenes.Num(), Scenes.Num() == 1 ? "scene" : "scenes");
}

FStringView FOutliner::GetScenesNote(MEditor& Editor)
{
    return Editor.GetActiveFile().IsUntitled() ? FStringView("The open scene is not saved yet.") : FStringView();
}

bool FOutliner::CanChangeScene(MEditor& Editor)
{
    return !Editor.IsPlaying();
}

void FOutliner::OpenScene(MEditor& Editor, FStringView Reference)
{
    if (Reference != Editor.GetActiveFile().GetReference())
    {
        FSceneDialogs::Open(Editor, Reference);
    }
}

void FOutliner::NewScene(MEditor& Editor)
{
    FSceneDialogs::New(Editor);
}

void FOutliner::SaveSceneAs(MEditor& Editor)
{
    FSceneDialogs::ShowSaveAs(Editor);
}
