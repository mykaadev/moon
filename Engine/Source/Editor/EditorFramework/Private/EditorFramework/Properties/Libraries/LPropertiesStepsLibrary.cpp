#include "EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetId.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FEntityRef.h"

/** The most entries of a menu without a search */
static constexpr int32 MaxWithoutSearch = 10;

bool LPropertiesStepsLibrary::IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base)
{
    return Base != nullptr ? LReflectionLibrary::IsEqual(Property, Object, Base) : LReflectionLibrary::IsDefault(Struct, Property, Object);
}

// About the width of a letter of a column's title, in UI pixels
static constexpr float LetterWidth = 6.5f;

bool LPropertiesStepsLibrary::IsShown(
    const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const FPropertyGridContext& Context)
{
    const auto IsProperty = [&Property](FStringView Name) { return Property.Name == Name; };
    if (!Property.bVisible || Context.HiddenProperties.ContainsByPredicate(IsProperty))
    {
        return false;
    }
    if (Property.Type == EPropertyType::Struct)
    {
        return LPropertiesLibrary::HasShown(
            *Property.Struct, Property.GetAddress(const_cast<void*>(Object)), MakeInnerContext(Property, Context));
    }
    if (Context.bChangedOnly && IsUnchanged(Struct, Property, Object, Context.Base))
    {
        return false;
    }
    if (LTextSearchLibrary::Matches(Context.Search, {Property.DisplayName, Property.Category}))
    {
        return true;
    }

    // A value of any type shows for a property of its type too
    const FAnyValue* const Any = Property.Type == EPropertyType::AnyOf ? &Property.GetValue<FAnyValue>(Object) : nullptr;
    if (Any == nullptr || !Any->IsSet())
    {
        return false;
    }
    FPropertyGridContext Inner = MakeInnerContext(Property, Context);
    Inner.bChangedOnly = false;
    return LPropertiesLibrary::HasShown(*Any->GetStruct(), Any->GetAddress(), Inner);
}

TArray<FEntity> LPropertiesStepsLibrary::GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    TArray<FEntity> Choices;
    if (Context.World == nullptr)
    {
        return Choices;
    }
    const FComponentType* const Required = Property.GetRequiredType != nullptr && Context.Types != nullptr
        ? Context.Types->FindComponentType(Property.GetRequiredType().Name)
        : nullptr;
    for (const FEntity Candidate : Context.World->GetAuthoredEntities())
    {
        if (Required == nullptr || Required->Find(Candidate) != nullptr)
        {
            Choices.Add(Candidate);
        }
    }
    return Choices;
}

TOptional<TArray<FString>> LPropertiesStepsLibrary::GetPartChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context)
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

FString LPropertiesStepsLibrary::DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context)
{
    if (Property.Type == EPropertyType::Enum)
    {
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Property.Enum->DisplayNames[Found] : FString::Format("{}", Number);
    }
    if (Property.Type == EPropertyType::EntityRef)
    {
        const FEntity Entity = Context.World != nullptr ? static_cast<const FEntityRef*>(Value)->Resolve(*Context.World) : FEntity();
        return Entity.IsValid() ? FString(Entity.GetName()) : FString("None");
    }
    if (Property.Type == EPropertyType::AnyOf)
    {
        return DescribeAny(*static_cast<const FAnyValue*>(Value), Context);
    }
    return LPropertyTextLibrary::WriteValue(Property, Value);
}

bool LPropertiesStepsLibrary::IsConditionShown(const FStructInfo& Struct, const FPropertyInfo& Property,
    const void* Object, FStringView PathPrefix, const FPropertyGridContext& Context)
{
    if (LReflectionLibrary::IsConditionMet(Struct, Property, Object))
    {
        return true;
    }
    const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
    return Context.IsMixed && Context.IsMixed(FString::Format("{}{}", PathPrefix, Sibling.Name));
}

