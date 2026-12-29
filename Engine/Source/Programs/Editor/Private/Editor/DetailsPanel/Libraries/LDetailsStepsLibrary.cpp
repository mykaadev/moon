#include "Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "Editor/Common/Libraries/LEntityEditsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"

void LDetailsStepsLibrary::AddOrRemove(MEditor& Editor, FEntity Entity, FStringView Name, bool bAdd)
{
    if (Editor.IsPlaying())
    {
        const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
        if (const FComponentType* const Type = Types.FindByAnyName(Name); bAdd && Type != nullptr)
        {
            Type->Add(Entity);
        }
        else if (const TOptional<FComponentPart> Part = Types.FindPart(Entity, Name); !bAdd && Part.IsSet())
        {
            MComponentRegistry::RemovePart(Entity, *Part);
        }
        return;
    }
    (void)Editor.RunCommand(bAdd ? "component.add" : "component.remove",
        FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity)).SetArgument("component", Name));
}

FDetailsComponentsView LDetailsStepsLibrary::BuildComponents(FDetailsData& Data, MEditor& Editor, FEntity Entity, bool bHasMenu, bool bFiltered)
{
    FDetailsComponentsView View;
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    const FStringView Search = bFiltered ? Data.Search.View() : FStringView();

    // An instance's values compare with its prefab's; its root's place is its own. Several entities have no one prefab,
    // so their values compare with the defaults, and a reset goes there
    const CPrefabLinkComponent* const Link = Data.EditOthers.IsEmpty() ? Entity.FindComponent<CPrefabLinkComponent>() : nullptr;
    Data.PrefabValues = Link != nullptr ? MakeShared<MPrefabValues>(Application.GetSubsystem<SPrefabLibrarySubsystem>(), Types) : TSharedPtr<MPrefabValues>();
    const FEntity PrefabSource = Link != nullptr ? Data.PrefabValues->Find(*Link) : FEntity();
    const bool bInstanceRoot = PrefabSource.IsValid() && Link->Path.IsEmpty();

    // One block for each component, then each behavior in the order they run
    for (const FComponentPart& Part : Types.GetParts(Entity))
    {
        const FComponentType& Type = *Part.Type;
        if (Type.Struct == &LReflectionLibrary::GetStruct<CNameComponent>())
        {
            continue;
        }
        const FString DisplayName = MComponentRegistry::GetDisplayName(Part);
        const bool bNameMatches = !Search.IsEmpty() && LTextSearchLibrary::Matches(Search, {DisplayName});
        const bool bRootPlace = bInstanceRoot && Type.Struct == &LReflectionLibrary::GetStruct<CTransformComponent>();
        FDetailsComponentView Block;
        Block.Key = Part.Key;
        Block.DisplayName = DisplayName;
        Block.bHasMenu = bHasMenu;
        Block.Struct = Type.Struct;
        Block.Component = Part.Object;
        Block.Context = LEditorFieldsLibrary::MakeContext(Editor);
        Block.Context.World = &Editor.GetShownWorld();
        Block.Context.Types = &Types;
        Block.Context.Search = bNameMatches ? FStringView() : Search;

        const TOptional<FComponentPart> BasePart = PrefabSource.IsValid() && !bRootPlace
            ? Types.FindPart(PrefabSource, Part.Key)
            : TOptional<FComponentPart>();
        Block.Context.Base = BasePart.IsSet() ? BasePart->Object : nullptr;
        if (Part.Behavior != nullptr)
        {
            // A behavior's switch shows in its header, not among its values
            Block.bBehavior = true;
            Block.bEnabled = Part.Behavior->IsEnabled();
            Block.EnabledTooltip =
                FString(Block.bEnabled ? FStringView("On: it runs while its entity is active. Switch it off to stop it")
                                       : FStringView("Off: it does not run. Switch it on to run it"));
            Block.Context.HiddenProperties = {"bEnabled"};
        }
        if (!Search.IsEmpty() && !LPropertiesLibrary::HasShown(*Type.Struct, Part.Object, Block.Context))
        {
            continue;
        }
        Block.bFolded = Data.Folded.Contains(Part.Key) && Search.IsEmpty();
        AddEditHooks(Data, Editor, Entity, Part, Block);
        View.Components.Add(MoveTemp(Block));
    }
    if (View.Components.IsEmpty() && !Search.IsEmpty())
    {
        View.NoMatchText = FString::Format("No match for \"{}\".", Search);
    }
    return View;
}

