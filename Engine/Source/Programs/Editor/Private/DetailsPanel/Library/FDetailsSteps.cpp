#include "DetailsPanel/Library/FDetailsSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Common/Library/FEditorText.h"
#include "Common/Library/FProperties.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rendering/MRenderAssets.h"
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
    Data.Edit = FDetailsEdit{.Entity = Entity, .Reference = FWorldCommands::GetReference(Entity), .Others = Data.EditOthers};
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
        if (Ended.bRenamed)
        {
            Transactions.AddCommand(FString::Format("entity.rename --entity={} --name={}", Ended.Reference, Ended.Entity.GetName()));
        }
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
    TArray<MEntity> Edited{Ended.Entity};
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
            if (Property.IsError() || Property->Property->Kind == EPropertyKind::Struct)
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
        MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("component", Name));
}

FDetailsComponentsView FDetailsSteps::BuildComponents(FDetailsData& Data, MEditor& Editor, MEntity Entity, bool bRemovable, bool bFiltered)
{
    FDetailsComponentsView View;
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    const FStringView Search = bFiltered ? Data.Search.View() : FStringView();
    const bool bChangedOnly = bFiltered && Data.bChangedOnly;
    const bool bFilters = !Search.IsEmpty() || bChangedOnly;

    // An instance's values compare with its prefab's; its root's place is its own
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    const MEntity PrefabSource = Link != nullptr ? Application.GetPrefabs().FindPath(Link->Prefab, Link->Path) : MEntity();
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
        const bool bNameMatches = !Search.IsEmpty() && DisplayName.Contains(Search, ECaseSensitivity::Insensitive) && !bChangedOnly;
        const bool bRootPlace = bInstanceRoot && Type.Struct == &FReflection::GetStruct<FTransformComponent>();
        FDetailsComponentView Block{.Key = Part.Key,
            .DisplayName = DisplayName,
            .bRemovable = bRemovable,
            .Struct = Type.Struct,
            .Component = Part.Object};
        Block.Context = {.Assets = &Application.GetAssetRegistry(),
            .World = &Editor.GetShownWorld(),
            .Types = &Types,
            .Search = bNameMatches ? FStringView() : Search,
            .bChangedOnly = bChangedOnly};
        Block.Context.DescribeAsset = [&Editor](const FAssetEntry& Asset)
        {
            return FAssetThumbnails::Describe(Editor.GetThumbnails(), Editor, Asset);
        };
        Block.Context.GetMeshParts = [&Application](const FAssetId& Mesh)
        {
            return GetMeshParts(Application.GetRenderAssets().GetLoader(), Mesh);
        };
        Block.Context.OnBrowseAsset = [&Editor](const FAssetId& Asset)
        {
            (void)Editor.RunCommand("content.browse", MCommandArguments().Set("asset", Asset.ToString()));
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
        if (bFilters && !FProperties::HasShown(*Type.Struct, Part.Object, Block.Context))
        {
            continue;
        }
        Block.bChanged = FProperties::CountChanged(*Type.Struct, Part.Object, Block.Context.Base) > 0;
        Block.bFolded = Data.Folded.Contains(Part.Key) && !bFilters;
        Block.RemoveTooltip = FString::Format("Remove {}", DisplayName);
        AddEditHooks(Data, Editor, Entity, Part, Block);
        View.Components.Add(MoveTemp(Block));
    }
    if (View.Components.IsEmpty() && bFilters)
    {
        View.NoMatchText = bChangedOnly && Search.IsEmpty() ? FString("Every value is at its default.") : FString("No property matches.");
    }
    if (!bFilters)
    {
        View.Others = GetUndescribedComponents(Editor, Entity);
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
        Data.ChangedNow.AddUnique(Full);

        // The grid writes the values itself, so the world hears of the change here, in play too
        Entity.MarkChanged();
        for (const MEntity Other : Data.EditOthers)
        {
            Other.MarkChanged();
        }
        BeginEdit(Data, Editor, Entity, Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName));
        if (Data.Edit.IsSet())
        {
            Data.Edit->Changes.Add({.Path = Full, .bReset = Change.bReset, .bFromPrefab = bFromPrefab});
        }
    };
}

