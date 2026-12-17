#include "DetailsPanel/Library/FDetailsSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FEditorText.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Properties/Library/FProperties.h"
#include "Reflection/Library/FPropertyText.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "World/MBehavior.h"

TOptional<TArray<FString>> FDetailsSteps::GetMeshParts(MAssetLoader& Loader, const FAssetId& Mesh)
{
    if (const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh); Data.IsValid())
    {
        return FMeshes::GetPartNames(*Data);
    }
    Loader.RequestMeshData(Mesh);
    return Loader.IsLoading(Mesh) ? TOptional<TArray<FString>>() : TOptional<TArray<FString>>(TArray<FString>());
}

void FDetailsSteps::BeginEdit(FDetailsData& Data, MEditor& Editor, MEntity Entity, FStringView Title)
{
    if (Data.Edit.IsSet() || Editor.IsPlaying())
    {
        return;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    for (const MEntity Other : Data.EditOthers)
    {
        Transactions.Modify(Other);
    }
    FDetailsEdit Edit;
    Edit.Entity = Entity;
    Edit.Reference = FWorldCommands::GetReference(Entity);
    Edit.Others = Data.EditOthers;
    Data.Edit = MoveTemp(Edit);
}

void FDetailsSteps::CancelEdit(FDetailsData& Data, MEditor& Editor)
{
    if (Data.Edit.IsSet())
    {
        Data.Edit.Reset();
        Editor.GetTransactions().Cancel();
    }
}

void FDetailsSteps::EndEdit(FDetailsData& Data, MEditor& Editor)
{
    if (!Data.Edit.IsSet())
    {
        return;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    const FDetailsEdit Ended = MoveTemp(Data.Edit.GetValue());
    Data.Edit.Reset();
    if (!Transactions.IsOpen())
    {
        return;
    }
    if (Ended.Entity.IsValid())
    {
        for (const FString& Line : GetChangeCommands(Editor, Ended))
        {
            Transactions.AddCommand(Line);
        }
    }
    Transactions.End();
}

TArray<FString> FDetailsSteps::GetChangeCommands(MEditor& Editor, const FDetailsEdit& Ended)
{
    TArray<FString> Lines;
    TArray<MEntity> Edited = {Ended.Entity};
    Edited.Append(Ended.Others);
    for (const MEntity Target : Edited)
    {
        if (!Target.IsValid())
        {
            continue;
        }
        const FString Reference = Target == Ended.Entity ? Ended.Reference : FWorldCommands::GetReference(Target);
        for (const FDetailsChange& Change : Ended.Changes)
        {
            const TResult<FPropertyTarget> Property =
                FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Target, Change.Path);
            if (Property.IsError() || Property->Property->Type == EPropertyType::Struct)
            {
                continue;
            }
            const FString Line = Change.bReset
                ? FString::Format("{} --entity={} --path={}", Change.bFromPrefab ? "prefab.revert" : "property.reset",
                      Reference, Change.Path)
                : FString::Format("property.set --entity={} --path={} --value={}", Reference, Change.Path,
                      FPropertyText::WriteValue(*Property->Property, Property->Property->GetAddress(Property->Object)));
            Lines.AddUnique(Line);
        }
    }
    return Lines;
}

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

FDetailsComponentsView FDetailsSteps::BuildComponents(FDetailsData& Data, MEditor& Editor, MEntity Entity, bool bRemovable, bool bFiltered)
{
    FDetailsComponentsView View;
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    const FStringView Search = bFiltered ? Data.Search.View() : FStringView();

    // An instance's values compare with its prefab's; its root's place is its own
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    const MEntity PrefabSource = Link != nullptr ? Application.GetSubsystem<MPrefabLibrary>().FindPath(Link->Prefab, Link->Path) : MEntity();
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
        Block.bRemovable = bRemovable;
        Block.Struct = Type.Struct;
        Block.Component = Part.Object;
        Block.Context.Assets = &Application.GetSubsystem<MAssetRegistry>();
        Block.Context.World = &Editor.GetShownWorld();
        Block.Context.Types = &Types;
        Block.Context.Search = bNameMatches ? FStringView() : Search;
        Block.Context.DescribeAsset = [&Editor](const FAssetEntry& Asset)
        {
            return FAssetThumbnails::Describe(Editor, Asset);
        };
        Block.Context.GetMeshParts = [&Application](const FAssetId& Mesh)
        {
            return GetMeshParts(Application.GetSubsystem<MAssetLoader>(), Mesh);
        };
        Block.Context.OnBrowseAsset = [&Editor](const FAssetId& Asset)
        {
            (void)Editor.RunCommand("content.browse", MCommandArguments().SetArgument("asset", Asset.ToString()));
        };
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
        KeepBefore(Data, Editor, Entity, Full, Change.bReset);

        // The grid writes the values itself, so the world hears of the change here, in play too
        Entity.MarkChanged();
        for (const MEntity Other : Data.EditOthers)
        {
            Other.MarkChanged();
        }
        BeginEdit(Data, Editor, Entity, Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName));
        if (Data.Edit.IsSet())
        {
            FDetailsChange Made;
            Made.Path = Full;
            Made.bReset = Change.bReset;
            Made.bFromPrefab = bFromPrefab;
            Data.Edit->Changes.Add(MoveTemp(Made));
        }
    };
}

