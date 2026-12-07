#include "Common/Library/FPropertiesSteps.h"

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Common/Library/FProperties.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

bool FPropertiesSteps::IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base)
{
    return Base != nullptr ? FReflection::IsEqual(Property, Object, Base) : FReflection::IsDefault(Struct, Property, Object);
}

bool FPropertiesSteps::IsShown(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object,
    const FPropertyGridContext& Context)
{
    if (!Property.bVisible || (!Context.HiddenProperty.IsEmpty() && Property.Name == Context.HiddenProperty))
    {
        return false;
    }
    if (Property.Kind == EPropertyKind::Struct)
    {
        return FProperties::HasShown(
            *Property.Struct, Property.GetAddress(const_cast<void*>(Object)), MakeInnerContext(Property, Context));
    }
    const bool bSearch = Context.Search.IsEmpty()
        || Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive)
        || Property.Category.Contains(Context.Search, ECaseSensitivity::Insensitive);
    return bSearch && (!Context.bChangedOnly || !IsUnchanged(Struct, Property, Object, Context.Base));
}

TArray<MEntity> FPropertiesSteps::GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    TArray<MEntity> Choices;
    if (Context.World == nullptr)
    {
        return Choices;
    }
    const FComponentType* const Required = Property.GetRequiredType != nullptr && Context.Types != nullptr
        ? Context.Types->Find(Property.GetRequiredType().Name)
        : nullptr;
    for (const MEntity Candidate : Context.World->GetAuthoredEntities())
    {
        if (Required == nullptr || Required->Find(Candidate) != nullptr)
        {
            Choices.Add(Candidate);
        }
    }
    return Choices;
}

TOptional<TArray<FString>> FPropertiesSteps::GetPartChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    if (!Context.GetMeshParts || Row.Struct == nullptr || Row.Object == nullptr)
    {
        return TArray<FString>();
    }
    const FPropertyInfo* const Mesh = Row.Struct->Properties.FindByPredicate([&Row](const FPropertyInfo& Sibling)
    {
        return Sibling.Name == Row.Property->MeshPartOf && Sibling.Kind == EPropertyKind::AssetId;
    });
    if (Mesh == nullptr || !Mesh->Get<FAssetId>(static_cast<const void*>(Row.Object)).IsValid())
    {
        return TArray<FString>();
    }
    return Context.GetMeshParts(Mesh->Get<FAssetId>(static_cast<const void*>(Row.Object)));
}

FString FPropertiesSteps::DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context)
{
    if (Property.Kind == EPropertyKind::Enum)
    {
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Property.Enum->DisplayNames[Found] : FString::Format("{}", Number);
    }
    if (Property.Kind == EPropertyKind::EntityRef)
    {
        const MEntity Entity = Context.World != nullptr ? static_cast<const FEntityRef*>(Value)->Resolve(*Context.World) : MEntity();
        return Entity.IsValid() ? FString(Entity.GetName()) : FString("None");
    }
    return FPropertyText::WriteValue(Property, Value);
}

bool FPropertiesSteps::IsConditionShown(const FStructInfo& Struct, const FPropertyInfo& Property,
    const void* Object, FStringView PathPrefix, const FPropertyGridContext& Context)
{
    if (FReflection::IsConditionMet(Struct, Property, Object))
    {
        return true;
    }
    const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
    return Context.IsMixed && Context.IsMixed(FString::Format("{}{}", PathPrefix, Sibling.Name));
}

FPropertyGridContext FPropertiesSteps::MakeInnerContext(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    FPropertyGridContext Inner = Context;
    Inner.HiddenProperty = {};
    Inner.Search = Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive) ? FStringView() : Context.Search;
    Inner.Base = Context.Base != nullptr ? Property.GetAddress(const_cast<void*>(Context.Base)) : nullptr;
    return Inner;
}

TOptional<EAssetType> FPropertiesSteps::GetAssetKind(const FPropertyInfo& Property)
{
    return Property.AssetType.IsEmpty() ? TOptional<EAssetType>() : FAssetTypes::FromName(Property.AssetType);
}

void FPropertiesSteps::NotifyBeforeEdit(const FPropertyEditFunction& OnBeforeEdit, const FPropertyEdit& Edit)
{
    if (OnBeforeEdit)
    {
        OnBeforeEdit(Edit);
    }
}