bool LPropertiesStepsLibrary::IsUntouched(const FStructInfo& Struct, const FPropertyInfo& Property,
    const void* Object, const void* Base, FStringView Path, const FPropertyGridContext& Context)
{
    if (Property.Type != EPropertyType::Struct)
    {
        const bool bDiffers = (Context.IsMixed && Context.IsMixed(Path)) || (Context.IsRevealedMixed && Context.IsRevealedMixed(Path));
        return !bDiffers && IsUnchanged(Struct, Property, Object, Base);
    }
    const void* const Inner = Property.GetAddress(const_cast<void*>(Object));
    const void* const InnerBase = Base != nullptr ? Property.GetAddress(const_cast<void*>(Base)) : nullptr;
    for (const FPropertyInfo& Each : Property.Struct->Properties)
    {
        if (Each.bVisible && !IsUntouched(*Property.Struct, Each, Inner, InnerBase, FString::Format("{}.{}", Path, Each.Name), Context))
        {
            return false;
        }
    }
    return true;
}

void LPropertiesStepsLibrary::AddMoreRow(TArray<FPropertyRowView>& Rows, FString&& MoreId, const TArray<FString>& Advanced, bool bOpened, int32 Depth)
{
    FPropertyRowView Row;
    Row.Type = EPropertyRow::More;
    Row.Label = bOpened ? FString("Less") : FString::Format("{} More", Advanced.Num());
    Row.Tooltip = FString::Format("{} what is rarely needed: {}", bOpened ? "Hide" : "Show", FString::Join(Advanced, ", "));
    Row.Id = MoveTemp(MoreId);
    Row.bOpened = bOpened;
    Row.Depth = Depth;
    Rows.Add(MoveTemp(Row));
}

FPropertyGridContext LPropertiesStepsLibrary::MakeInnerContext(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    FPropertyGridContext Inner = Context;
    Inner.HiddenProperties.Clear();
    Inner.Search = LTextSearchLibrary::Matches(Context.Search, {Property.DisplayName}) ? FStringView() : Context.Search;
    Inner.Base = Context.Base != nullptr ? Property.GetAddress(const_cast<void*>(Context.Base)) : nullptr;
    return Inner;
}

void LPropertiesStepsLibrary::AddColumns(TArray<FPropertyColumnView>& Columns, FStringView Prefix, const FStructInfo& Struct)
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
        Column.Width = LMathLibrary::Max(GetColumnWidth(Property), static_cast<float>(Column.Label.Len()) * LetterWidth);
        Columns.Add(MoveTemp(Column));
    }
}

float LPropertiesStepsLibrary::GetColumnWidth(const FPropertyInfo& Property)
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
    case EPropertyType::AnyOf:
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

FName LPropertiesStepsLibrary::GetAssetType(const FPropertyInfo& Property)
{
    return FName::FromRuntime(Property.AssetType);
}

void LPropertiesStepsLibrary::NotifyBeforeEdit(const FPropertyEditFunction& OnBeforeEdit, const FPropertyEdit& Edit)
{
    if (OnBeforeEdit)
    {
        OnBeforeEdit(Edit);
    }
}

