#include "DetailsPanel/Library/FDetailsSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FEditorFields.h"
#include "Common/Library/FEditorText.h"
#include "Common/Library/FEntityEdits.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Prefabs/MPrefabValues.h"
#include "Properties/Library/FProperties.h"
#include "Properties/Library/FPropertyChanges.h"
#include "Reflection/Library/FPropertyText.h"
#include "Transactions/MScopedTransaction.h"
#include "UI/Widgets/SUI.h"
#include "World/MBehavior.h"

void FDetailsSteps::AddOrRemove(MEditor& Editor, MEntity Entity, FStringView Name, bool bAdd)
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
        MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Entity)).SetArgument("component", Name));
}

FDetailsComponentsView FDetailsSteps::BuildComponents(FDetailsData& Data, MEditor& Editor, MEntity Entity, bool bHasMenu, bool bFiltered)
{
    FDetailsComponentsView View;
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    const FStringView Search = bFiltered ? Data.Search.View() : FStringView();

    // An instance's values compare with its prefab's; its root's place is its own. Several entities have no one prefab,
    // so their values compare with the defaults, and a reset goes there
    const FPrefabLinkComponent* const Link = Data.EditOthers.IsEmpty() ? Entity.FindComponent<FPrefabLinkComponent>() : nullptr;
    Data.PrefabValues = Link != nullptr ? MakeShared<MPrefabValues>(Application.GetSubsystem<MPrefabLibrary>(), Types) : TSharedPtr<MPrefabValues>();
    const MEntity PrefabSource = Link != nullptr ? Data.PrefabValues->Find(*Link) : MEntity();
    const bool bInstanceRoot = PrefabSource.IsValid() && Link->Path.IsEmpty();

    // One block for each component, then each behavior in the order they run
    for (const FComponentPart& Part : Types.GetParts(Entity))
    {
        const FComponentType& Type = *Part.Type;
        if (Type.Struct == &FReflection::GetStruct<FNameComponent>())
        {
            continue;
        }
        const FString DisplayName = MComponentRegistry::GetDisplayName(Part);
        const bool bNameMatches = !Search.IsEmpty() && DisplayName.Contains(Search, ECaseSensitivity::Insensitive);
        const bool bRootPlace = bInstanceRoot && Type.Struct == &FReflection::GetStruct<FTransformComponent>();
        FDetailsComponentView Block;
        Block.Key = Part.Key;
        Block.DisplayName = DisplayName;
        Block.bHasMenu = bHasMenu;
        Block.Struct = Type.Struct;
        Block.Component = Part.Object;
        Block.Context = FEditorFields::MakeContext(Editor);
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
            Block.Context.HiddenProperty = "bEnabled";
        }
        if (!Search.IsEmpty() && !FProperties::HasShown(*Type.Struct, Part.Object, Block.Context))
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

void FDetailsSteps::AddEditHooks(
    FDetailsData& Data, MEditor& Editor, MEntity Entity, const FComponentPart& Part, FDetailsComponentView& Block)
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
        KeepBefore(Data, Editor, Entity, Full, Change);
        FEntityChange Made;
        Made.Path = Full;
        Made.bReset = Change.bReset;
        Made.bFromPrefab = Change.bReset && bFromPrefab;
        const FString Title = Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName);
        FEntityEdits::Record(Data.Edit, Editor, Entity, Data.EditOthers, Title, MoveTemp(Made));
    };
}

void FDetailsSteps::KeepBefore(FDetailsData& Data, MEditor& Editor, MEntity Entity, const FString& Path, const FPropertyEdit& Edit)
{
    const auto IsThis = [&Path](const FPropertyChange& Value)
    {
        return Value.Path == Path;
    };
    if (Data.ChangedNow.ContainsByPredicate(IsThis))
    {
        return;
    }
    FPropertyChange Value;
    Value.Path = Path;
    Value.EnteredNumber = Edit.EnteredNumber;

    // A reset takes the whole value back, so the whole value goes to the others
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Path);
    if (!Edit.bReset && Target.IsOk())
    {
        Value.Before = FPropertyChanges::GetNumbers(*Target);
    }
    Data.ChangedNow.Add(MoveTemp(Value));
}