void FPropertiesSteps::AddElementRows(TArray<FPropertyRowView>& Rows, FStringView ListId, FStringView ListPath,
    const FListInfo& List, void* ListValue, int32 Index, const FPropertyGridContext& Context, int32 Depth)
{
    void* const Element = List.GetElement(ListValue, Index);
    FPropertyRowView Row{.Label = FString::Format("{:{}}[{}]", "", Depth * 3, Index)};
    Row.Path = FString::Format("{}[{}]", ListPath, Index);
    Row.Id = FString::Format("{}.{}", ListId, Index);
    Row.Property = &List.Element;
    Row.Object = Element;
    Row.Value = Element;
    Row.ElementIndex = Index;
    Row.List = &List;
    Row.ListValue = ListValue;
    Row.ListPath = FString(ListPath);
    if (List.Element.Kind != EPropertyKind::Struct)
    {
        Rows.Add(MoveTemp(Row));
        return;
    }

    // A struct element compares its values with its type's defaults
    Row.Kind = EPropertyRow::Struct;
    Row.Text = List.Element.Struct->DisplayName;
    Row.bChanged = FProperties::CountChanged(*List.Element.Struct, Element) > 0;
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    Rows.Add(MoveTemp(Row));
    FPropertyGridContext Inner = Context;
    Inner.HiddenProperty = {};
    Inner.Search = {};
    Inner.bChangedOnly = false;
    Inner.Base = nullptr;
    AddRows(Rows, InnerId, InnerPrefix, *List.Element.Struct, Element, Inner, Depth + 1);
}

void FPropertiesSteps::AddStructRows(
    TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
{
    const FPropertyInfo& Property = *Row.Property;
    const FPropertyGridContext Inner = MakeInnerContext(Property, Context);
    Row.Kind = EPropertyRow::Struct;
    Row.bChanged = FProperties::CountChanged(*Property.Struct, Row.Value, Inner.Base) > 0;
    Row.Text = Property.Struct->DisplayName;
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    void* const InnerObject = Row.Value;
    Rows.Add(MoveTemp(Row));
    AddRows(Rows, InnerId, InnerPrefix, *Property.Struct, InnerObject, Inner, Depth + 1);
}

void FPropertiesSteps::AddListRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
{
    const FListInfo& List = *Row.Property->List;
    const int32 Count = List.GetNum(Row.Value);
    Row.Kind = EPropertyRow::List;
    Row.bChanged = !IsUnchanged(*Row.Struct, *Row.Property, Row.Object, Context.Base);
    Row.Text = FString::FormatCount(Count, "item", "items");
    Row.ResetTooltip = FString(Context.Base != nullptr ? FStringView("Back to the prefab's list")
                                                       : FStringView("Back to the default list"));
    const FString ListPath = Row.Path;
    const FString ListId = Row.Id;
    void* const ListValue = Row.Value;
    Rows.Add(MoveTemp(Row));
    for (int32 Index = 0; Index < Count; ++Index)
    {
        AddElementRows(Rows, ListId, ListPath, List, ListValue, Index, Context, Depth + 1);
    }
}

void FPropertiesSteps::AddValueRow(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context)
{
    const FPropertyInfo& Property = *Row.Property;
    Row.bChanged = !IsUnchanged(*Row.Struct, Property, Row.Object, Context.Base);
    Row.ResetTooltip = FString(Context.Base != nullptr ? FStringView("Back to the prefab's value")
                                                       : FStringView("Back to the default value"));
    if (!Property.bEditable)
    {
        Row.Kind = EPropertyRow::ReadOnly;
        Row.Text = DescribeReadOnly(Property, Row.Value, Context);
        Row.bTransient = Property.bTransient;
    }
    else if (Context.IsMixed && Context.IsMixed(Row.Path))
    {
        Row.Kind = EPropertyRow::Mixed;
    }
    Rows.Add(MoveTemp(Row));
}

void FPropertiesSteps::AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
    const FStructInfo& Struct, const FPropertyInfo& Property, void* Object, const FPropertyGridContext& Context,
    int32 Depth)
{
    FPropertyRowView Row{.Label = FString::Format("{:{}}{}", "", Depth * 3, Property.DisplayName), .Tooltip = Property.Tooltip};
    Row.Path = FString::Format("{}{}", PathPrefix, Property.Name);
    Row.Id = FString::Format("{}.{}", Id, Property.Name);
    Row.Property = &Property;
    Row.Struct = &Struct;
    Row.Object = Object;
    Row.Value = Property.GetAddress(Object);
    Row.Base = Context.Base;
    if (Property.Kind == EPropertyKind::Struct)
    {
        AddStructRows(Rows, MoveTemp(Row), Context, Depth);
    }
    else if (Property.Kind == EPropertyKind::List && Property.bEditable && !(Context.IsMixed && Context.IsMixed(Row.Path)))
    {
        AddListRows(Rows, MoveTemp(Row), Context, Depth);
    }
    else
    {
        AddValueRow(Rows, MoveTemp(Row), Context);
    }
}

void FPropertiesSteps::AddRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
    const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth)
{
    // The properties without a category first, then each category under its header, in the order they first appear
    TArray<FString> Categories{FString()};
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        Categories.AddUnique(Property.Category);
    }
    for (const FString& Category : Categories)
    {
        bool bHeaderAdded = Category.IsEmpty();
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (Property.Category != Category || !IsShown(Struct, Property, Object, Context)
                || !IsConditionShown(Struct, Property, Object, PathPrefix, Context))
            {
                continue;
            }
            if (!bHeaderAdded)
            {
                Rows.Add({.Kind = EPropertyRow::Category, .Label = FString::Format("CATEGORY \xC2\xB7 {}", Category.ToUpper())});
                bHeaderAdded = true;
            }
            AddPropertyRows(Rows, Id, PathPrefix, Struct, Property, Object, Context, Depth);
        }
    }
}