void LPropertiesStepsLibrary::AddElementRows(TArray<FPropertyRowView>& Rows, FStringView ListId, FStringView ListPath,
    const FListInfo& List, void* ListValue, int32 Index, const FPropertyGridContext& Context, int32 Depth)
{
    void* const Element = List.GetElement(ListValue, Index);
    FPropertyRowView Row;
    Row.Label = FString::Format("[{}]", Index);
    Row.Depth = Depth;
    Row.Path = FString::Format("{}[{}]", ListPath, Index);
    Row.Id = FString::Format("{}.{}", ListId, Index);
    Row.Property = &List.Element;
    Row.Object = Element;
    Row.Value = Element;
    Row.ElementIndex = Index;
    Row.WholeStruct = Context.WholeStruct;
    Row.Whole = Context.Whole;
    Row.List = &List;
    Row.ListValue = ListValue;
    Row.ListPath = FString(ListPath);
    FPropertyGridContext Inner = Context;
    Inner.HiddenProperties.Clear();
    Inner.Search = {};
    Inner.Base = nullptr;
    if (List.Element.Type == EPropertyType::AnyOf)
    {
        AddAnyRows(Rows, MoveTemp(Row), MoveTemp(Inner), Depth);
        return;
    }
    if (List.Element.Type != EPropertyType::Struct)
    {
        Rows.Add(MoveTemp(Row));
        return;
    }

    // A struct element compares its values with its type's defaults
    Row.Type = EPropertyRow::Struct;

    // What has a name says it, so that a person finds it in a long list
    const FPropertyInfo* const Name = LReflectionLibrary::FindProperty(*List.Element.Struct, "Name");
    const FString Named = Name != nullptr && Name->Type == EPropertyType::String ? Name->GetValue<FString>(Element) : FString();
    Row.Label = Named.IsEmpty() ? Row.Label : Named;
    Row.Text = List.Element.Struct->DisplayName;
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    Rows.Add(MoveTemp(Row));
    AddRows(Rows, InnerId, InnerPrefix, *List.Element.Struct, Element, Inner, Depth + 1);
}