void FDetailsSteps::KeepBefore(FDetailsData& Data, MEditor& Editor, MEntity Entity, const FString& Path, bool bReset)
{
    const auto IsThis = [&Path](const FDetailsChangedValue& Value)
    {
        return Value.Path == Path;
    };
    if (Data.ChangedNow.ContainsByPredicate(IsThis))
    {
        return;
    }
    FDetailsChangedValue Value;
    Value.Path = Path;

    // A reset takes the whole value back, so the whole value goes to the others
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Entity, Path);
    if (!bReset && Target.IsOk())
    {
        Value.Before = GetNumbers(*Target);
    }
    Data.ChangedNow.Add(MoveTemp(Value));
}

TArray<float> FDetailsSteps::GetNumbers(const FPropertyTarget& Target)
{
    const void* const Address = Target.Property->GetAddress(Target.Object);
    switch (Target.Property->Type)
    {
    case EPropertyType::Vector2:
    {
        const FVector2& Value = *static_cast<const FVector2*>(Address);
        return {Value.X, Value.Y};
    }
    case EPropertyType::Vector:
    {
        const FVector& Value = *static_cast<const FVector*>(Address);
        return {Value.X, Value.Y, Value.Z};
    }
    case EPropertyType::Rotation:
    {
        const FRotator Value = static_cast<const FQuat*>(Address)->ToRotator();
        return {Value.Roll, Value.Pitch, Value.Yaw};
    }
    default:
        return {};
    }
}

void FDetailsSteps::SetNumbers(const FPropertyTarget& Target, const TArray<float>& Numbers)
{
    void* const Address = Target.Property->GetAddress(Target.Object);
    switch (Target.Property->Type)
    {
    case EPropertyType::Vector2:
        *static_cast<FVector2*>(Address) = FVector2(Numbers[0], Numbers[1]);
        break;
    case EPropertyType::Vector:
        *static_cast<FVector*>(Address) = FVector(Numbers[0], Numbers[1], Numbers[2]);
        break;
    case EPropertyType::Rotation:
    {
        FRotator Value;
        Value.Roll = Numbers[0];
        Value.Pitch = Numbers[1];
        Value.Yaw = Numbers[2];
        *static_cast<FQuat*>(Address) = Value.ToQuat();
        break;
    }
    default:
        break;
    }
}

void FDetailsSteps::CopyChange(const FDetailsChangedValue& Change, const FPropertyTarget& From, const FPropertyTarget& To)
{
    if (Change.Before.IsEmpty())
    {
        FReflection::Copy(*From.Property, To.Object, From.Object);
        return;
    }

    // Typing X leaves the Y and Z of the others alone
    const TArray<float> Now = GetNumbers(From);
    TArray<float> Theirs = GetNumbers(To);
    for (int32 Index = 0; Index < Now.Num(); ++Index)
    {
        if (!FMath::IsNearlyEqual(Now[Index], Change.Before[Index], NumberTolerance))
        {
            Theirs[Index] = Now[Index];
        }
    }
    SetNumbers(To, Theirs);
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

bool FDetailsSteps::IsMixed(const FDetailsData& Data, MEditor& Editor, const FString& Path)
{
    if (Data.RevealedPaths.Contains(Path))
    {
        return false;
    }
    const MComponentRegistry& Registry = Editor.GetApplication().GetComponentTypes();
    const MEntity Main = Editor.GetSelection();
    const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(Registry, Main, Path);
    for (const MEntity Other : Editor.GetSelectedEntities())
    {
        if (Other == Main)
        {
            continue;
        }
        const TResult<FPropertyTarget> Theirs = FWorldCommands::FindProperty(Registry, Other, Path);
        if (Own.IsOk() && Theirs.IsOk() && !FReflection::IsEqual(*Own->Property, Own->Object, Theirs->Object))
        {
            return true;
        }
    }
    return false;
}

FMenuItem FDetailsSteps::GetResetItem(MEditor& Editor, const FPropertyTarget& Target, const FString& Path, const FString& Reference)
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
    if (FReflection::IsDefault(*Target.Owner, Property, Target.Object))
    {
        return FMenus::Unavailable("Reset to Default", "It already has that value.");
    }
    FMenuItem Item =
        FMenus::Command(Editor, "property.reset", MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Path), "Reset to Default");
    Item.Tooltip = DefaultText.IsEmpty() ? FString() : FString::Format("Reset to Default: {}", FEditorText::Shorten(DefaultText));
    return Item;
}

void FDetailsSteps::AddValueItems(TArray<FMenuItem>& Items, MEditor& Editor, const FPropertyInfo& Property,
    const FString& Path, const FString& Reference)
{
    Items.Add(FMenus::Action("Copy", EDetailsAction::CopyValue));
    const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
    if (Clipboard.IsEmpty() || !Property.bEditable)
    {
        Items.Add(FMenus::Unavailable("Paste", Property.bEditable ? FStringView("Copy a value first.") : FStringView("It is read-only.")));
        return;
    }
    Items.Add(FMenus::Command(Editor, "property.set",
        MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Path).SetArgument("value", Clipboard), "Paste"));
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
    // Only on an instance whose prefab has the property; an instance root's place is its own
    const FPrefabLinkComponent* const Link = Data.ContextEntity.FindComponent<FPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Data.ContextPath.StartsWith("Transform."))
    {
        return {};
    }
    const MEntity Source = Link != nullptr ? Editor.GetApplication().GetSubsystem<MPrefabLibrary>().FindPath(Link->Prefab, Link->Path) : MEntity();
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
    const FString Label = FString::Format("Revert to {}", FPath::GetBaseFileName(Prefab->SourcePath));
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
