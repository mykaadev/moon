#include "OutlinerPanel/Library/FOutliner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEntityIcons.h"
#include "Common/Library/FSelectionCommands.h"
#include "Components/Data/Components.h"
#include "DetailsPanel/Library/FDetails.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "Panels/FEditorPanels.h"
#include "ProblemsPanel/Library/FProblems.h"

TArray<FMenuItem> FOutliner::BuildFilterMenu(const FOutlinerData& Data, MEditor& Editor, const FOutlinerList& List)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Section("Show only"));
    Items.Add(FMenus::Action(
        FString::Format("Unsaved Changes  ({})", List.Unsaved), EOutlinerAction::ToggleOnlyUnsaved, Data.bOnlyUnsaved));
    Items.Add(FMenus::Action(FString::Format("Has Problems  ({})", FProblems::Get(Editor).Num()),
        EOutlinerAction::ToggleOnlyProblems, Data.bOnlyProblems));
    Items.Add(FMenus::Action(FString::Format("Prefab Instances  ({})", FOutlinerSteps::CountType(List, "Prefab")),
        EOutlinerAction::ToggleOnlyPrefabs, Data.bOnlyPrefabs));

    // The types that the scene has, with their counts
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("Types"));
    for (const EEntityType Each : FEntityIcons::AssetTypes)
    {
        const FStringView Type = FEntityIcons::GetName(Each);
        const int32 Count = FOutlinerSteps::CountType(List, Type);
        if (Count > 0)
        {
            Items.Add(FMenus::Action(FString::Format("{}  ({})", Type, Count), EOutlinerAction::ToggleType,
                !Data.HiddenTypes.Contains(FString(Type)), true, Type));
        }
    }
    if (HasFilters(Data))
    {
        Items.Add(FMenus::Separator());
        Items.Add(FMenus::Action("Clear Filters", EOutlinerAction::ClearFilters));
    }
    return Items;
}

TArray<FMenuItem> FOutliner::BuildMoreMenu(const FOutlinerData& Data)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::SubmenuBegin("Columns"));
    Items.Add(FMenus::Action("Type", EOutlinerAction::ToggleTypes, Data.bShowTypes));
    Items.Add(FMenus::Action("Id", EOutlinerAction::ToggleIds, Data.bShowIds));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::Action("Show Folders", EOutlinerAction::ToggleFolders, Data.bShowFolders));
    Items.Add(FMenus::Separator());
    if (IsTree(Data))
    {
        Items.Add(FMenus::Action("Collapse All", EOutlinerAction::FoldAll));
        Items.Add(FMenus::Action("Expand All", EOutlinerAction::UnfoldAll));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Collapse All", "Clear the search and filters first"));
        Items.Add(FMenus::Unavailable("Expand All", "Clear the search and filters first"));
    }
    return Items;
}