void LPropertiesStepsLibrary::AddStructRows(
    TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
{
    const FPropertyInfo& Property = *Row.Property;
    if (Context.Fields != nullptr && Context.Fields->FindField(*Property.Struct) != nullptr)
    {
        AddValueRow(Rows, MoveTemp(Row), Context);
        return;
    }
    const FPropertyGridContext Inner = MakeInnerContext(Property, Context);
    Row.Type = EPropertyRow::Struct;
    Row.Text = Property.Struct->DisplayName;
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    void* const InnerObject = Row.Value;
    Rows.Add(MoveTemp(Row));
    AddRows(Rows, InnerId, InnerPrefix, *Property.Struct, InnerObject, Inner, Depth + 1);
}

void LPropertiesStepsLibrary::AddListRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
{
    const FListInfo& List = *Row.Property->List;
    const int32 Count = List.GetNum(Row.Value);
    Row.Type = EPropertyRow::List;
    Row.bChanged = !IsUnchanged(*Row.Struct, *Row.Property, Row.Object, Context.Base);
    Row.Text = FString::FormatCount(Count, "item", "items");
    Row.bFolds = Count > 0;
    Row.ResetTooltip = FString(Context.Base != nullptr ? FStringView("Back to the list it is based on")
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

void LPropertiesStepsLibrary::AddAnyRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, FPropertyGridContext Inner, int32 Depth)
{
    FAnyValue& Value = *static_cast<FAnyValue*>(Row.Value);
    Row.Type = EPropertyRow::AnyOf;
    Row.Text = DescribeAny(Value, Inner);
    const FString InnerPrefix = FString::Format("{}.", Row.Path);
    const FString InnerId = Row.Id;
    const int32 Place = Rows.Num();
    FPropertyRowView Kept = Row;
    Rows.Add(MoveTemp(Row));
    if (!Value.GetProblem().IsEmpty())
    {
        Kept.Type = EPropertyRow::ReadOnly;
        Kept.Label = FString("Kept as Text");
        Kept.Tooltip = FString::Format("The file {}. This text has no effect, but saving writes it back.", Value.GetProblem());
        Kept.Id = FString::Format("{}.Kept", InnerId);
        Kept.Text = Value.GetKeptText();
        Kept.Depth = Depth + 1;
        Kept.ElementIndex = IndexNone;
        Rows.Add(MoveTemp(Kept));
    }
    if (Value.IsSet())
    {
        // The values compare with those of a base only when it holds the same type
        const FAnyValue* const Base = static_cast<const FAnyValue*>(Inner.Base);
        Inner.Base = Base != nullptr && Base->GetStruct() == Value.GetStruct() ? Base->GetAddress() : nullptr;
        AddRows(Rows, InnerId, InnerPrefix, *Value.GetStruct(), Value.GetAddress(), Inner, Depth + 1);
    }
    Rows[Place].bFolds = Rows.Num() > Place + 1;
}

FString LPropertiesStepsLibrary::DescribeAny(const FAnyValue& Value, const FPropertyGridContext& Context)
{
    if (!Value.IsSet())
    {
        return Value.GetKeptText().IsEmpty()
            ? FString("None")
            : FTomlNode::ParseValue(Value.GetKeptText())[FKindEntry::TypeKey].GetString().Get(FString("Unreadable"));
    }

    // The first two values that say something short
    static constexpr int32 MaxValues = 2;
    static constexpr int32 MaxLength = 24;
    const FStructInfo& Struct = *Value.GetStruct();
    TArray<FString> Values;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const bool bPlain = Property.Type != EPropertyType::Struct && Property.Type != EPropertyType::List && Property.Type != EPropertyType::Curve;
        if (!bPlain || !Property.bVisible || Values.Num() == MaxValues || LReflectionLibrary::IsDefault(Struct, Property, Value.GetAddress()))
        {
            continue;
        }
        const void* const Address = Property.GetAddress(const_cast<void*>(Value.GetAddress()));
        const FString Text = Property.Type == EPropertyType::AssetId
            ? LPropertiesLibrary::DescribeAssetField(*static_cast<const FAssetId*>(Address), Context).Label
            : DescribeReadOnly(Property, Address, Context);
        if (Text.Len() <= MaxLength)
        {
            Values.Add(FString::Format("{} {}", Property.DisplayName, Text));
        }
    }
    return Values.IsEmpty() ? Struct.DisplayName : FString::Format("{} ({})", Struct.DisplayName, FString::Join(Values, ", "));
}

TArray<const FKindEntry*> LPropertiesStepsLibrary::GetTypeChoices(const FKindInfo& Kind)
{
    TArray<const FKindEntry*> Choices;
    for (const FKindEntry& Entry : Kind.GetEntries())
    {
        Choices.Add(&Entry);
    }
    Choices.Sort([](const FKindEntry* A, const FKindEntry* B)
    {
        const FStructInfo& First = *A->Type->Struct;
        const FStructInfo& Second = *B->Type->Struct;
        return First.Category == Second.Category ? First.DisplayName < Second.DisplayName : First.Category < Second.Category;
    });
    return Choices;
}

void LPropertiesStepsLibrary::AddTypes(FPropertyPickerView& View, const FKindInfo& Kind)
{
    for (const FKindEntry* const Entry : GetTypeChoices(Kind))
    {
        View.Choices.Add(Entry->Type->Struct->DisplayName);
        View.Groups.Add(Entry->Type->Struct->Category);
        View.Tooltips.Add(Entry->Type->Struct->Tooltip);
    }
    View.SearchHint = View.Choices.Num() > MaxWithoutSearch ? FString("Search types") : FString();
}

void LPropertiesStepsLibrary::DescribeTypePicker(FPropertyPickerView& View, const FPropertyRowView& Row)
{
    const FAnyValue& Value = LPropertiesLibrary::Read<FAnyValue>(Row);
    const FKindInfo& Kind = *Row.Property->Kind;
    View.Choices.Add(FString("None"));
    View.Groups.Add(FString());
    View.Tooltips.Add(FString());
    AddTypes(View, Kind);
    View.Chosen = Value.IsSet() || !Value.GetKeptText().IsEmpty() ? IndexNone : 0;
    const TArray<const FKindEntry*> Types = GetTypeChoices(Kind);
    for (int32 Index = 0; Index < Types.Num(); ++Index)
    {
        View.Chosen = Types[Index]->Type->Struct == Value.GetStruct() ? Index + 1 : View.Chosen;
    }
    View.bMissing = !Value.GetProblem().IsEmpty();
    View.Label = Value.IsSet() ? Value.GetStruct()->DisplayName : DescribeAny(Value, FPropertyGridContext());
    View.Tooltip = View.bMissing ? FString::Format("The file {}. Its text stays in the file until you pick a type.", Value.GetProblem())
        : Value.IsSet() && !Value.GetStruct()->Tooltip.IsEmpty() ? Value.GetStruct()->Tooltip
                                                                  : FString::Format("Pick a type of {}", Kind.GetBase().DisplayName);
}

void LPropertiesStepsLibrary::AddValueRow(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context)
{
    const FPropertyInfo& Property = *Row.Property;
    Row.bChanged = !IsUnchanged(*Row.Struct, Property, Row.Object, Context.Base);
    Row.ResetTooltip = FString(Context.Base != nullptr ? FStringView("Back to the value it is based on")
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
    else
    {
        Row.bOthersDiffer = Context.IsRevealedMixed && Context.IsRevealedMixed(Row.Path);
    }
    Rows.Add(MoveTemp(Row));
}

void LPropertiesStepsLibrary::AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
    const FStructInfo& Struct, const FPropertyInfo& Property, void* Object, const FPropertyGridContext& Context,
    int32 Depth)
{
    FPropertyRowView Row;
    Row.Label = FString(Property.DisplayName);
    Row.Depth = Depth;
    Row.Tooltip = Property.Tooltip;
    Row.Path = FString::Format("{}{}", PathPrefix, Property.Name);
    Row.Id = FString::Format("{}.{}", Id, Property.Name);
    Row.Property = &Property;
    Row.Struct = &Struct;
    Row.Object = Object;
    Row.Value = Property.GetAddress(Object);
    Row.WholeStruct = Context.WholeStruct;
    Row.Whole = Context.Whole;
    Row.Base = Context.Base;
    if (Property.Type == EPropertyType::Struct)
    {
        AddStructRows(Rows, MoveTemp(Row), Context, Depth);
    }
    else if (Property.Type == EPropertyType::List && Property.bEditable && !(Context.IsMixed && Context.IsMixed(Row.Path)))
    {
        AddListRows(Rows, MoveTemp(Row), Context, Depth);
    }
    else if (Property.Type == EPropertyType::AnyOf && Property.bEditable && !(Context.IsMixed && Context.IsMixed(Row.Path)))
    {
        Row.bOthersDiffer = Context.IsRevealedMixed && Context.IsRevealedMixed(Row.Path);
        Row.bChanged = !IsUnchanged(Struct, Property, Object, Context.Base);
        Row.ResetTooltip = FString(Context.Base != nullptr ? FStringView("Back to the value it is based on")
                                                           : FStringView("Back to the default value"));
        AddAnyRows(Rows, MoveTemp(Row), MakeInnerContext(Property, Context), Depth);
    }
    else
    {
        AddValueRow(Rows, MoveTemp(Row), Context);
    }
}

const FPropertyInfo* LPropertiesStepsLibrary::FindOnlyStruct(const FStructInfo& Struct, const FPropertyGridContext& Context)
{
    const FPropertyInfo* Only = nullptr;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bVisible)
        {
            continue;
        }
        if (Only != nullptr || Property.Type != EPropertyType::Struct)
        {
            return nullptr;
        }
        Only = &Property;
    }
    return Only != nullptr && HasOwnField(*Only, Context) ? nullptr : Only;
}

