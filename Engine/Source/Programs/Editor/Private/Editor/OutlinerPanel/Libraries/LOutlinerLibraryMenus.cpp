#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerStepsLibrary.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "World/Components/CNameComponent.h"
#include "World/Objects/MWorld.h"

TArray<FMenuItem> LOutlinerLibrary::BuildFilterMenu(const FOutlinerData& Data, MEditor& Editor)
{
    const TMap<FString, int32> Counts = LOutlinerStepsLibrary::CountTypes(Editor);
    const auto CountType = [&Counts](FStringView Type)
    {
        const int32* const Count = Counts.Find(Type);
        return Count != nullptr ? *Count : 0;
    };
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Section("Show only"));
    Items.Add(LMenusLibrary::Action(
        FString::Format("Unsaved Changes  ({})", LOutlinerStepsLibrary::CountUnsaved(Editor)), EOutlinerAction::ToggleOnlyUnsaved, Data.bOnlyUnsaved));
    Items.Add(LMenusLibrary::Action(FString::Format("Has Problems  ({})", Editor.GetTool<MProblemsTool>().Get().Num()),
        EOutlinerAction::ToggleOnlyProblems, Data.bOnlyProblems));
    Items.Add(LMenusLibrary::Action(FString::Format("Prefab Instances  ({})", CountType("Prefab")),
        EOutlinerAction::ToggleOnlyPrefabs, Data.bOnlyPrefabs));

    // The types that the scene has, with their counts
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Section("Types"));
    for (const FStringView Type : LEntityIconsLibrary::GetNames(Editor))
    {
        const int32 Count = CountType(Type);
        if (Count > 0)
        {
            Items.Add(LMenusLibrary::Action(FString::Format("{}  ({})", Type, Count), EOutlinerAction::ToggleType,
                !Data.HiddenTypes.Contains(Type), true, Type));
        }
    }
    if (HasFilters(Data))
    {
        Items.Add(LMenusLibrary::Separator());
        Items.Add(LMenusLibrary::Action("Clear Filters", EOutlinerAction::ClearFilters));
    }
    return Items;
}

TArray<FMenuItem> LOutlinerLibrary::BuildMoreMenu(const FOutlinerData& Data)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::SubmenuBegin("Columns"));
    Items.Add(LMenusLibrary::Action("Type", EOutlinerAction::ToggleTypes, Data.bShowTypes));
    Items.Add(LMenusLibrary::Action("Id", EOutlinerAction::ToggleIds, Data.bShowIds));
    Items.Add(LMenusLibrary::SubmenuEnd());
    Items.Add(LMenusLibrary::Action("Show Folders", EOutlinerAction::ToggleFolders, Data.bShowFolders));
    Items.Add(LMenusLibrary::Separator());
    if (IsTree(Data))
    {
        Items.Add(LMenusLibrary::Action("Collapse All", EOutlinerAction::FoldAll));
        Items.Add(LMenusLibrary::Action("Expand All", EOutlinerAction::UnfoldAll));
    }
    else
    {
        Items.Add(LMenusLibrary::Unavailable("Collapse All", "Clear the search and filters first"));
        Items.Add(LMenusLibrary::Unavailable("Expand All", "Clear the search and filters first"));
    }
    return Items;
}

