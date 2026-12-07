#include "Common/Library/FProperties.h"

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

// The steps the public functions share
class FPropertiesSteps final
{
public: // Functions
    FPropertiesSteps() = delete;

    /** True when Property of Object is at its default, or equals Base's */
    [[nodiscard]] static bool IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base)
    {
        return Base != nullptr ? FReflection::IsEqual(Property, Object, Base) : FReflection::IsDefault(Struct, Property, Object);
    }

    /** True when Property shows with Context's search and filter; a struct whose name matches shows all of its properties */
    [[nodiscard]] static bool IsShown(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object,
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

    /** The entities an entity reference can pick: the world's authored ones that have the behavior it needs, if it needs one */
    [[nodiscard]] static TArray<MEntity> GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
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

    /**
     * The parts a string that names a mesh part can pick: those of the mesh its sibling asset id holds. Unset while the
     * mesh is being read
     */
    [[nodiscard]] static TOptional<TArray<FString>> GetPartChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context)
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

    /** A read-only value as text: an enum by its value's name, an entity by its name, anything else as it is saved */
    [[nodiscard]] static FString DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context)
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

    /**
     * True when Property's edit condition shows it: its sibling holds one of its values, or the entities edited
     * together differ in the sibling
     */
    [[nodiscard]] static bool IsConditionShown(const FStructInfo& Struct, const FPropertyInfo& Property,
        const void* Object, FStringView PathPrefix, const FPropertyGridContext& Context)
    {
        if (FReflection::IsConditionMet(Struct, Property, Object))
        {
            return true;
        }
        const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
        return Context.IsMixed && Context.IsMixed(FString::Format("{}{}", PathPrefix, Sibling.Name));
    }

    /** The context of a struct's inner rows: no hidden property, the search unless the struct's name matches it, and the base's struct */
    [[nodiscard]] static FPropertyGridContext MakeInnerContext(const FPropertyInfo& Property, const FPropertyGridContext& Context)
    {
        FPropertyGridContext Inner = Context;
        Inner.HiddenProperty = {};
        Inner.Search = Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive) ? FStringView() : Context.Search;
        Inner.Base = Context.Base != nullptr ? Property.GetAddress(const_cast<void*>(Context.Base)) : nullptr;
        return Inner;
    }

    /** The asset kind an asset field takes; unset when it takes any */
    [[nodiscard]] static TOptional<EAssetType> GetAssetKind(const FPropertyInfo& Property)
    {
        return Property.AssetType.IsEmpty() ? TOptional<EAssetType>() : FAssetTypes::FromName(Property.AssetType);
    }

    /** Tells OnBeforeEdit about Edit, when it is set */
    static void NotifyBeforeEdit(const FPropertyEditFunction& OnBeforeEdit, const FPropertyEdit& Edit)
    {
        if (OnBeforeEdit)
        {
            OnBeforeEdit(Edit);
        }
    }

    /** Adds the rows of the element of List at Index in ListValue, Depth levels in: its field, or a struct's name then its properties */
    static void AddElementRows(TArray<FPropertyRowView>& Rows, FStringView ListId, FStringView ListPath,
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

    /** Adds a struct property's row with its type's name, then its properties one level in */
    static void AddStructRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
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

    /** Adds a list property's row with its count, then its elements one level in */
    static void AddListRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth)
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

    /** Adds a value's row: read-only, the same for every entity edited together, or not */
    static void AddValueRow(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context)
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

    /** Adds the rows of Property in Object: a struct, a list unless the entities edited together differ in it, or a value */
    static void AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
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

    /** Adds the rows of Struct's properties in Object, Depth levels in, under PathPrefix */
    static void AddRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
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

    /** An enum picker: the value's name, and a menu of the enum's values */
    static void DescribeEnumPicker(FPropertyPickerView& View, const FPropertyRowView& Row)
    {
        const FEnumInfo& Enum = *Row.Property->Enum;
        View.Chosen = Enum.Find(Enum.GetValue(Row.Value));
        View.Label = View.Chosen != IndexNone ? Enum.DisplayNames[View.Chosen] : FString("?");
        View.Choices = Enum.DisplayNames;
    }

    /**
     * An asset picker: the file name, and a menu of the project's assets of the field's kind, pictured when the grid
     * can draw them; an id no asset has is missing
     */
    static void DescribeAssetPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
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

    /** A mesh part picker: the part's name, or Body for none, and a menu of the mesh's parts; a name the mesh has no part for is missing */
    static void DescribePartPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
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

    /** An entity picker: the entity's name, and a menu of the world's authored entities */
    static void DescribeEntityPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context)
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

    /** The assets a property's picker offers, by file name, in its menu's order after None */
    [[nodiscard]] static TArray<FAssetEntry> GetAssetChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context)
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
};

TArray<FPropertyRowView> FProperties::BuildRows(
    FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context)
{
    TArray<FPropertyRowView> Rows;
    FPropertiesSteps::AddRows(Rows, Id, "", Struct, Object, Context, 0);
    return Rows;
}

int32 FProperties::CountChanged(const FStructInfo& Struct, const void* Object, const void* Base)
{
    int32 Count = 0;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bVisible)
        {
            continue;
        }
        if (Property.Kind == EPropertyKind::Struct)
        {
            Count += CountChanged(*Property.Struct, Property.GetAddress(const_cast<void*>(Object)),
                Base != nullptr ? Property.GetAddress(const_cast<void*>(Base)) : nullptr);
        }
        else
        {
            Count += FPropertiesSteps::IsUnchanged(Struct, Property, Object, Base) ? 0 : 1;
        }
    }
    return Count;
}