bool LPropertiesStepsLibrary::HasOwnField(const FPropertyInfo& Property, const FPropertyGridContext& Context)
{
    return Context.Fields != nullptr && Context.Fields->FindField(*Property.Struct) != nullptr;
}

void LPropertiesStepsLibrary::AddRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
    const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth)
{
    // An object that is only one struct, such as a Transform, needs no row to say so
    const FPropertyInfo* const Only = Depth == 0 ? FindOnlyStruct(Struct, Context) : nullptr;
    if (Only != nullptr)
    {
        AddRows(Rows, FString::Format("{}.{}", Id, Only->Name), FString::Format("{}{}.", PathPrefix, Only->Name), *Only->Struct,
            Only->GetAddress(Object), MakeInnerContext(*Only, Context), Depth);
        return;
    }

    // Properties without a category first, then each category under its header
    TArray<FString> Categories = {FString()};
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        Categories.AddUnique(Property.Category);
    }

    // A search and a list of changes leave nothing behind the More row
    const bool bKeepsAdvanced = Context.OpenedRows != nullptr && Context.Search.IsEmpty() && !Context.bChangedOnly;
    FString MoreId = bKeepsAdvanced ? FString::Format("{}.More", Id) : FString();
    const bool bOpened = bKeepsAdvanced && Context.OpenedRows->Contains(MoreId);
    TArray<FString> Advanced;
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
            if (bKeepsAdvanced && Property.bAdvanced
                && IsUntouched(Struct, Property, Object, Context.Base, FString::Format("{}{}", PathPrefix, Property.Name), Context))
            {
                Advanced.Add(Property.DisplayName);
                if (!bOpened)
                {
                    continue;
                }
            }
            if (!bHeaderAdded)
            {
                FPropertyRowView Header;
                Header.Type = EPropertyRow::Category;
                Header.Label = Category.ToUpper();
                Header.Depth = Depth;
                Rows.Add(MoveTemp(Header));
                bHeaderAdded = true;
            }

            // A struct that says no more than its category does, such as the Shadows of a light, needs no row either
            const bool bSaysCategory = Property.Type == EPropertyType::Struct && !Category.IsEmpty() && Property.DisplayName == Category
                && Property.bEditable && Context.Search.IsEmpty() && !HasOwnField(Property, Context);
            if (bSaysCategory)
            {
                AddRows(Rows, FString::Format("{}.{}", Id, Property.Name), FString::Format("{}{}.", PathPrefix, Property.Name),
                    *Property.Struct, Property.GetAddress(Object), MakeInnerContext(Property, Context), Depth);
                continue;
            }
            AddPropertyRows(Rows, Id, PathPrefix, Struct, Property, Object, Context, Depth);
        }
    }
    if (!Advanced.IsEmpty())
    {
        AddMoreRow(Rows, MoveTemp(MoreId), Advanced, bOpened, Depth);
    }
}