void LDetailsStepsLibrary::AddEditHooks(
    FDetailsData& Data, MEditor& Editor, FEntity Entity, const FComponentPart& Part, FDetailsComponentView& Block)
{
    const FString ComponentName = Part.Index > 0 ? Part.Key : Part.Type->Struct->DisplayName;
    Block.PathName = ComponentName;
    Block.Context.OnContextMenu = [&Data, Entity, ComponentName](FStringView Path)
    {
        Data.ContextEntity = Entity;
        Data.ContextPath = FString::Format("{}.{}", ComponentName, Path);
        Data.bOpenPropertyMenu = true;
    };
    const bool bFromPrefab = Block.Context.Base != nullptr;
    Block.OnBeforeEdit = [&Data, &Editor, Entity, ComponentName, bFromPrefab](const FPropertyEdit& Change)
    {
        const FString Full = FString::Format("{}.{}", ComponentName, Change.Path);
        LPropertyChangesLibrary::Keep(Data.ChangedNow, Full, Change,
            LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Entity, Full));
        FEntityChange Made;
        Made.Path = Full;
        Made.bReset = Change.bReset;
        Made.bFromPrefab = Change.bReset && bFromPrefab;
        const FString Title = Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName);
        LEntityEditsLibrary::Record(Data.Edit, Editor, Entity, Data.EditOthers, Title, MoveTemp(Made));
    };
}

bool LDetailsStepsLibrary::HaveAll(const TArray<FEntity>& Selected, const TArray<FComponentType>& Types, const FStructInfo* Struct)
{
    const FComponentType* const Type = Types.FindByPredicate([Struct](const FComponentType& Candidate)
    {
        return Candidate.Struct == Struct;
    });
    return !Selected.ContainsByPredicate([Type](FEntity Entity)
    {
        return Type == nullptr || Type->Find(Entity) == nullptr;
    });
}

TArray<const void*> LDetailsStepsLibrary::FindOthers(const FDetailsData& Data, const MComponentRegistry& Types, const FStructInfo& Struct, FStringView Key)
{
    // All of them have the type, or its block would not show, but the second behavior of a type may be missing
    const FComponentType& Type = *Types.FindByStruct(Struct);
    TArray<const void*> Objects;
    for (const FEntity Other : Data.EditOthers)
    {
        if (!Type.bBehavior)
        {
            Objects.Add(Type.Find(Other));
        }
        else if (const TOptional<FComponentPart> Part = Types.FindPart(Other, Key); Part.IsSet())
        {
            Objects.Add(Part->Object);
        }
    }
    return Objects;
}

TArray<FEntity> LDetailsStepsLibrary::GetContextEntities(const FDetailsData& Data, MEditor& Editor)
{
    TArray<FEntity> Entities = Editor.GetSelectedEntities();
    if (!Entities.Contains(Data.ContextEntity))
    {
        // The scene's settings are not selected
        return {Data.ContextEntity};
    }
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    Entities.RemoveAll([&Data, &Types](FEntity Entity)
    {
        return LEntityPropertiesLibrary::Find(Types, Entity, Data.ContextPath).IsError();
    });
    return Entities;
}

FMenuItem LDetailsStepsLibrary::MakeValueItem(
    const FDetailsData& Data, MEditor& Editor, FStringView Id, const FCommandArguments& Arguments, FStringView Label)
{
    FMenuItem Item = LMenusLibrary::Command(Editor, Id, Arguments, Label);
    if (GetContextEntities(Data, Editor).Num() > 1)
    {
        Item.Type = EMenuItemType::Action;
        Item.Action = static_cast<int32>(EDetailsAction::RunForEach);
    }
    return Item;
}

void LDetailsStepsLibrary::RunForEach(const FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    const MScopedTransaction Transaction(Editor.GetTransactions(), Item.Label, EChangeSource::Editor);
    const TArray<FEntity> Entities = GetContextEntities(Data, Editor);
    for (const FString& Reference : LWorldCommandsLibrary::GetReferences(Entities))
    {
        FCommandArguments Arguments = Item.Arguments;
        Arguments.SetArgument("entity", Reference);
        if (!Editor.RunCommand(Item.CommandId, Arguments).IsSet())
        {
            // It told why, which is the same for the others
            return;
        }
    }
}

FMenuItem LDetailsStepsLibrary::GetResetItem(
    const FDetailsData& Data, MEditor& Editor, const FPropertyTarget& Target, const FString& Reference)
{
    // The tooltip names the default
    const FPropertyInfo& Property = *Target.Property;
    const bool bStruct = Property.Type == EPropertyType::Struct;
    FString DefaultText = bStruct || Target.Owner == nullptr || Target.Owner->Defaults == nullptr
        ? FString()
        : LPropertyTextLibrary::WriteValue(Property, Property.GetAddress(const_cast<void*>(Target.Owner->Defaults)));
    if ((Property.Type == EPropertyType::AssetId || Property.Type == EPropertyType::EntityRef)
        && (DefaultText == "\"\"" || DefaultText.Contains("00000000-0000")))
    {
        DefaultText = "None";
    }
    if (Target.Owner == nullptr)
    {
        return LMenusLibrary::Unavailable("Reset to Default", "An element of a list has no default.");
    }
    const bool bDiffers = GetContextEntities(Data, Editor).ContainsByPredicate([&Data, &Editor](FEntity Entity)
    {
        const TResult<FPropertyTarget> Each =
            LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Entity, Data.ContextPath);
        return Each.IsOk() && !LReflectionLibrary::IsDefault(*Each->Owner, *Each->Property, Each->Object);
    });
    if (!bDiffers)
    {
        return LMenusLibrary::Unavailable("Reset to Default", "It already has that value.");
    }
    FMenuItem Item = MakeValueItem(Data, Editor, "property.reset",
        FCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath), "Reset to Default");
    Item.Tooltip = DefaultText.IsEmpty() ? FString() : FString::Format("Reset to Default: {}", LEditorTextLibrary::Shorten(DefaultText));
    return Item;
}