TArray<FMenuItem> LOutlinerLibrary::BuildEntityMenu(FOutlinerData& Data, MEditor& Editor, FEntity Entity)
{
    // What the menu acts on: every selected entity when Entity is one of several selected
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const TArray<FEntity> Targets = Selected.Num() > 1 && Editor.IsSelected(Entity) ? Selected : TArray<FEntity>{Entity};
    const bool bMany = Targets.Num() > 1;
    const FString TargetList = LOutlinerStepsLibrary::JoinReferences(Targets);
    const FString Reference = LWorldCommandsLibrary::GetReference(Entity);
    Data.MoveTargets = Targets;

    // What the menu is about, then opening and framing it, editing, and folders and prefabs
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Header(bMany ? FString::Format("{} entities", Targets.Num())
                                   : FString::Format("{} \xC2\xB7 {}", Entity.GetName(), LEntityIconsLibrary::GetName(Editor, Entity))));
    if (!bMany)
    {
        LMenusLibrary::AddEditPrefab(Items, Editor, Entity);
        Items.Add(LMenusLibrary::BrowseToAsset(Editor, LAssetPlacementLibrary::FindAssetOf(Editor, Entity)));
    }
    Items.Add(LMenusLibrary::Command(Editor, "view.focus"));

    Items.Add(LMenusLibrary::Separator());
    if (!bMany)
    {
        Items.Add(LMenusLibrary::Command(Editor, "outliner.rename"));
    }
    Items.Add(LMenusLibrary::Command(Editor, "entity.duplicate",
        bMany ? FCommandArguments() : FCommandArguments().SetArgument("entity", Reference)));
    Items.Add(LMenusLibrary::Command(Editor, "edit.cut", FCommandArguments().SetArgument("entities", TargetList)));
    Items.Add(LMenusLibrary::Command(Editor, "edit.copy", FCommandArguments().SetArgument("entities", TargetList)));
    Items.Add(LMenusLibrary::Paste(Editor));
    Items.Add(LMenusLibrary::Command(Editor, "entity.delete", FCommandArguments().SetArgument("entities", TargetList), {}, EUITone::Error));

    Items.Add(LMenusLibrary::Separator());
    LSelectionCommandsLibrary::AddEntityItems(Items, Editor);
    LOutlinerStepsLibrary::AddMoveToFolderItems(Items, Data, Editor, Entity, TargetList);
    LMenusLibrary::AddPrefabItems(Items, Editor, Entity, !bMany);
    LMenusLibrary::AddExtensions(
        Items, Editor, FEditorMenus::OutlinerContext.GetText(), FCommandArguments().SetArgument("entity", Reference).SetArgument("entities", TargetList));
    return Items;
}

TArray<FMenuItem> LOutlinerLibrary::BuildFolderMenu(const FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    TArray<FEntity> Members;
    Editor.GetShownWorld().Each<CNameComponent>(
        [&Members, Folder](FEntity Entity, const CNameComponent&)
    {
        if (Entity.GetFolder() == Folder)
        {
            Members.Add(Entity);
        }
    });
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Header(FString::Format("Folder \xC2\xB7 {}", Folder)));
    FMenuItem Rename = LMenusLibrary::Action("Rename Folder\xE2\x80\xA6", EOutlinerAction::RenameFolder, false, true, Folder);
    Rename.Tooltip = "Details shows the folder's name, which renames it for every entity in it";
    Items.Add(MoveTemp(Rename));
    const FStringView FoldLabel = Data.FoldedFolders.Contains(Folder) ? "Unfold" : "Fold";
    Items.Add(LMenusLibrary::Action(FoldLabel, EOutlinerAction::ToggleFolded, false, true, Folder));
    Items.Add(LMenusLibrary::Separator());
    FCommandArguments Arguments;
    Arguments.SetArgument("entities", LOutlinerStepsLibrary::JoinReferences(Members));
    Items.Add(LMenusLibrary::Command(Editor, "entity.move", Arguments, "Remove Folder, Keep Entities", EUITone::Error));
    return Items;
}

TArray<FMenuItem> LOutlinerLibrary::BuildEmptyMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Paste(Editor));
    return Items;
}

TResult<FString> LOutlinerLibrary::RunMenuItem(FOutlinerData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    if (Item.Type != EMenuItemType::Action && Item.Type != EMenuItemType::Field)
    {
        return LMenusLibrary::Run(Editor, Item);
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
        LOutlinerStepsLibrary::FoldAll(Data);
        break;
    case EOutlinerAction::UnfoldAll:
        Data.FoldedEntities.Clear();
        Data.FoldedFolders.SetNum(0);
        for (const FOutlinerRow& Row : Data.List.Rows)
        {
            LOutlinerStepsLibrary::SetFolded(Data, Row.Entity, false);
        }
        break;
    case EOutlinerAction::ClearFilters:
        LOutlinerLibrary::ClearFilters(Data);
        break;
    case EOutlinerAction::TypeNewFolder:
        Data.NewFolder = Choice.Value;
        break;
    case EOutlinerAction::MoveToNewFolder:
        LOutlinerStepsLibrary::MoveToNewFolder(Data, Editor);
        break;
    case EOutlinerAction::RenameFolder:
        Editor.GetSelected().SelectFolder(Item.Value);
        (void)Editor.RunCommand("panel.show", FCommandArguments().SetArgument("panel", FEditorPanels::Details.GetText()));
        break;
    }
    return FString();
}