void LPropertiesStepsLibrary::DescribeEnumPicker(FPropertyPickerView& View, const FPropertyRowView& Row)
{
    const FEnumInfo& Enum = *Row.Property->Enum;
    View.Chosen = Enum.Find(Enum.GetValue(Row.Value));
    View.Label = View.Chosen != IndexNone ? Enum.DisplayNames[View.Chosen] : FString("?");
    View.Choices = Enum.DisplayNames;
}

void LPropertiesStepsLibrary::DescribeAssetPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    View = LPropertiesLibrary::DescribeAssets(GetAssetType(*Row.Property), LPropertiesLibrary::Read<FAssetId>(Row), Context);
}

TOptional<TArray<FString>> LPropertiesStepsLibrary::GetTextChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    return Context.GetChoices ? Context.GetChoices(Row) : TOptional<TArray<FString>>();
}

void LPropertiesStepsLibrary::DescribeTextPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const TArray<FString>& Choices)
{
    const FString& Text = LPropertiesLibrary::Read<FString>(Row);
    View.Choices.Add(FString("None"));
    View.Choices.Append(Choices);
    View.Chosen = Text.IsEmpty() ? 0 : View.Choices.Find(Text);
    View.bMissing = View.Chosen == IndexNone;
    View.Label = Text.IsEmpty() ? FString("None") : Text;
    View.Tooltip = View.bMissing ? FString("Nothing has this name") : Row.Tooltip;
    View.SearchHint = View.Choices.Num() > MaxWithoutSearch ? FString("Search") : FString();
}

void LPropertiesStepsLibrary::DescribePartPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FString& Part = LPropertiesLibrary::Read<FString>(Row);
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

