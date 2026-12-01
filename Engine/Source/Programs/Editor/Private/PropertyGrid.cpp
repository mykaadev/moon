#include "PropertyGrid.h"

#include "AssetId.h"
#include "AssetRegistry.h"
#include "FileSystem/Path.h"
#include "UI/UI.h"
#include "World/EntityRef.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    const bool bChanged = DrawProperties(Id, "", Struct, Object, Context, 0, OnBeforeEdit);
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::DrawProperties(FStringView Id, FStringView PathPrefix, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth, const FPropertyEditFunction& OnBeforeEdit)
{
    bool bChanged = false;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bVisible)
        {
            continue;
        }
        const FString FieldId = FString::Format("{}.{}", Id, Property.Name);
        const FString Path = FString::Format("{}{}", PathPrefix, Property.Name);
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
            bChanged = DrawProperties(FieldId, FString::Format("{}.", Path), *Property.Struct, Value, Context, Depth + 1, OnBeforeEdit) || bChanged;
            continue;
        }

        // A value that differs from the default can go back to it
        const bool bDefault = FReflection::IsDefault(Struct, Property, Object);
        const float ResetWidth = bDefault || !Property.bEditable ? 0.0f : SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
        {
            const SUIDisabledScope Disabled(!Property.bEditable);
            const TFunction<void()> BeforeWrite = [&OnBeforeEdit, &Path]()
            {
                if (OnBeforeEdit)
                {
                    OnBeforeEdit({.Path = Path});
                }
            };
            bChanged = DrawValue(FieldId, Property, Value, Context, SUI::GetAvailableSize().X - ResetWidth, BeforeWrite) || bChanged;
        }
        if (ResetWidth > 0.0f)
        {
            SUI::SameLine();
            SUI::AlignRight(SUI::GetFieldHeight());
            if (SUI::IconButton(EUIIcon::Reset, "Back to the default value"))
            {
                if (OnBeforeEdit)
                {
                    OnBeforeEdit({.Path = Path, .bReset = true});
                }
                FReflection::ResetToDefault(Struct, Property, Object);
                bChanged = true;
            }
        }
    }
    return bChanged;
}

bool SPropertyGrid::DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite)
{
    // Each field edits a copy, which goes into the value after BeforeWrite, so the value from before can be kept
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    SUI::SetNextWidth(Width);
    switch (Property.Kind)
    {
    case EPropertyKind::Bool:
    {
        bool bEdited = *static_cast<bool*>(Value);
        return SUI::Checkbox(FString::Format("##{}", Id), bEdited) && Write(Value, bEdited, BeforeWrite);
    }
    case EPropertyKind::Int32:
    {
        int32 Edited = *static_cast<int32*>(Value);
        return SUI::DragInt(Id, Edited, Property.ClampMin.IsSet() ? static_cast<int32>(Min) : INT32_MIN, Property.ClampMax.IsSet() ? static_cast<int32>(Max) : INT32_MAX) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Float:
    {
        float Edited = *static_cast<float*>(Value);
        return SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.1f, .Decimals = 2}) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::String:
    {
        FString Edited = *static_cast<FString*>(Value);
        return SUI::TextField(Id, Edited) && Write(Value, MoveTemp(Edited), BeforeWrite);
    }
    case EPropertyKind::Vector2:
    {
        FVector2 Edited = *static_cast<FVector2*>(Value);
        return DrawNumbers(Id, &Edited.X, 2, 1.0f, "", Property, Width) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Vector:
    {
        FVector Edited = *static_cast<FVector*>(Value);
        return DrawNumbers(Id, &Edited.X, 3, 1.0f, "", Property, Width) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Rotation:
    {
        // Roll, pitch and yaw in degrees; adding zero turns a negative zero into a plain one
        const FRotator Rotator = static_cast<const FQuat*>(Value)->ToRotator();
        float Angles[3] = {Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f};
        return DrawNumbers(Id, Angles, 3, 0.5f, "\xC2\xB0", Property, Width) && Write(Value, FRotator{.Pitch = Angles[1], .Yaw = Angles[2], .Roll = Angles[0]}.ToQuat(), BeforeWrite);
    }
    case EPropertyKind::Color:
    {
        FColor Edited = *static_cast<FColor*>(Value);
        return SUI::ColorField(Id, Edited) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::AssetId:
    {
        // The asset's file name, and a menu of the project's assets
        const FAssetId& Asset = *static_cast<const FAssetId*>(Value);
        FAssetId Picked = Asset;
        const FAssetEntry* const Entry = Context.Assets != nullptr && Asset.IsValid() ? Context.Assets->Find(Asset) : nullptr;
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
                Picked = FAssetId();
                bPicked = true;
            }
            if (Context.Assets != nullptr)
            {
                for (const FAssetEntry& Candidate : Context.Assets->GetEntries())
                {
                    if (SUI::MenuItem(FPath::GetFileName(Candidate.SourcePath), "", Candidate.Id == Asset))
                    {
                        Picked = Candidate.Id;
                        bPicked = true;
                    }
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked && Write(Value, Picked, BeforeWrite);
    }
    case EPropertyKind::EntityRef:
    {
        // The entity's name, and a menu of the world's authored entities
        const FEntityRef& Reference = *static_cast<const FEntityRef*>(Value);
        const FEntity Entity = Context.World != nullptr ? Reference.Resolve(*Context.World) : FEntity();
        const FString Label = !Reference.IsSet() ? FString("None") : (Entity.IsValid() ? FString(Entity.GetName()) : FString("Missing entity"));
        const FString MenuId = FString::Format("{}.Entities", Id);
        if (SUI::WideButton(FString::Format("{}##{}", Label, Id), EUIButton::Secondary, EUIIcon::None, SUI::GetAvailableSize().X - Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        FEntityRef Picked = Reference;
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            if (SUI::MenuItem("None", "", !Reference.IsSet()))
            {
                Picked = FEntityRef();
                bPicked = true;
            }
            if (Context.World != nullptr)
            {
                for (const FEntity Candidate : Context.World->GetAuthoredEntities())
                {
                    if (SUI::MenuItem(FString::Format("{}##{}", Candidate.GetName(), Candidate.GetNumber()), "", Candidate == Entity))
                    {
                        Picked = FEntityRef::To(Candidate);
                        bPicked = true;
                    }
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked && Write(Value, Picked, BeforeWrite);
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
