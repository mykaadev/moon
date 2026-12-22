#include "Properties/Library/FProperties.h"
#include "Properties/Library/FPropertiesSteps.h"

#include "Assets/FAssetId.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/FAnyValue.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

TArray<FPropertyRowView> FProperties::BuildRows(
    FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context)
{
    TArray<FPropertyRowView> Rows;
    FPropertiesSteps::AddRows(Rows, Id, "", Struct, Object, Context, 0);
    return Rows;
}

TArray<FPropertyColumnView> FProperties::BuildColumns(TArrayView<const FPropertyTableRow> Rows)
{
    TArray<FPropertyColumnView> Columns;
    TArray<const FStructInfo*> Seen;
    for (const FPropertyTableRow& Row : Rows)
    {
        if (!Seen.Contains(Row.Struct))
        {
            Seen.Add(Row.Struct);
            FPropertiesSteps::AddColumns(Columns, "", *Row.Struct);
        }
    }
    return Columns;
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
        if (Property.Type == EPropertyType::Struct)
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

FPropertyPickerView FProperties::DescribeAssetField(const FAssetId& Current, const FPropertyGridContext& Context)
{
    FPropertyPickerView View;
    const FAssetEntry* const Entry = Context.Assets != nullptr && Current.IsValid() ? Context.Assets->FindAsset(Current) : nullptr;
    View.bMissing = Current.IsValid() && Entry == nullptr;
    View.Label = !Current.IsValid() ? FString("None") : (Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Missing"));
    View.Tooltip = View.bMissing
        ? FString::Format("Missing asset {}: it was deleted, or its .meta file is gone.", Current.ToString())
        : Entry != nullptr ? Context.Assets->Describe(*Entry)
                           : FString();
    View.SearchHint = FString("Search assets");
    if (Context.DescribeAsset && Entry != nullptr)
    {
        View.Current = Context.DescribeAsset(*Entry);
    }
    return View;
}

FPropertyPickerView FProperties::DescribeAssets(FName Type, const FAssetId& Current, const FPropertyGridContext& Context, bool bNone)
{
    FPropertyPickerView View = DescribeAssetField(Current, Context);
    const bool bPictured = static_cast<bool>(Context.DescribeAsset);

    // None first, with a crossed tile, then each asset by name
    if (bNone)
    {
        View.Choices.Add(FString("None"));
        View.Assets.Add(FAssetId());
        View.Chosen = Current.IsValid() ? IndexNone : 0;
        if (bPictured)
        {
            FAssetThumbnailView NoAsset;
            NoAsset.Color = FColor::FromHex(0x8A919E);
            NoAsset.Background = FColor::FromHex(0x1B1E24);
            NoAsset.Icon = EUIIcon::X;
            View.Thumbnails.Add(MoveTemp(NoAsset));
            View.Notes.Add(Type.IsEmpty() ? FString("No asset") : FString::Format("No {}", Context.Assets != nullptr ? Context.Assets->GetLabel(Type) : FString(Type.GetText())));
            View.Paths.Add(FString());
        }
    }
    for (const FAssetEntry& Candidate : FPropertiesSteps::GetAssetChoices(Type, Context))
    {
        View.Chosen = Candidate.Id == Current ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(MAssetRegistry::GetDisplayName(Candidate));
        View.Assets.Add(Candidate.Id);
        if (bPictured)
        {
            View.Thumbnails.Add(Context.DescribeAsset(Candidate));
            View.Notes.Add(Context.Assets->GetLabel(Candidate.Type));
            View.Paths.Add(Context.Assets->GetDisplayPath(Candidate));
        }
    }
    return View;
}

FPropertyPickerView FProperties::DescribeField(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    // The assets and the entities grow with the project, so only an open menu lists them
    if (Row.Property->Type == EPropertyType::AssetId)
    {
        return DescribeAssetField(Read<FAssetId>(Row), Context);
    }
    if (Row.Property->Type == EPropertyType::EntityRef)
    {
        return FPropertiesSteps::DescribeEntityField(Row, Context);
    }
    return DescribePicker(Row, Context);
}

FPropertyPickerView FProperties::DescribePicker(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    FPropertyPickerView View;
    const FPropertyInfo& Property = *Row.Property;
    if (Property.Type == EPropertyType::Enum)
    {
        FPropertiesSteps::DescribeEnumPicker(View, Row);
    }
    else if (Property.Type == EPropertyType::AssetId)
    {
        FPropertiesSteps::DescribeAssetPicker(View, Row, Context);
    }
    else if (Property.Type == EPropertyType::String && !Property.MeshPartOf.IsEmpty())
    {
        FPropertiesSteps::DescribePartPicker(View, Row, Context);
    }
    else if (Property.Type == EPropertyType::String)
    {
        FPropertiesSteps::DescribeTextPicker(View, Row, FPropertiesSteps::GetTextChoices(Row, Context).Get(TArray<FString>()));
    }
    else if (Property.Type == EPropertyType::EntityRef)
    {
        FPropertiesSteps::DescribeEntityPicker(View, Row, Context);
    }
    else if (Property.Type == EPropertyType::AnyOf)
    {
        FPropertiesSteps::DescribeTypePicker(View, Row);
    }
    return View;
}

FPropertyPickerView FProperties::DescribeTypes(const FPropertyRowView& Row)
{
    FPropertyPickerView View;
    FPropertiesSteps::AddTypes(View, *Row.Property->List->Element.Kind);
    return View;
}

bool FProperties::CanDrop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload)
{
    // An asset of the field's type, or of any type when it names none
    if (Row.Property->Type != EPropertyType::AssetId || Context.Assets == nullptr)
    {
        return false;
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    const FAssetEntry* const Entry = Id.IsSet() ? Context.Assets->FindAsset(Id.GetValue()) : nullptr;
    const FName Type = FPropertiesSteps::GetAssetType(*Row.Property);
    return Entry != nullptr && (Type.IsEmpty() || Entry->Type == Type);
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
    if (Property.Type == EPropertyType::Enum)
    {
        const FEnumInfo& Enum = *Property.Enum;
        if (Index < 0 || Index >= Enum.Values.Num() || Enum.Find(Enum.GetValue(Row.Value)) == Index)
        {
            return false;
        }
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path));
        Enum.SetValue(Row.Value, Enum.Values[Index]);
        return true;
    }
    if (Property.Type == EPropertyType::AssetId)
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
    if (Property.Type == EPropertyType::String)
    {
        const TOptional<TArray<FString>> Found =
            Property.MeshPartOf.IsEmpty() ? FPropertiesSteps::GetTextChoices(Row, Context) : FPropertiesSteps::GetPartChoices(Row, Context);
        const TArray<FString> Texts = Found.Get(TArray<FString>());
        if (Index < 0 || Index > Texts.Num())
        {
            return false;
        }
        Write(Row, Index == 0 ? FString() : Texts[Index - 1], OnBeforeEdit);
        return true;
    }
    if (Property.Type == EPropertyType::EntityRef)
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
    if (Property.Type == EPropertyType::AnyOf)
    {
        FAnyValue& Value = *static_cast<FAnyValue*>(Row.Value);
        const TArray<const FKindEntry*> Types = FPropertiesSteps::GetTypeChoices(*Property.Kind);
        const FKindType* const Picked = Index > 0 && Index <= Types.Num() ? Types[Index - 1]->Type : nullptr;
        if (Value.GetProblem().IsEmpty() && Value.GetStruct() == (Picked != nullptr ? Picked->Struct : nullptr))
        {
            return false;
        }
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path));
        if (Picked != nullptr)
        {
            Value.ChangeType(*Picked);
        }
        else
        {
            Value.Reset();
        }
        return true;
    }
    return false;
}