TArray<FString> FDetailsSteps::GetUndescribedComponents(MEditor& Editor, MEntity Entity)
{
    // Behaviors show as their own blocks, and the engine's bookkeeping shows elsewhere
    static constexpr FStringView Hidden[] = {"MEntity", "FParentComponent", "FBehaviorListComponent", "FEntityIdComponent"};
    TArray<FString> Shown;
    for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
    {
        Shown.Add(Type.Struct->Name);
    }
    TArray<FString> Names;
    for (const FString& Name : Editor.GetShownWorld().GetComponentNames(Entity))
    {
        bool bHidden = Shown.Contains(Name);
        for (const FStringView Part : Hidden)
        {
            bHidden = bHidden || Name.Contains(Part);
        }
        if (!bHidden)
        {
            Names.Add(Name);
        }
    }
    return Names;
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
    // The label names the default
    const FPropertyInfo& Property = *Target.Property;
    const bool bStruct = Property.Kind == EPropertyKind::Struct;
    FString DefaultText = bStruct || Target.Owner == nullptr || Target.Owner->Defaults == nullptr
        ? FString()
        : FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(Target.Owner->Defaults)));
    if ((Property.Kind == EPropertyKind::AssetId || Property.Kind == EPropertyKind::EntityRef)
        && (DefaultText == "\"\"" || DefaultText.Contains("00000000-0000")))
    {
        DefaultText = "None";
    }
    DefaultText = FEditorText::Shorten(DefaultText);
    const FString ResetLabel = DefaultText.IsEmpty() ? FString("Reset to Default") : FString::Format("Reset to Default ({})", DefaultText);
    if (Target.Owner == nullptr || FReflection::IsDefault(*Target.Owner, Property, Target.Object))
    {
        return FMenus::Unavailable(ResetLabel,
            Target.Owner == nullptr ? FStringView("An element of a list has no default")
                                    : FStringView("The value is the default already"));
    }
    return FMenus::Command(Editor, "property.reset", MCommandArguments().Set("entity", Reference).Set("path", Path), ResetLabel);
}

void FDetailsSteps::AddValueItems(TArray<FMenuItem>& Items, MEditor& Editor, const FPropertyInfo& Property,
    const FString& Path, const FString& Reference)
{
    Items.Add(FMenus::Action("Copy Value", EDetailsAction::CopyValue));
    const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
    if (Clipboard.IsEmpty() || !Property.bEditable)
    {
        Items.Add(FMenus::Unavailable("Paste Value",
            Property.bEditable ? FStringView("The clipboard is empty") : FStringView("The property is read-only")));
        return;
    }
    Items.Add(FMenus::Command(Editor, "property.set",
        MCommandArguments().Set("entity", Reference).Set("path", Path).Set("value", Clipboard),
        FString::Format("Paste Value ({})", FEditorText::Shorten(Clipboard))));
}

void FDetailsSteps::AddSourceItems(TArray<FMenuItem>& Items, const FPropertyInfo& Property)
{
    Items.Add(FMenus::Action("Copy Property Path", EDetailsAction::CopyPath, false, true, {},
        "The path that property.set and property.reset take"));
    if (Property.SourceFile.IsEmpty())
    {
        Items.Add(FMenus::Unavailable(
            "Show in C++ Source", "This build has no reflection, so it does not know where the member is declared"));
        return;
    }
    const FString Where = FString::Format("{}:{}", Property.SourceFile, Property.SourceLine);
    Items.Add(FMenus::Action("Show in C++ Source", EDetailsAction::ShowSource, false, true, {}, Where));
}

FMenuItem FDetailsSteps::GetPrefabItem(const FDetailsData& Data, MEditor& Editor, const FPropertyTarget& Target, const FString& Reference)
{
    const FPrefabLinkComponent* const Link = Data.ContextEntity.Find<FPrefabLinkComponent>();
    const MEntity Source = Link != nullptr ? Editor.GetApplication().GetPrefabs().FindPath(Link->Prefab, Link->Path) : MEntity();
    const TResult<FPropertyTarget> PrefabValue = Source.IsValid()
        ? FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Source, Data.ContextPath)
        : TResult<FPropertyTarget>(MakeError("none"));
    if (PrefabValue.IsOk() && Target.Property->Kind != EPropertyKind::Struct
        && !FReflection::IsEqual(*Target.Property, Target.Object, PrefabValue->Object))
    {
        return FMenus::Command(Editor, "prefab.revert",
            MCommandArguments().Set("entity", Reference).Set("path", Data.ContextPath),
            FString::Format("Revert to Prefab Value ({})",
                FPropertyText::WriteValue(
                    *PrefabValue->Property, PrefabValue->Property->GetAddress(PrefabValue->Object))));
    }
    return FMenus::Unavailable("Revert to Prefab Value",
        Link == nullptr ? FStringView("The entity is not part of a prefab instance")
                        : FStringView("The value is the prefab's already"));
}

TResult<FPropertyTarget> FDetailsSteps::FindContext(const FDetailsData& Data, MEditor& Editor)
{
    return FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Data.ContextEntity, Data.ContextPath);
}