bool FDetailsSteps::HaveAll(const TArray<MEntity>& Selected, const TArray<FComponentType>& Types, const FStructInfo* Struct)
{
    const FComponentType* const Type = Types.FindByPredicate([Struct](const FComponentType& Candidate)
    {
        return Candidate.Struct == Struct;
    });
    return !Selected.ContainsByPredicate([Type](MEntity Entity)
    {
        return Type == nullptr || Type->Find(Entity) == nullptr;
    });
}

TArray<const void*> FDetailsSteps::FindOthers(const FDetailsData& Data, const MComponentRegistry& Types, const FStructInfo& Struct, FStringView Key)
{
    // All of them have the type, or its block would not show, but the second behavior of a type may be missing
    const FComponentType& Type = *Types.FindByStruct(Struct);
    TArray<const void*> Objects;
    for (const MEntity Other : Data.EditOthers)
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

TArray<MEntity> FDetailsSteps::GetContextEntities(const FDetailsData& Data, MEditor& Editor)
{
    TArray<MEntity> Entities = Editor.GetSelectedEntities();
    if (!Entities.Contains(Data.ContextEntity))
    {
        // The scene's settings are not selected
        return {Data.ContextEntity};
    }
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    Entities.RemoveAll([&Data, &Types](MEntity Entity)
    {
        return FWorldCommands::FindProperty(Types, Entity, Data.ContextPath).IsError();
    });
    return Entities;
}

FMenuItem FDetailsSteps::MakeValueItem(
    const FDetailsData& Data, MEditor& Editor, FStringView Id, const MCommandArguments& Arguments, FStringView Label)
{
    FMenuItem Item = FMenus::Command(Editor, Id, Arguments, Label);
    if (GetContextEntities(Data, Editor).Num() > 1)
    {
        Item.Type = EMenuItemType::Action;
        Item.Action = static_cast<int32>(EDetailsAction::RunForEach);
    }
    return Item;
}

void FDetailsSteps::RunForEach(const FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    const MScopedTransaction Transaction(Editor.GetTransactions(), Item.Label, EChangeSource::Editor);
    for (const MEntity Entity : GetContextEntities(Data, Editor))
    {
        MCommandArguments Arguments = Item.Arguments;
        Arguments.SetArgument("entity", FWorldCommands::GetReference(Entity));
        if (!Editor.RunCommand(Item.CommandId, Arguments).IsSet())
        {
            // It told why, which is the same for the others
            return;
        }
    }
}

FMenuItem FDetailsSteps::GetResetItem(
    const FDetailsData& Data, MEditor& Editor, const FPropertyTarget& Target, const FString& Reference)
{
    // The tooltip names the default
    const FPropertyInfo& Property = *Target.Property;
    const bool bStruct = Property.Type == EPropertyType::Struct;
    FString DefaultText = bStruct || Target.Owner == nullptr || Target.Owner->Defaults == nullptr
        ? FString()
        : FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(Target.Owner->Defaults)));
    if ((Property.Type == EPropertyType::AssetId || Property.Type == EPropertyType::EntityRef)
        && (DefaultText == "\"\"" || DefaultText.Contains("00000000-0000")))
    {
        DefaultText = "None";
    }
    if (Target.Owner == nullptr)
    {
        return FMenus::Unavailable("Reset to Default", "An element of a list has no default.");
    }
    const bool bDiffers = GetContextEntities(Data, Editor).ContainsByPredicate([&Data, &Editor](MEntity Entity)
    {
        const TResult<FPropertyTarget> Each =
            FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Data.ContextPath);
        return Each.IsOk() && !FReflection::IsDefault(*Each->Owner, *Each->Property, Each->Object);
    });
    if (!bDiffers)
    {
        return FMenus::Unavailable("Reset to Default", "It already has that value.");
    }
    FMenuItem Item = MakeValueItem(Data, Editor, "property.reset",
        MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath), "Reset to Default");
    Item.Tooltip = DefaultText.IsEmpty() ? FString() : FString::Format("Reset to Default: {}", FEditorText::Shorten(DefaultText));
    return Item;
}