TArray<FMenuItem> FOutliner::BuildEntityMenu(FOutlinerData& Data, MEditor& Editor, MEntity Entity)
{
    // What the menu acts on: every selected entity when Entity is one of several selected
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const TArray<MEntity> Targets = Selected.Num() > 1 && Editor.IsSelected(Entity) ? Selected : TArray<MEntity>{Entity};
    const bool bMany = Targets.Num() > 1;
    const FString TargetList = FOutlinerSteps::JoinReferences(Targets);
    const FString Reference = FWorldCommands::GetReference(Entity);
    Data.MoveTargets = Targets;

    // What the menu is about, then opening and framing it, editing, and folders and prefabs
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header(bMany ? FString::Format("{} entities", Targets.Num())
                                   : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), FEntityIcons::GetName(FEntityIcons::GetType(Entity)))));
    if (!bMany)
    {
        FMenus::AddEditPrefab(Items, Editor, Entity);
        Items.Add(FMenus::BrowseToAsset(Editor, FAssetPlacement::FindAssetOf(Editor.GetApplication(), Entity)));
    }
    Items.Add(FMenus::Command(Editor, "view.focus"));

    Items.Add(FMenus::Separator());
    if (!bMany)
    {
        Items.Add(FMenus::Command(Editor, "outliner.rename"));
    }
    Items.Add(FMenus::Command(Editor, "entity.duplicate",
        bMany ? MCommandArguments() : MCommandArguments().SetArgument("entity", Reference)));
    Items.Add(FMenus::Command(Editor, "edit.cut", MCommandArguments().SetArgument("entities", TargetList)));
    Items.Add(FMenus::Command(Editor, "edit.copy", MCommandArguments().SetArgument("entities", TargetList)));
    Items.Add(FMenus::Paste(Editor));
    Items.Add(FMenus::Command(Editor, "entity.delete", MCommandArguments().SetArgument("entities", TargetList), {}, EUITone::Error));

    Items.Add(FMenus::Separator());
    FSelectionCommands::AddEntityItems(Items, Editor);
    FOutlinerSteps::AddMoveToFolderItems(Items, Data, Editor, Entity, TargetList);
    FMenus::AddPrefabItems(Items, Editor, Entity, !bMany);
    FMenus::AddExtensions(
        Items, Editor, FEditorMenus::OutlinerContext.GetText(), MCommandArguments().SetArgument("entity", Reference).SetArgument("entities", TargetList));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildFolderMenu(const FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    TArray<MEntity> Members;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Members, Folder](MEntity Entity, const FNameComponent&)
    {
        if (Entity.GetFolder() == Folder)
        {
            Members.Add(Entity);
        }
    });
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header(FString::Format("Folder \xC2\xB7 {}", Folder)));
    FMenuItem Rename = FMenus::Action("Rename Folder\xE2\x80\xA6", EOutlinerAction::RenameFolder, false, true, Folder);
    Rename.Tooltip = "Details shows the folder's name, which renames it for every entity in it";
    Items.Add(MoveTemp(Rename));
    const FStringView FoldLabel = Data.FoldedFolders.Contains(FString(Folder)) ? "Unfold" : "Fold";
    Items.Add(FMenus::Action(FoldLabel, EOutlinerAction::ToggleFolded, false, true, Folder));
    Items.Add(FMenus::Separator());
    MCommandArguments Arguments;
    Arguments.SetArgument("entities", FOutlinerSteps::JoinReferences(Members));
    Items.Add(FMenus::Command(Editor, "entity.move", Arguments, "Remove Folder, Keep Entities", EUITone::Error));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildEmptyMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Paste(Editor));
    return Items;
}

TResult<FString> FOutliner::RunMenuItem(FOutlinerData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    if (Item.Type != EMenuItemType::Action && Item.Type != EMenuItemType::Field)
    {
        return FMenus::Run(Editor, Item);
    }

    // Nearly all of them change what the list shows
    Data.ListKey.Reset();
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
    case EOutlinerAction::ToggleType:
        if (Data.HiddenTypes.Remove(Item.Value) == 0)
        {
            Data.HiddenTypes.Add(Item.Value);
        }
        break;
    case EOutlinerAction::ToggleFolders:
        Data.bShowFolders = !Data.bShowFolders;
        break;
    case EOutlinerAction::ToggleTypes:
        Data.bShowTypes = !Data.bShowTypes;
        break;
    case EOutlinerAction::ToggleIds:
        Data.bShowIds = !Data.bShowIds;
        break;
    case EOutlinerAction::ToggleFolded:
        ToggleFolded(Data, Item.Value);
        break;
    case EOutlinerAction::FoldAll:
        FOutlinerSteps::FoldAll(Data);
        break;
    case EOutlinerAction::UnfoldAll:
        Data.FoldedEntities.Clear();
        Data.FoldedFolders.SetNum(0);
        for (const FOutlinerRow& Row : Data.List.Rows)
        {
            FOutlinerSteps::SetFolded(Data, Row.Entity, false);
        }
        break;
    case EOutlinerAction::ClearFilters:
        FOutliner::ClearFilters(Data);
        break;
    case EOutlinerAction::TypeNewFolder:
        Data.NewFolder = Choice.Value;
        break;
    case EOutlinerAction::MoveToNewFolder:
        FOutlinerSteps::MoveToNewFolder(Data, Editor);
        break;
    case EOutlinerAction::RenameFolder:
        Editor.SelectFolder(Item.Value);
        (void)Editor.RunCommand("panel.show", MCommandArguments().SetArgument("panel", FEditorPanels::Details.GetText()));
        break;
    }
    return FString();
}
