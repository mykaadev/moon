#include "DetailsPanel/Library/FDetails.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/MComponentRegistry.h"
#include "DetailsPanel/Library/FDetailsSteps.h"
#include "MEditor.h"
#include "Reflection/Library/FPropertyText.h"
#include "UI/Widgets/SUI.h"

TArray<FMenuItem> FDetails::BuildAddMenu(MEditor& Editor)
{
    // The components the entity lacks, then every behavior; never scene settings
    const MEntity Entity = Editor.GetSelection();
    TArray<FMenuItem> Items;
    for (const bool bBehaviors : {false, true})
    {
        bool bSectionAdded = false;
        for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
        {
            if (Type.bBehavior != bBehaviors || (!Type.bBehavior && Type.Find(Entity) != nullptr) || Type.bSceneSettings)
            {
                continue;
            }
            if (!bSectionAdded)
            {
                Items.Add(FMenus::Section(bBehaviors ? "Behaviors" : "Components"));
                bSectionAdded = true;
            }
            Items.Add(FMenus::Action(Type.Struct->DisplayName, EDetailsAction::AddComponent, false, true, Type.Struct->DisplayName));
        }
    }
    return Items;
}

bool FDetails::TakePropertyMenuRequest(FDetailsData& Data)
{
    const bool bOpen = Data.bOpenPropertyMenu;
    Data.bOpenPropertyMenu = false;
    return bOpen;
}

TArray<FMenuItem> FDetails::BuildMoreMenu(MEditor& Editor)
{
    // Copy Id for one entity with an id, the folds, and Delete; nothing while no entity is selected
    TArray<FMenuItem> Items;
    const MEntity Entity = Editor.GetSelection();
    if (!Entity.IsValid())
    {
        return Items;
    }
    const bool bOne = Editor.GetSelectedEntities().Num() == 1;
    if (bOne && Entity.GetId().IsValid())
    {
        Items.Add(FMenus::Action("Copy Id", EDetailsAction::CopyId));
    }
    Items.Add(FMenus::Action("Collapse All", EDetailsAction::CollapseAll));
    Items.Add(FMenus::Action("Expand All", EDetailsAction::ExpandAll));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.delete", {}, {}, EUITone::Error));
    return Items;
}

TArray<FMenuItem> FDetails::BuildComponentMenu(MEditor& Editor, const FDetailsComponentView& Block)
{
    TArray<FMenuItem> Items;
    if (Editor.GetSelectedEntities().Num() == 1)
    {
        FDetailsSteps::AddComponentItems(Items, Editor, Editor.GetSelection(), Block);
    }
    if (Block.bRemovable)
    {
        if (!Items.IsEmpty())
        {
            Items.Add(FMenus::Separator());
        }
        FMenuItem Remove = FMenus::Action("Remove", EDetailsAction::RemoveComponent, false, true, Block.Key);
        Remove.Tone = EUITone::Error;
        Items.Add(MoveTemp(Remove));
    }
    return Items;
}

TArray<FMenuItem> FDetails::BuildPropertyMenu(const FDetailsData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor);
    if (Target.IsError())
    {
        Items.Add(FMenus::Note(Target.GetError().Message));
        return Items;
    }

    // Copy and Paste, then back to the prefab's value on an instance, or to the default
    const FString Reference = FWorldCommands::GetReference(Data.ContextEntity);
    if (Target->Property->Type != EPropertyType::Struct)
    {
        FDetailsSteps::AddValueItems(Items, Editor, *Target->Property, Data.ContextPath, Reference);
        Items.Add(FMenus::Separator());
    }
    const TOptional<FMenuItem> Revert = FDetailsSteps::GetPrefabItem(Data, Editor, *Target, Reference);
    Items.Add(Revert.IsSet() ? Revert.GetValue() : FDetailsSteps::GetResetItem(Editor, *Target, Data.ContextPath, Reference));
    FMenus::AddExtensions(
        Items, Editor, "Details.Property", MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath));
    return Items;
}

TResult<FString> FDetails::RunMenuItem(FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EDetailsAction>(Item.Action))
    {
    case EDetailsAction::AddComponent:
        FDetailsSteps::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, true);
        break;
    case EDetailsAction::RemoveComponent:
        FDetailsSteps::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, false);
        break;
    case EDetailsAction::CopyValue:
        if (const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor); Target.IsOk())
        {
            SUI::CopyToClipboard(FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)));
        }
        break;
    case EDetailsAction::CopyId:
        SUI::CopyToClipboard(Editor.GetSelection().GetId().ToString());
        return FString::Format("Copied the id of {}.", Editor.GetSelection().GetName());
    case EDetailsAction::CollapseAll:
    case EDetailsAction::ExpandAll:
        Data.Folded.SetNum(0);
        if (static_cast<EDetailsAction>(Item.Action) == EDetailsAction::CollapseAll)
        {
            for (const FComponentPart& Part : Editor.GetApplication().GetComponentTypes().GetParts(Editor.GetSelection()))
            {
                Data.Folded.Add(Part.Key);
            }
        }
        break;
    }
    return FString();
}