FVector FProperties::GetAngles(const FPropertyRowView& Row)
{
    // Roll, pitch and yaw in degrees; adding zero turns a negative zero into a plain one
    const FRotator Rotator = Read<FQuat>(Row).ToRotator();
    return FVector(Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f);
}

void FProperties::SetAngles(const FPropertyRowView& Row, const FVector& Angles, const FPropertyEditFunction& OnBeforeEdit)
{
    FRotator Rotator;
    Rotator.Pitch = Angles.Y;
    Rotator.Yaw = Angles.Z;
    Rotator.Roll = Angles.X;
    Write(Row, Rotator.ToQuat(), OnBeforeEdit);
}

bool FProperties::Reset(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path, true));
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
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path));
    const FListInfo& List = *Row.Property->List;
    List.SetNum(Row.Value, List.GetNum(Row.Value) + 1);
    return true;
}

bool FProperties::AppendType(const FPropertyRowView& Row, int32 Index, const FPropertyEditFunction& OnBeforeEdit)
{
    const FListInfo& List = *Row.Property->List;
    const TArray<const FKindEntry*> Types = FPropertiesSteps::GetTypeChoices(*List.Element.Kind);
    if (!Types.IsValidIndex(Index))
    {
        return false;
    }
    (void)AppendElement(Row, OnBeforeEdit);
    static_cast<FAnyValue*>(List.GetElement(Row.Value, List.GetNum(Row.Value) - 1))->SetType(*Types[Index]->Type);
    return true;
}

bool FProperties::DuplicateElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.ListPath));
    const FListInfo& List = *Row.List;
    const int32 Count = List.GetNum(Row.ListValue);
    List.SetNum(Row.ListValue, Count + 1);
    FReflection::Copy(List.Element, List.GetElement(Row.ListValue, Count), List.GetElement(Row.ListValue, Row.ElementIndex));
    List.MoveElement(Row.ListValue, Count, Row.ElementIndex + 1);
    return true;
}

bool FProperties::CanPasteElement(const FPropertyRowView& Row, FStringView Text)
{
    FAnyValue Value;
    return Row.List->Element.Type == EPropertyType::AnyOf && FPropertyText::ReadValue(Row.List->Element, &Value, Text).IsOk()
        && Value.IsSet() && Value.GetProblem().IsEmpty();
}

bool FProperties::PasteElement(const FPropertyRowView& Row, FStringView Text, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!CanPasteElement(Row, Text))
    {
        return false;
    }
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.ListPath));
    const FListInfo& List = *Row.List;
    const int32 Count = List.GetNum(Row.ListValue);
    List.SetNum(Row.ListValue, Count + 1);
    (void)FPropertyText::ReadValue(List.Element, List.GetElement(Row.ListValue, Count), Text);
    List.MoveElement(Row.ListValue, Count, Row.ElementIndex + 1);
    return true;
}

bool FProperties::RemoveElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.ListPath));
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
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.ListPath));
    Row.List->MoveElement(Row.ListValue, Row.ElementIndex, To);
    return true;
}