bool FProperties::HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (FPropertiesSteps::IsShown(Struct, Property, Object, Context))
        {
            return true;
        }
    }
    return false;
}

FPropertyPickerView FProperties::DescribePicker(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    FPropertyPickerView View;
    const FPropertyInfo& Property = *Row.Property;
    if (Property.Kind == EPropertyKind::Enum)
    {
        FPropertiesSteps::DescribeEnumPicker(View, Row);
    }
    else if (Property.Kind == EPropertyKind::AssetId)
    {
        FPropertiesSteps::DescribeAssetPicker(View, Row, Context);
    }
    else if (Property.Kind == EPropertyKind::String && !Property.MeshPartOf.IsEmpty())
    {
        FPropertiesSteps::DescribePartPicker(View, Row, Context);
    }
    else if (Property.Kind == EPropertyKind::EntityRef)
    {
        FPropertiesSteps::DescribeEntityPicker(View, Row, Context);
    }
    return View;
}

bool FProperties::CanDrop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload)
{
    // An asset of the field's kind, or of any kind when it names none
    if (Row.Property->Kind != EPropertyKind::AssetId || Context.Assets == nullptr)
    {
        return false;
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    const FAssetEntry* const Entry = Id.IsSet() ? Context.Assets->Find(Id.GetValue()) : nullptr;
    const TOptional<EAssetType> Kind = FPropertiesSteps::GetAssetKind(*Row.Property);
    return Entry != nullptr && (!Kind.IsSet() || Entry->Type == Kind.GetValue());
}

bool FProperties::Drop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload,
                       const FPropertyEditFunction& OnBeforeEdit)
{
    if (!CanDrop(Row, Context, Payload))
    {
        return false;
    }
    Write(Row, FAssetId::Parse(Payload).GetValue(), OnBeforeEdit);
    return true;
}

bool FProperties::Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, int32 Index,
    const FPropertyEditFunction& OnBeforeEdit)
{
    const FPropertyInfo& Property = *Row.Property;
    if (Property.Kind == EPropertyKind::Enum)
    {
        const FEnumInfo& Enum = *Property.Enum;
        if (Index < 0 || Index >= Enum.Values.Num() || Enum.Find(Enum.GetValue(Row.Value)) == Index)
        {
            return false;
        }
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.Path});
        Enum.SetValue(Row.Value, Enum.Values[Index]);
        return true;
    }
    if (Property.Kind == EPropertyKind::AssetId)
    {
        FAssetId Picked;
        const TArray<FAssetEntry> Choices = FPropertiesSteps::GetAssetChoices(Property, Context);
        if (Index > 0 && Index - 1 < Choices.Num())
        {
            Picked = Choices[Index - 1].Id;
        }
        Write(Row, Picked, OnBeforeEdit);
        return true;
    }
    if (Property.Kind == EPropertyKind::String && !Property.MeshPartOf.IsEmpty())
    {
        const TArray<FString> Parts = FPropertiesSteps::GetPartChoices(Row, Context).Get(TArray<FString>());
        if (Index < 0 || Index > Parts.Num())
        {
            return false;
        }
        Write(Row, Index == 0 ? FString() : Parts[Index - 1], OnBeforeEdit);
        return true;
    }
    if (Property.Kind == EPropertyKind::EntityRef)
    {
        FEntityRef Picked;
        if (Index > 0)
        {
            const TArray<MEntity> Entities = FPropertiesSteps::GetEntityChoices(Property, Context);
            if (Index - 1 < Entities.Num())
            {
                Picked = FEntityRef::To(Entities[Index - 1]);
            }
        }
        Write(Row, Picked, OnBeforeEdit);
        return true;
    }
    return false;
}

FVector FProperties::GetAngles(const FPropertyRowView& Row)
{
    // Roll, pitch and yaw in degrees; adding zero turns a negative zero into a plain one
    const FRotator Rotator = Read<FQuat>(Row).ToRotator();
    return {Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f};
}

void FProperties::SetAngles(const FPropertyRowView& Row, const FVector& Angles, const FPropertyEditFunction& OnBeforeEdit)
{
    Write(Row, FRotator{.Pitch = Angles.Y, .Yaw = Angles.Z, .Roll = Angles.X}.ToQuat(), OnBeforeEdit);
}

bool FProperties::Reset(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.Path, .bReset = true});
    if (Row.Base != nullptr)
    {
        FReflection::Copy(*Row.Property, Row.Object, Row.Base);
    }
    else
    {
        FReflection::ResetToDefault(*Row.Struct, *Row.Property, Row.Object);
    }
    return true;
}

bool FProperties::AppendElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.Path});
    const FListInfo& List = *Row.Property->List;
    List.SetNum(Row.Value, List.GetNum(Row.Value) + 1);
    return true;
}

bool FProperties::RemoveElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.ListPath});
    const int32 Count = Row.List->GetNum(Row.ListValue);
    Row.List->MoveElement(Row.ListValue, Row.ElementIndex, Count - 1);
    Row.List->SetNum(Row.ListValue, Count - 1);
    return true;
}

bool FProperties::MoveElement(const FPropertyRowView& Row, int32 To, const FPropertyEditFunction& OnBeforeEdit)
{
    if (To < 0 || To >= Row.List->GetNum(Row.ListValue) || To == Row.ElementIndex)
    {
        return false;
    }
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.ListPath});
    Row.List->MoveElement(Row.ListValue, Row.ElementIndex, To);
    return true;
}
