#include "Properties/Library/FPropertiesSteps.h"

#include "Assets/FAssetId.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "Properties/Library/FProperties.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

bool FPropertiesSteps::IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base)
{
    return Base != nullptr ? FReflection::IsEqual(Property, Object, Base) : FReflection::IsDefault(Struct, Property, Object);
}

// About the width of a letter of a column's title, in UI pixels
static constexpr float LetterWidth = 6.5f;

bool FPropertiesSteps::IsShown(
    const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const FPropertyGridContext& Context)
{
    if (!Property.bVisible || (!Context.HiddenProperty.IsEmpty() && Property.Name == Context.HiddenProperty))
    {
        return false;
    }
    if (Property.Type == EPropertyType::Struct)
    {
        return FProperties::HasShown(
            *Property.Struct, Property.GetAddress(const_cast<void*>(Object)), MakeInnerContext(Property, Context));
    }
    if (Context.bChangedOnly && IsUnchanged(Struct, Property, Object, Context.Base))
    {
        return false;
    }
    return Context.Search.IsEmpty() || Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive)
        || Property.Category.Contains(Context.Search, ECaseSensitivity::Insensitive);
}

TArray<MEntity> FPropertiesSteps::GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    TArray<MEntity> Choices;
    if (Context.World == nullptr)
    {
        return Choices;
    }
    const FComponentType* const Required = Property.GetRequiredType != nullptr && Context.Types != nullptr
        ? Context.Types->FindComponentType(Property.GetRequiredType().Name)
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
        return Sibling.Name == Row.Property->MeshPartOf && Sibling.Type == EPropertyType::AssetId;
    });
    if (Mesh == nullptr || !Mesh->GetValue<FAssetId>(static_cast<const void*>(Row.Object)).IsValid())
    {
        return TArray<FString>();
    }
    return Context.GetMeshParts(Mesh->GetValue<FAssetId>(static_cast<const void*>(Row.Object)));
}

FString FPropertiesSteps::DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context)
{
    if (Property.Type == EPropertyType::Enum)
    {
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Property.Enum->DisplayNames[Found] : FString::Format("{}", Number);
    }
    if (Property.Type == EPropertyType::EntityRef)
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

void FPropertiesSteps::AddColumns(TArray<FPropertyColumnView>& Columns, FStringView Prefix, const FStructInfo& Struct)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        FString Path = FString::Format("{}{}", Prefix, Property.Name);
        const bool bKnown = Columns.ContainsByPredicate([&Path](const FPropertyColumnView& Column)
        {
            return Column.Path == Path;
        });
        if (!Property.bVisible || bKnown)
        {
            continue;
        }
        if (Property.Type == EPropertyType::Struct)
        {
            AddColumns(Columns, FString::Format("{}.", Path), *Property.Struct);
            continue;
        }
        FPropertyColumnView Column;
        Column.Path = MoveTemp(Path);
        Column.Label = Property.DisplayName;
        Column.Width = FMath::Max(GetColumnWidth(Property), static_cast<float>(Column.Label.Len()) * LetterWidth);
        Columns.Add(MoveTemp(Column));
    }
}

float FPropertiesSteps::GetColumnWidth(const FPropertyInfo& Property)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:
        return 56.0f;
    case EPropertyType::Int32:
        return 80.0f;
    case EPropertyType::Float:
        return Property.ClampMin.IsSet() && Property.ClampMax.IsSet() ? 150.0f : 80.0f;
    case EPropertyType::Vector2:
    case EPropertyType::String:
    case EPropertyType::EntityRef:
        return 150.0f;
    case EPropertyType::Vector:
    case EPropertyType::Rotation:
        return 220.0f;
    case EPropertyType::AssetId:
        return 180.0f;
    case EPropertyType::Name:
    case EPropertyType::Color:
    case EPropertyType::Curve:
    case EPropertyType::Enum:
        return 120.0f;
    case EPropertyType::Struct:
    case EPropertyType::List:
        return 90.0f;
    }
    return 90.0f;
}

FName FPropertiesSteps::GetAssetType(const FPropertyInfo& Property)
{
    return FName::FromRuntime(Property.AssetType);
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
    FPropertyRowView Row;
    Row.Label = FString::Format("{:{}}[{}]", "", Depth * 3, Index);
    Row.Path = FString::Format("{}[{}]", ListPath, Index);
    Row.Id = FString::Format("{}.{}", ListId, Index);
    Row.Property = &List.Element;
    Row.Object = Element;
    Row.Value = Element;
    Row.ElementIndex = Index;
    Row.List = &List;
    Row.ListValue = ListValue;
    Row.ListPath = FString(ListPath);
    if (List.Element.Type != EPropertyType::Struct)
    {
        Rows.Add(MoveTemp(Row));
        return;
    }

    // A struct element compares its values with its type's defaults
    Row.Type = EPropertyRow::Struct;
    Row.Text = List.Element.Struct->DisplayName;
    Row.bChanged = FProperties::CountChanged(*List.Element.Struct, Element) > 0;
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    Rows.Add(MoveTemp(Row));
    FPropertyGridContext Inner = Context;
    Inner.HiddenProperty = {};
    Inner.Search = {};
    Inner.Base = nullptr;
    AddRows(Rows, InnerId, InnerPrefix, *List.Element.Struct, Element, Inner, Depth + 1);
}