FPropertyPickerView LPropertiesStepsLibrary::DescribeEntityField(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    FPropertyPickerView View;
    const FEntityRef& Reference = LPropertiesLibrary::Read<FEntityRef>(Row);
    const FEntity Entity = Context.World != nullptr ? Reference.Resolve(*Context.World) : FEntity();
    View.bMissing = Reference.IsSet() && !Entity.IsValid();
    View.Label = !Reference.IsSet() ? FString("None") : (Entity.IsValid() ? FString(Entity.GetName()) : FString("Missing entity"));
    View.Tooltip = View.bMissing ? FString("No entity of this world has this id")
                                 : FString("An entity, kept by its id, so it survives renames, saving and Play");
    View.SearchHint = FString("Search entities");
    return View;
}

void LPropertiesStepsLibrary::DescribeEntityPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FEntityRef& Reference = LPropertiesLibrary::Read<FEntityRef>(Row);
    const FEntity Entity = Context.World != nullptr ? Reference.Resolve(*Context.World) : FEntity();
    View = DescribeEntityField(Row, Context);
    View.Choices.Add(FString("None"));
    View.Entities.Add(FEntityId());
    View.Chosen = Reference.IsSet() ? IndexNone : 0;
    for (const FEntity Candidate : GetEntityChoices(*Row.Property, Context))
    {
        View.Chosen = Candidate == Entity ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(FString::Format("{}##{}", Candidate.GetName(), Candidate.GetNumber()));
        View.Entities.Add(Candidate.GetId());
    }
}

TOptional<FAssetId> LPropertiesStepsLibrary::FindDropped(const MAssetRegistry& Assets, FName Type, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    const FAssetEntry* const Entry = Id.IsSet() ? Assets.FindAsset(Id.GetValue()) : nullptr;
    return Entry != nullptr && (Type.IsEmpty() || Assets.GetAssetTypes().IsA(Entry->Type, Type)) ? Id : TOptional<FAssetId>();
}

FPropertyPickerAsset LPropertiesStepsLibrary::DescribeAssetEntry(const FAssetId& Asset, FName Type, const MAssetRegistry* Assets,
    const TFunction<FAssetThumbnailView(const FAssetEntry& Entry)>& DescribeAsset)
{
    FPropertyPickerAsset View;
    if (const FAssetEntry* const Entry = Assets != nullptr ? Assets->FindAsset(Asset) : nullptr)
    {
        View.Thumbnail = DescribeAsset(*Entry);
        View.Note = Assets->GetLabel(Entry->Type);
        View.Path = Assets->GetDisplayPath(*Entry);
        return View;
    }
    View.Thumbnail.Color = FColor::FromHex(0x8A919E);
    View.Thumbnail.Background = FColor::FromHex(0x1B1E24);
    View.Thumbnail.Icon = EUIIcon::X;
    View.Note = Type.IsEmpty() ? FString("No asset") : FString::Format("No {}", Assets != nullptr ? Assets->GetLabel(Type) : FString(Type.GetText()));
    return View;
}

TArray<FAssetEntry> LPropertiesStepsLibrary::GetAssetChoices(FName Type, const FPropertyGridContext& Context)
{
    TArray<FAssetEntry> Choices;
    if (Context.Assets == nullptr)
    {
        return Choices;
    }

    // Each name is made once; assets with one name stay in the order of their files
    const TArray<FAssetEntry> Entries = Type.IsEmpty() ? Context.Assets->GetEntries() : Context.Assets->GetEntries(Type);
    TArray<FString> Names;
    TArray<int32> Order;
    for (int32 Index = 0; Index < Entries.Num(); ++Index)
    {
        Names.Add(MAssetRegistry::GetDisplayName(Entries[Index]));
        Order.Add(Index);
    }
    Order.Sort([&Names](int32 A, int32 B)
    {
        return Names[A] == Names[B] ? A < B : Names[A] < Names[B];
    });
    Choices.Reserve(Entries.Num());
    for (const int32 Index : Order)
    {
        Choices.Add(Entries[Index]);
    }
    return Choices;
}
