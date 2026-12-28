#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldAssetTypes.h"

TArray<FMenuItem> LDetailsLibrary::BuildAddMenu(MEditor& Editor)
{
    // The components the entity lacks, then every behavior; never scene settings
    const FEntity Entity = Editor.GetSelection();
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
                Items.Add(LMenusLibrary::Section(bBehaviors ? "Behaviors" : "Components"));
                bSectionAdded = true;
            }
            Items.Add(LMenusLibrary::Action(Type.Struct->DisplayName, EDetailsAction::AddComponent, false, true, Type.Struct->DisplayName));
        }
    }
    return Items;
}

bool LDetailsLibrary::TakePropertyMenuRequest(FDetailsData& Data)
{
    const bool bOpen = Data.bOpenPropertyMenu;
    Data.bOpenPropertyMenu = false;
    return bOpen;
}

TArray<FMenuItem> LDetailsLibrary::BuildMoreMenu(MEditor& Editor)
{
    // Copy Id for one entity with an id, the folds, and Delete; nothing while no entity is selected
    TArray<FMenuItem> Items;
    const FEntity Entity = Editor.GetSelection();
    if (!Entity.IsValid())
    {
        return Items;
    }
    const bool bOne = Editor.GetSelectedEntities().Num() == 1;
    if (bOne && Entity.GetId().IsValid())
    {
        Items.Add(LMenusLibrary::Action("Copy Id", EDetailsAction::CopyId));
    }
    Items.Add(LMenusLibrary::Action("Collapse All", EDetailsAction::CollapseAll));
    Items.Add(LMenusLibrary::Action("Expand All", EDetailsAction::ExpandAll));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "entity.delete", {}, {}, EUITone::Error));
    return Items;
}

TArray<FMenuItem> LDetailsLibrary::BuildPrefabMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const FEntity Entity = Editor.GetSelection();
    const CPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.FindComponent<CPrefabLinkComponent>() : nullptr;
    if (Link == nullptr)
    {
        return Items;
    }

    // Without its asset, all that is left to do is to unpack
    const FAssetEntry* const Prefab = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Link->Prefab);
    const FCommandArguments OnEntity = FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity));
    if (Prefab != nullptr)
    {
        LMenusLibrary::AddEditPrefab(Items, Editor, Entity);
        Items.Add(LMenusLibrary::BrowseToAsset(Editor, Link->Prefab));
        Items.Add(LMenusLibrary::Separator());
        if (Prefab->Type != FWorldAssetTypes::Scene)
        {
            Items.Add(LMenusLibrary::Command(Editor, "prefab.apply", OnEntity));
        }
        Items.Add(LMenusLibrary::Command(Editor, "prefab.revert", OnEntity));
        Items.Add(LMenusLibrary::Separator());
    }
    Items.Add(LMenusLibrary::Command(Editor, "prefab.unpack", OnEntity));
    return Items;
}

TArray<FMenuItem> LDetailsLibrary::BuildComponentMenu(MEditor& Editor, const FDetailsComponentView& Block)
{
    TArray<FMenuItem> Items;
    LDetailsStepsLibrary::AddComponentItems(Items, Editor, Editor.GetSelection(), Block);
    Items.Add(LMenusLibrary::Separator());
    FMenuItem Remove = LMenusLibrary::Action("Remove", EDetailsAction::RemoveComponent, false, true, Block.Key);
    Remove.Tone = EUITone::Error;
    Items.Add(MoveTemp(Remove));
    return Items;
}

TArray<FMenuItem> LDetailsLibrary::BuildPropertyMenu(const FDetailsData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const TResult<FPropertyTarget> Target = LDetailsStepsLibrary::FindContext(Data, Editor);
    if (Target.IsError())
    {
        Items.Add(LMenusLibrary::Note(Target.GetError().Message));
        return Items;
    }

    // Copy from the entity it was opened for, and Paste, then back to the prefab's value on an instance, or to the default
    const FString Reference = LWorldCommandsLibrary::GetReference(Data.ContextEntity);
    if (Target->Property->Type != EPropertyType::Struct)
    {
        LDetailsStepsLibrary::AddValueItems(Items, Data, Editor, *Target->Property, Reference);
        Items.Add(LMenusLibrary::Separator());
    }
    const TOptional<FMenuItem> Revert = LDetailsStepsLibrary::GetPrefabItem(Data, Editor, *Target, Reference);
    Items.Add(Revert.IsSet() ? Revert.GetValue() : LDetailsStepsLibrary::GetResetItem(Data, Editor, *Target, Reference));
    LMenusLibrary::AddExtensions(
        Items, Editor, "Details.Property", FCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath));
    return Items;
}

TResult<FString> LDetailsLibrary::RunMenuItem(FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
    }
    switch (static_cast<EDetailsAction>(Item.Action))
    {
    case EDetailsAction::AddComponent:
        LDetailsStepsLibrary::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, true);
        break;
    case EDetailsAction::RemoveComponent:
        LDetailsStepsLibrary::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, false);
        break;
    case EDetailsAction::CopyValue:
        if (const TResult<FPropertyTarget> Target = LDetailsStepsLibrary::FindContext(Data, Editor); Target.IsOk())
        {
            LUILibrary::CopyToClipboard(LPropertyTextLibrary::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)));
        }
        break;
    case EDetailsAction::CopyId:
        LUILibrary::CopyToClipboard(Editor.GetSelection().GetId().ToString());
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
    case EDetailsAction::RunForEach:
        LDetailsStepsLibrary::RunForEach(Data, Editor, Item);
        break;
    }
    return FString();
}
