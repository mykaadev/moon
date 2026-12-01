#include "PropertyGrid.h"

#include "AssetId.h"
#include "AssetRegistry.h"
#include "FileSystem/Path.h"
#include "UI/UI.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const MAssetRegistry* Assets)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    const bool bChanged = DrawProperties(Id, Struct, Object, Assets, 0);
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::DrawProperties(FStringView Id, const FStructInfo& Struct, void* Object, const MAssetRegistry* Assets, int32 Depth)
{
    bool bChanged = false;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bVisible)
        {
            continue;
        }
        const FString FieldId = FString::Format("{}.{}", Id, Property.Name);
        void* const Value = Property.GetAddress(Object);

        // The label, indented inside structs
        SUI::Property(FString::Format("{:{}}{}", "", Depth * 3, Property.DisplayName));
        if (!Property.Tooltip.IsEmpty())
        {
            SUI::Tooltip(Property.Tooltip);
        }

        if (Property.Kind == EPropertyKind::Struct)
        {
            SUI::Text(Property.Struct->DisplayName, EUITone::Faint);
            bChanged = DrawProperties(FieldId, *Property.Struct, Value, Assets, Depth + 1) || bChanged;
            continue;
        }

        // A value that differs from the default can go back to it
        const bool bDefault = FReflection::IsDefault(Struct, Property, Object);
        const float ResetWidth = bDefault || !Property.bEditable ? 0.0f : SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
        {
            const SUIDisabledScope Disabled(!Property.bEditable);
            bChanged = DrawValue(FieldId, Property, Value, Assets, SUI::GetAvailableSize().X - ResetWidth) || bChanged;
        }
        if (ResetWidth > 0.0f)
        {
            SUI::SameLine();
            SUI::AlignRight(SUI::GetFieldHeight());
            if (SUI::IconButton(EUIIcon::Reset, "Back to the default value"))
            {
                FReflection::ResetToDefault(Struct, Property, Object);
                bChanged = true;
            }
        }
    }
    return bChanged;
}

bool SPropertyGrid::DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const MAssetRegistry* Assets, float Width)
{
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    SUI::SetNextWidth(Width);
    switch (Property.Kind)
    {
    case EPropertyKind::Bool:
        return SUI::Checkbox(FString::Format("##{}", Id), *static_cast<bool*>(Value));
    case EPropertyKind::Int32:
        return SUI::DragInt(Id, *static_cast<int32*>(Value), Property.ClampMin.IsSet() ? static_cast<int32>(Min) : INT32_MIN, Property.ClampMax.IsSet() ? static_cast<int32>(Max) : INT32_MAX);
    case EPropertyKind::Float:
        return SUI::DragFloat(Id, *static_cast<float*>(Value), {.Min = Min, .Max = Max, .Speed = 0.1f, .Decimals = 2});
    case EPropertyKind::String:
        return SUI::TextField(Id, *static_cast<FString*>(Value));
    case EPropertyKind::Vector2:
        return DrawNumbers(Id, &static_cast<FVector2*>(Value)->X, 2, 1.0f, "", Property, Width);
    case EPropertyKind::Vector:
        return DrawNumbers(Id, &static_cast<FVector*>(Value)->X, 3, 1.0f, "", Property, Width);
    case EPropertyKind::Rotation:
    {
        // Roll, pitch and yaw in degrees; adding zero turns a negative zero into a plain one
        FQuat& Rotation = *static_cast<FQuat*>(Value);
        const FRotator Rotator = Rotation.ToRotator();
        float Angles[3] = {Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f};
        if (DrawNumbers(Id, Angles, 3, 0.5f, "\xC2\xB0", Property, Width))
        {
            Rotation = FRotator{.Pitch = Angles[1], .Yaw = Angles[2], .Roll = Angles[0]}.ToQuat();
            return true;
        }
        return false;
    }
    case EPropertyKind::Color:
        return SUI::ColorField(Id, *static_cast<FColor*>(Value));
    case EPropertyKind::AssetId:
    {
        // The asset's file name, and a menu of the project's assets
        FAssetId& Asset = *static_cast<FAssetId*>(Value);
        const FAssetEntry* const Entry = Assets != nullptr && Asset.IsValid() ? Assets->Find(Asset) : nullptr;
        const FString Label = !Asset.IsValid() ? FString("None") : (Entry != nullptr ? FPath::GetFileName(Entry->SourcePath) : FString("Missing asset"));
        const FString MenuId = FString::Format("{}.Assets", Id);
        if (SUI::WideButton(FString::Format("{}##{}", Label, Id), EUIButton::Secondary, EUIIcon::None, SUI::GetAvailableSize().X - Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            if (SUI::MenuItem("None", "", !Asset.IsValid()))
            {
                Asset = FAssetId();
                bPicked = true;
            }
            if (Assets != nullptr)
            {
                for (const FAssetEntry& Candidate : Assets->GetEntries())
                {
                    if (SUI::MenuItem(FPath::GetFileName(Candidate.SourcePath), "", Candidate.Id == Asset))
                    {
                        Asset = Candidate.Id;
                        bPicked = true;
                    }
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked;
    }
    case EPropertyKind::Struct:
        return false;
    }
    return false;
}

bool SPropertyGrid::DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width)
{
    const float Spacing = SUI::GetItemSpacing().X;
    const float FieldWidth = (Width - Spacing * static_cast<float>(Count - 1)) / static_cast<float>(Count);
    bool bChanged = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine();
        }
        SUI::SetNextWidth(FieldWidth);
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Id, Index), Values[Index],
                       {.Min = Property.ClampMin.Get(-3.0e38f), .Max = Property.ClampMax.Get(3.0e38f), .Speed = Speed, .Unit = Unit, .Decimals = 2})
            || bChanged;
    }
    return bChanged;
}