void LDetailsStepsLibrary::AddValueItems(TArray<FMenuItem>& Items, const FDetailsData& Data, MEditor& Editor,
    const FPropertyInfo& Property, const FString& Reference)
{
    Items.Add(LMenusLibrary::Action("Copy", EDetailsAction::CopyValue));
    const FString Clipboard(LUILibrary::GetClipboard().View().TrimStartAndEnd());
    if (Clipboard.IsEmpty() || !Property.bEditable)
    {
        Items.Add(LMenusLibrary::Unavailable("Paste", Property.bEditable ? FStringView("Copy a value first.") : FStringView("It is read-only.")));
        return;
    }
    Items.Add(MakeValueItem(Data, Editor, "property.set",
        FCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath).SetArgument("value", Clipboard), "Paste"));
}

void LDetailsStepsLibrary::AddComponentItems(TArray<FMenuItem>& Items, MEditor& Editor, FEntity Entity, const FDetailsComponentView& Block)
{
    const FCommandArguments OnComponent =
        FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity)).SetArgument("component", Block.Key);
    Items.Add(LMenusLibrary::Command(Editor, "component.reset", OnComponent, "Reset"));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "component.copy", OnComponent, "Copy"));
    const FString Copied = LWorldCommandsLibrary::GetCopiedComponent(LUILibrary::GetClipboard());
    if (Copied == Block.Struct->Name)
    {
        Items.Add(LMenusLibrary::Command(Editor, "component.paste", OnComponent, "Paste Values"));
    }
    else
    {
        const FComponentType* const Other = Copied.IsEmpty() ? nullptr : Editor.GetApplication().GetComponentTypes().FindByAnyName(Copied);
        Items.Add(LMenusLibrary::Unavailable("Paste Values", Other != nullptr
                ? FString::Format("The copied values are from {}.", Other->Struct->DisplayName)
                : FString::Format("Copy a {} first.", Block.DisplayName)));
    }
    if (!Block.bBehavior)
    {
        return;
    }

    // Behaviors run from top to bottom
    const TArray<BBehavior*> Behaviors = Entity.GetBehaviors();
    Items.Add(LMenusLibrary::Separator());
    Items.Add(Behaviors[0] == Block.Component ? LMenusLibrary::Unavailable("Move Up", "It is already first.")
                                              : LMenusLibrary::Command(Editor, "component.move", FCommandArguments(OnComponent).SetArgument("to", "up"), "Move Up"));
    Items.Add(Behaviors.Last() == Block.Component ? LMenusLibrary::Unavailable("Move Down", "It is already last.")
                                                  : LMenusLibrary::Command(Editor, "component.move", FCommandArguments(OnComponent).SetArgument("to", "down"), "Move Down"));
}

TOptional<FMenuItem> LDetailsStepsLibrary::GetPrefabItem(
    const FDetailsData& Data, MEditor& Editor, const FPropertyTarget& Target, const FString& Reference)
{
    // Several entities have no one prefab, so they go back to the default, as the arrow of the row does
    if (GetContextEntities(Data, Editor).Num() > 1)
    {
        return {};
    }

    // Only on an instance whose prefab has the property; an instance root's place is its own
    const CPrefabLinkComponent* const Link = Data.ContextEntity.FindComponent<CPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Data.ContextPath.StartsWith("Transform."))
    {
        return {};
    }
    MPrefabValues Values(Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>(), Editor.GetApplication().GetComponentTypes());
    const FEntity Source = Link != nullptr ? Values.Find(*Link) : FEntity();
    const FAssetEntry* const Prefab = Link != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Link->Prefab) : nullptr;
    if (!Source.IsValid() || Prefab == nullptr)
    {
        return {};
    }
    const TResult<FPropertyTarget> PrefabValue =
        LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Source, Data.ContextPath);
    if (PrefabValue.IsError())
    {
        return {};
    }
    const FString Label = FString::Format("Revert to {}", LPathLibrary::GetBaseFileName(Prefab->File));
    if (LReflectionLibrary::IsEqual(*Target.Property, Target.Object, PrefabValue->Object))
    {
        return LMenusLibrary::Unavailable(Label, "It already has that value.");
    }
    FMenuItem Item = LMenusLibrary::Command(
        Editor, "prefab.revert", FCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath), Label);
    if (Target.Property->Type != EPropertyType::Struct)
    {
        Item.Tooltip = FString::Format("{}: {}", Label,
            LEditorTextLibrary::Shorten(LPropertyTextLibrary::WriteValue(*PrefabValue->Property, PrefabValue->Property->GetAddress(PrefabValue->Object))));
    }
    return Item;
}

TResult<FPropertyTarget> LDetailsStepsLibrary::FindContext(const FDetailsData& Data, MEditor& Editor)
{
    return LEntityPropertiesLibrary::Find(Editor.GetApplication().GetComponentTypes(), Data.ContextEntity, Data.ContextPath);
}