void FPropertiesSteps::DescribeEnumPicker(FPropertyPickerView& View, const FPropertyRowView& Row)
{
    const FEnumInfo& Enum = *Row.Property->Enum;
    View.Chosen = Enum.Find(Enum.GetValue(Row.Value));
    View.Label = View.Chosen != IndexNone ? Enum.DisplayNames[View.Chosen] : FString("?");
    View.Choices = Enum.DisplayNames;
}

void FPropertiesSteps::DescribeAssetPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FPropertyInfo& Property = *Row.Property;
    const FAssetId& Asset = FProperties::Read<FAssetId>(Row);
    const FAssetEntry* const Entry = Context.Assets != nullptr && Asset.IsValid() ? Context.Assets->Find(Asset) : nullptr;
    View.bMissing = Asset.IsValid() && Entry == nullptr;
    View.Label = !Asset.IsValid()
        ? FString("None")
        : (Entry != nullptr ? FPath::GetFileName(Entry->SourcePath)
                            : FString::Format("Missing \xC2\xB7 {}", Asset.ToString().Left(8)));
    View.Tooltip = View.bMissing ? FString("No asset has this id: it was deleted, or its .meta file is gone")
                                 : FString("An asset, kept by its id, so it survives renames and moves");
    View.Choices.Add(FString("None"));
    View.Chosen = Asset.IsValid() ? IndexNone : 0;
    const bool bPictured = static_cast<bool>(Context.DescribeAsset);
    if (bPictured)
    {
        View.Thumbnails.Add(FAssetThumbnailView{
            .Color = FColor::FromHex(0x8A919E), .Background = FColor::FromHex(0x1B1E24), .Icon = EUIIcon::Close});
        View.Notes.Add(Property.AssetType.IsEmpty() ? FString("No asset") : FString::Format("No {}", Property.AssetType));
        if (Entry != nullptr)
        {
            View.Current = Context.DescribeAsset(*Entry);
        }
    }
    for (const FAssetEntry& Candidate : GetAssetChoices(Property, Context))
    {
        View.Chosen = Candidate.Id == Asset ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(FPath::GetFileName(Candidate.SourcePath));
        if (bPictured)
        {
            View.Thumbnails.Add(Context.DescribeAsset(Candidate));
            View.Notes.Add(
                FString(Candidate.Type == EAssetType::InputActions ? FStringView("Input")
                                                                   : FAssetTypes::GetName(Candidate.Type)));
        }
    }
}

void FPropertiesSteps::DescribePartPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FString& Part = FProperties::Read<FString>(Row);
    const TOptional<TArray<FString>> Parts = GetPartChoices(Row, Context);
    View.Choices.Add(FString("Body"));
    View.Choices.Append(Parts.Get(TArray<FString>()));
    View.Chosen = Part.IsEmpty() ? 0 : View.Choices.IndexOfByPredicate([&Part](const FString& Choice)
    {
        return Choice.Equals(Part, ECaseSensitivity::Insensitive);
    });
    View.bMissing = Parts.IsSet() && View.Chosen == IndexNone;
    View.Label = Part.IsEmpty() ? FString("Body") : Part;
    View.Tooltip = View.bMissing
        ? FString("The mesh has no part with this name, so nothing is drawn")
        : FString("Body draws the mesh without its parts; a part draws only that piece, moved by this entity");
}

void FPropertiesSteps::DescribeEntityPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FEntityRef& Reference = FProperties::Read<FEntityRef>(Row);
    const MEntity Entity = Context.World != nullptr ? Reference.Resolve(*Context.World) : MEntity();
    View.bMissing = Reference.IsSet() && !Entity.IsValid();
    View.Label = !Reference.IsSet() ? FString("None") : (Entity.IsValid() ? FString(Entity.GetName()) : FString("Missing entity"));
    View.Tooltip = View.bMissing ? FString("No entity of this world has this id")
                                 : FString("An entity, kept by its id, so it survives renames, saving and Play");
    View.Choices.Add(FString("None"));
    View.Chosen = Reference.IsSet() ? IndexNone : 0;
    for (const MEntity Candidate : GetEntityChoices(*Row.Property, Context))
    {
        View.Chosen = Candidate == Entity ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(FString::Format("{}##{}", Candidate.GetName(), Candidate.GetNumber()));
    }
}

TArray<FAssetEntry> FPropertiesSteps::GetAssetChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    TArray<FAssetEntry> Choices;
    if (Context.Assets == nullptr)
    {
        return Choices;
    }
    const TOptional<EAssetType> Kind = GetAssetKind(Property);
    for (const FAssetEntry& Candidate : Context.Assets->GetEntries())
    {
        if (!Kind.IsSet() || Candidate.Type == Kind.GetValue())
        {
            Choices.Add(Candidate);
        }
    }
    Choices.Sort([](const FAssetEntry& A, const FAssetEntry& B)
    {
        return FPath::GetFileName(A.SourcePath) < FPath::GetFileName(B.SourcePath);
    });
    return Choices;
}