void FDetailsSteps::AddValueItems(TArray<FMenuItem>& Items, const FDetailsData& Data, MEditor& Editor,
    const FPropertyInfo& Property, const FString& Reference)
{
    Items.Add(FMenus::Action("Copy", EDetailsAction::CopyValue));
    const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
    if (Clipboard.IsEmpty() || !Property.bEditable)
    {
        Items.Add(FMenus::Unavailable("Paste", Property.bEditable ? FStringView("Copy a value first.") : FStringView("It is read-only.")));
        return;
    }
    Items.Add(MakeValueItem(Data, Editor, "property.set",
        MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath).SetArgument("value", Clipboard), "Paste"));
}

void FDetailsSteps::AddComponentItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Entity, const FDetailsComponentView& Block)
{
    const MCommandArguments OnComponent =
        MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Entity)).SetArgument("component", Block.Key);
    Items.Add(FMenus::Command(Editor, "component.reset", OnComponent, "Reset"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "component.copy", OnComponent, "Copy"));
    const FString Copied = FWorldCommands::GetCopiedComponent(SUI::GetClipboard());
    if (Copied == Block.Struct->Name)
    {
        Items.Add(FMenus::Command(Editor, "component.paste", OnComponent, "Paste Values"));
    }
    else
    {
        const FComponentType* const Other = Copied.IsEmpty() ? nullptr : Editor.GetApplication().GetComponentTypes().FindByAnyName(Copied);
        Items.Add(FMenus::Unavailable("Paste Values", Other != nullptr
                ? FString::Format("The copied values are from {}.", Other->Struct->DisplayName)
                : FString::Format("Copy a {} first.", Block.DisplayName)));
    }
    if (!Block.bBehavior)
    {
        return;
    }

    // Behaviors run from top to bottom
    const TArray<MBehavior*> Behaviors = Entity.GetBehaviors();
    Items.Add(FMenus::Separator());
    Items.Add(Behaviors[0] == Block.Component ? FMenus::Unavailable("Move Up", "It is already first.")
                                              : FMenus::Command(Editor, "component.move", MCommandArguments(OnComponent).SetArgument("to", "up"), "Move Up"));
    Items.Add(Behaviors.Last() == Block.Component ? FMenus::Unavailable("Move Down", "It is already last.")
                                                  : FMenus::Command(Editor, "component.move", MCommandArguments(OnComponent).SetArgument("to", "down"), "Move Down"));
}

TOptional<FMenuItem> FDetailsSteps::GetPrefabItem(
    const FDetailsData& Data, MEditor& Editor, const FPropertyTarget& Target, const FString& Reference)
{
    // Several entities have no one prefab, so they go back to the default, as the arrow of the row does
    if (GetContextEntities(Data, Editor).Num() > 1)
    {
        return {};
    }

    // Only on an instance whose prefab has the property; an instance root's place is its own
    const FPrefabLinkComponent* const Link = Data.ContextEntity.FindComponent<FPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Data.ContextPath.StartsWith("Transform."))
    {
        return {};
    }
    MPrefabValues Values(Editor.GetApplication().GetSubsystem<MPrefabLibrary>(), Editor.GetApplication().GetComponentTypes());
    const MEntity Source = Link != nullptr ? Values.Find(*Link) : MEntity();
    const FAssetEntry* const Prefab = Link != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Link->Prefab) : nullptr;
    if (!Source.IsValid() || Prefab == nullptr)
    {
        return {};
    }
    const TResult<FPropertyTarget> PrefabValue =
        FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Source, Data.ContextPath);
    if (PrefabValue.IsError())
    {
        return {};
    }
    const FString Label = FString::Format("Revert to {}", FPath::GetBaseFileName(Prefab->File));
    if (FReflection::IsEqual(*Target.Property, Target.Object, PrefabValue->Object))
    {
        return FMenus::Unavailable(Label, "It already has that value.");
    }
    FMenuItem Item = FMenus::Command(
        Editor, "prefab.revert", MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Data.ContextPath), Label);
    if (Target.Property->Type != EPropertyType::Struct)
    {
        Item.Tooltip = FString::Format("{}: {}", Label,
            FEditorText::Shorten(FPropertyText::WriteValue(*PrefabValue->Property, PrefabValue->Property->GetAddress(PrefabValue->Object))));
    }
    return Item;
}

TResult<FPropertyTarget> FDetailsSteps::FindContext(const FDetailsData& Data, MEditor& Editor)
{
    return FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Data.ContextEntity, Data.ContextPath);
}
