#include "Common/Library/FProperties.h"
#include "Common/Library/FPropertiesSteps.h"

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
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

bool FProperties::WriteText(const FPropertyRowView& Row, FStringView Text, const FPropertyEditFunction& OnBeforeEdit)
{
    const FPropertyInfo& Property = *Row.Property;
    if (Property.FromText == nullptr || !Property.FromText(nullptr, Text))
    {
        return false;
    }
    FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, {.Path = Row.Path});
    return Property.FromText(Row.Value, Text);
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