void FPropertiesSteps::AddStructRows(
    TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
{
    const FPropertyInfo& Property = *Row.Property;
    const FPropertyGridContext Inner = MakeInnerContext(Property, Context);
    Row.Type = EPropertyRow::Struct;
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
    Row.Type = EPropertyRow::List;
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
        Row.Type = EPropertyRow::ReadOnly;
        Row.Text = DescribeReadOnly(Property, Row.Value, Context);
        Row.bTransient = Property.bTransient;
    }
    else if (Context.IsMixed && Context.IsMixed(Row.Path))
    {
        Row.Type = EPropertyRow::Mixed;
    }
    Rows.Add(MoveTemp(Row));
}

void FPropertiesSteps::AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
    const FStructInfo& Struct, const FPropertyInfo& Property, void* Object, const FPropertyGridContext& Context,
    int32 Depth)
{
    FPropertyRowView Row;
    Row.Label = FString::Format("{:{}}{}", "", Depth * 3, Property.DisplayName);
    Row.Tooltip = Property.Tooltip;
    Row.Path = FString::Format("{}{}", PathPrefix, Property.Name);
    Row.Id = FString::Format("{}.{}", Id, Property.Name);
    Row.Property = &Property;
    Row.Struct = &Struct;
    Row.Object = Object;
    Row.Value = Property.GetAddress(Object);
    Row.Base = Context.Base;
    if (Property.Type == EPropertyType::Struct)
    {
        AddStructRows(Rows, MoveTemp(Row), Context, Depth);
    }
    else if (Property.Type == EPropertyType::List && Property.bEditable && !(Context.IsMixed && Context.IsMixed(Row.Path)))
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
    // Properties without a category first, then each category under its header
    TArray<FString> Categories = {FString()};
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
                FPropertyRowView Header;
                Header.Type = EPropertyRow::Category;
                Header.Label = Category.ToUpper();
                Rows.Add(MoveTemp(Header));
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
    const FAssetEntry* const Entry = Context.Assets != nullptr && Asset.IsValid() ? Context.Assets->FindAsset(Asset) : nullptr;
    View.bMissing = Asset.IsValid() && Entry == nullptr;
    View.Label = !Asset.IsValid()
        ? FString("None")
        : (Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Missing"));
    View.Tooltip = View.bMissing
        ? FString::Format("Missing asset {}: it was deleted, or its .meta file is gone.", Asset.ToString())
        : Entry != nullptr ? Context.Assets->Describe(*Entry)
                           : FString();
    View.SearchHint = FString("Search assets");
    View.Choices.Add(FString("None"));
    View.Chosen = Asset.IsValid() ? IndexNone : 0;
    const bool bPictured = static_cast<bool>(Context.DescribeAsset);
    if (bPictured)
    {
        FAssetThumbnailView NoAsset;
        NoAsset.Color = FColor::FromHex(0x8A919E);
        NoAsset.Background = FColor::FromHex(0x1B1E24);
        NoAsset.Icon = EUIIcon::X;
        View.Thumbnails.Add(MoveTemp(NoAsset));
        View.Notes.Add(Property.AssetType.IsEmpty() ? FString("No asset") : FString::Format("No {}", Property.AssetType));
        View.Paths.Add(FString());
        if (Entry != nullptr)
        {
            View.Current = Context.DescribeAsset(*Entry);
        }
    }
    for (const FAssetEntry& Candidate : GetAssetChoices(Property, Context))
    {
        View.Chosen = Candidate.Id == Asset ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(MAssetRegistry::GetDisplayName(Candidate));
        if (bPictured)
        {
            View.Thumbnails.Add(Context.DescribeAsset(Candidate));
            View.Notes.Add(Context.Assets->GetLabel(Candidate.Type));
            View.Paths.Add(Context.Assets->GetDisplayPath(Candidate));
        }
    }
}

TOptional<TArray<FString>> FPropertiesSteps::GetTextChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    return Context.GetChoices ? Context.GetChoices(Row) : TOptional<TArray<FString>>();
}

void FPropertiesSteps::DescribeTextPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const TArray<FString>& Choices)
{
    const FString& Text = FProperties::Read<FString>(Row);
    View.Choices.Add(FString("None"));
    View.Choices.Append(Choices);
    View.Chosen = Text.IsEmpty() ? 0 : View.Choices.Find(Text);
    View.bMissing = View.Chosen == IndexNone;
    View.Label = Text.IsEmpty() ? FString("None") : Text;
    View.Tooltip = View.bMissing ? FString("Nothing has this name") : Row.Tooltip;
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
    View.SearchHint = FString("Search entities");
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
    const FName Type = GetAssetType(Property);
    for (const FAssetEntry& Candidate : Context.Assets->GetEntries())
    {
        if (Type.IsEmpty() || Candidate.Type == Type)
        {
            Choices.Add(Candidate);
        }
    }
    Choices.Sort([](const FAssetEntry& A, const FAssetEntry& B)
    {
        return MAssetRegistry::GetDisplayName(A) < MAssetRegistry::GetDisplayName(B);
    });
    return Choices;
}
