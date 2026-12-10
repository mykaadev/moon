#include "OutlinerPanel/Library/FOutliner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "DetailsPanel/Library/FDetails.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "ProblemsPanel/Library/FProblems.h"

TArray<FMenuItem> FOutliner::BuildFilterMenu(const FOutlinerData& Data, MEditor& Editor, const FOutlinerList& List)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Section("Show only"));
    Items.Add(FMenus::Action(
        FString::Format("Unsaved Changes  ({})", List.Unsaved), EOutlinerAction::ToggleOnlyUnsaved, Data.bOnlyUnsaved));
    Items.Add(FMenus::Action(FString::Format("Has Problems  ({})", FProblems::Get(Editor).Num()),
        EOutlinerAction::ToggleOnlyProblems, Data.bOnlyProblems));
    Items.Add(FMenus::Action(FString::Format("Prefab Instances  ({})", FOutlinerSteps::CountKind(List, "Prefab")),
        EOutlinerAction::ToggleOnlyPrefabs, Data.bOnlyPrefabs));

    // The kinds that the scene has, with their counts
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("Types"));
    for (const FStringView Kind : {FStringView("Camera"), FStringView("Sprite"), FStringView("Entity")})
    {
        const int32 Count = FOutlinerSteps::CountKind(List, Kind);
        if (Count > 0)
        {
            Items.Add(FMenus::Action(FString::Format("{}  ({})", Kind, Count), EOutlinerAction::ToggleKind,
                !Data.HiddenKinds.Contains(FString(Kind)), true, Kind));
        }
    }

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("View"));
    Items.Add(FMenus::Action("Show Folders", EOutlinerAction::ToggleFolders, Data.bShowFolders));
    Items.Add(FMenus::Action(Data.bDescending ? "Sort A to Z" : "Sort Z to A", EOutlinerAction::ToggleSort));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildMoreMenu(const FOutlinerData& Data)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::SubmenuBegin("Columns"));
    Items.Add(FMenus::Action("Type", EOutlinerAction::ToggleTypes, Data.bShowTypes));
    Items.Add(FMenus::Action("Id", EOutlinerAction::ToggleIds, Data.bShowIds));
    Items.Add(FMenus::SubmenuEnd());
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

    // What the menu is about, then the main actions, editing, creating, viewing, and the delete last
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header(bMany ? FString::Format("{} selected", Targets.Num())
                                   : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), GetKind(Entity))));
    if (!bMany)
    {
        Items.Add(FMenus::Command(Editor, "outliner.rename"));
    }
    Items.Add(FMenus::Command(Editor, "entity.duplicate",
        bMany ? MCommandArguments() : MCommandArguments().Set("entity", Reference), "Duplicate"));
    Items.Add(FMenus::Command(Editor, "edit.copy", MCommandArguments().Set("entities", TargetList)));
    Items.Add(FMenus::Paste(Editor, "Paste as Child", Reference));

    Items.Add(FMenus::Separator());
    FOutlinerSteps::AddCreateChildItems(Items, Editor, Reference);
    FOutlinerSteps::AddMoveToFolderItems(Items, Data, Editor, Entity, TargetList);
    FOutlinerSteps::AddPrefabItems(Items, Editor, Entity, Reference);

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::BrowseToAsset(Editor, Entity));
    Items.Add(FMenus::Command(Editor, "view.focus", {}, "Focus in Viewport"));
    Items.Add(FMenus::Command(Editor, "entity.references", MCommandArguments().Set("entity", Reference)));
    Items.Add(FMenus::Command(Editor, "entity.setActive",
        MCommandArguments().Set("entity", Reference).Set("active", Entity.IsActiveSelf() ? "false" : "true"),
        Entity.IsActiveSelf() ? "Switch Off" : "Switch On"));
    FMenus::AddExtensions(
        Items, Editor, "Outliner.Context", MCommandArguments().Set("entity", Reference).Set("entities", TargetList));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.delete", MCommandArguments().Set("entities", TargetList), "Delete", EUITone::Error));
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
    Arguments.Set("entities", FOutlinerSteps::JoinReferences(Members));
    Items.Add(FMenus::Command(Editor, "entity.move", Arguments, "Remove Folder, Keep Entities", EUITone::Error));
    return Items;
}

TArray<FMenuItem> FOutliner::BuildEmptyMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Header("Outliner"));
    Items.Add(FMenus::Command(Editor, "entity.create", {}, "Create Entity"));
    const FString Sprite[] = {FString("entity.create --name=Sprite"), FString("component.add --component=Sprite")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Create Sprite", Sprite));
    Items.Add(FMenus::Paste(Editor, "Paste"));
    return Items;
}

FRunResult FOutliner::RunMenuItem(FOutlinerData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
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
    case EOutlinerAction::ToggleTypes:
        Data.bShowTypes = !Data.bShowTypes;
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
    case EOutlinerAction::FoldAll:
        FOutlinerSteps::FoldAll(Data);
        break;
    case EOutlinerAction::UnfoldAll:
        Data.FoldedEntities.SetNum(0);
        Data.FoldedFolders.SetNum(0);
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
        (void)Editor.RunCommand("panel.show", MCommandArguments().Set("panel", FDetails::DetailsPanelId));
        break;
    }
    return {};
}
