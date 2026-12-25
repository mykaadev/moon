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
    if (Context.Whole != nullptr)
    {
        FPropertiesSteps::AddRows(Rows, Id, "", Struct, Object, Context, 0);
        return Rows;
    }
    FPropertyGridContext Alone = Context;
    Alone.WholeStruct = &Struct;
    Alone.Whole = Object;
    FPropertiesSteps::AddRows(Rows, Id, "", Struct, Object, Alone, 0);
    return Rows;
}

TOptional<FPropertyRowView> FProperties::BuildRow(
    FStringView Id, const FStructInfo& Struct, void* Object, FStringView Path, const FPropertyGridContext& Context)
{
    const FPropertyInfo* const Property = Struct.Properties.FindByPredicate([Path](const FPropertyInfo& Each) { return Each.Name == Path; });
    if (Property == nullptr || !FPropertiesSteps::IsShown(Struct, *Property, Object, Context))
    {
        return TOptional<FPropertyRowView>();
    }
    TArray<FPropertyRowView> Rows;
    FPropertiesSteps::AddPropertyRows(Rows, Id, "", Struct, *Property, Object, Context, 0);
    return Rows.IsEmpty() ? TOptional<FPropertyRowView>() : TOptional<FPropertyRowView>(MoveTemp(Rows[0]));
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
        ? FString::Format("Missing asset {}: no asset file has this id. It was deleted, or its file is not in Content.", Current.ToString())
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
    if (Context.DescribeAsset)
    {
        View.DescribeAsset = [Type, Assets = Context.Assets, DescribeAsset = Context.DescribeAsset](const FAssetId& Asset)
        {
            return FPropertiesSteps::DescribeAssetEntry(Asset, Type, Assets, DescribeAsset);
        };
    }

    // None first, then each asset by name
    if (bNone)
    {
        View.Choices.Add(FString("None"));
        View.Assets.Add(FAssetId());
        View.Chosen = Current.IsValid() ? IndexNone : 0;
    }
    for (const FAssetEntry& Candidate : FPropertiesSteps::GetAssetChoices(Type, Context))
    {
        View.Chosen = Candidate.Id == Current ? View.Choices.Num() : View.Chosen;
        View.Choices.Add(MAssetRegistry::GetDisplayName(Candidate));
        View.Assets.Add(Candidate.Id);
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
    return Row.Property->Type == EPropertyType::AssetId && Context.Assets != nullptr
        && FPropertiesSteps::FindDropped(*Context.Assets, FPropertiesSteps::GetAssetType(*Row.Property), Payload).IsSet();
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
    return Pick(Row, Context, DescribePicker(Row, Context), Index, OnBeforeEdit);
}

bool FProperties::Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyPickerView& Picker, int32 Index,
    const FPropertyEditFunction& OnBeforeEdit)
{
    const FPropertyInfo& Property = *Row.Property;
    if (Property.Type == EPropertyType::Enum)
    {
        const FEnumInfo& Enum = *Property.Enum;
        if (Index < 0 || Index >= Enum.Values.Num() || (Enum.Find(Enum.GetValue(Row.Value)) == Index && !Row.bOthersDiffer))
        {
            return false;
        }
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path));
        Enum.SetValue(Row.Value, Enum.Values[Index]);
        return true;
    }
    if (Property.Type == EPropertyType::AssetId)
    {
        if (!Picker.Assets.IsValidIndex(Index)
            || (Picker.Assets[Index].IsValid() && Context.Assets->FindAsset(Picker.Assets[Index]) == nullptr))
        {
            return false;
        }
        Write(Row, FAssetId(Picker.Assets[Index]), OnBeforeEdit);
        return true;
    }
    if (Property.Type == EPropertyType::String)
    {
        // The first entry, None or Body, is no name
        if (!Picker.Choices.IsValidIndex(Index))
        {
            return false;
        }
        Write(Row, Index == 0 ? FString() : FString(Picker.Choices[Index]), OnBeforeEdit);
        return true;
    }
    if (Property.Type == EPropertyType::EntityRef)
    {
        if (!Picker.Entities.IsValidIndex(Index))
        {
            return false;
        }
        const FEntityRef Picked(Picker.Entities[Index]);
        if (Picked.IsSet() && !Picked.Resolve(*Context.World).IsValid())
        {
            return false;
        }
        Write(Row, Picked, OnBeforeEdit);
        return true;
    }
    if (Property.Type == EPropertyType::AnyOf)
    {
        FAnyValue& Value = *static_cast<FAnyValue*>(Row.Value);
        const TArray<const FKindEntry*> Types = FPropertiesSteps::GetTypeChoices(*Property.Kind);
        const FKindType* const Picked = Index > 0 && Index <= Types.Num() ? Types[Index - 1]->Type : nullptr;
        const bool bSame = Value.GetProblem().IsEmpty() && Value.GetStruct() == (Picked != nullptr ? Picked->Struct : nullptr);
        if (bSame && !Row.bOthersDiffer)
        {
            return false;
        }
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, FPropertyEdit(Row.Path));
        if (bSame)
        {
            // The others take it as it is
            return true;
        }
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
