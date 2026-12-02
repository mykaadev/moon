#include "Common/UI/SPropertyGrid.h"

#include "Math/FCurve.h"

#include "Common/Library/FProperties.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    bool bChanged = false;
    for (const FPropertyRowView& Row : FProperties::BuildRows(Id, Struct, Object, Context))
    {
        if (Row.Kind == EPropertyRow::Category)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(Row.Label, EUIFont::Section, EUITone::Faint);
            continue;
        }

        // The label, with the changed mark; a right click opens the caller's menu
        SUI::Property(Row.Label, Row.bChanged);
        if (Context.OnContextMenu && SUI::WasRightClicked())
        {
            Context.OnContextMenu(Row.Path);
        }
        if (!Row.Tooltip.IsEmpty())
        {
            SUI::Tooltip(Row.Tooltip);
        }
        switch (Row.Kind)
        {
        case EPropertyRow::Struct:
            SUI::Text(Row.Text, EUITone::Faint);
            break;
        case EPropertyRow::ReadOnly:
            SUI::Icon(EUIIcon::Lock, EUITone::Dim);
            SUI::Tooltip(Row.bTransient ? "Read-only, and never saved" : "Read-only");
            SUI::SameLine(5.0f);
            SUI::TextInFont(Row.Text, EUIFont::MonoSmall, EUITone::Muted);
            if (Row.bTransient)
            {
                SUI::SameLine(6.0f);
                SUI::Tag("not saved", EUITone::Muted);
            }
            break;
        case EPropertyRow::Mixed:
        {
            // Until a click opens its field
            const SUIIdScope MixedScope(Row.Path);
            SUI::SetNextWidth(SUI::GetAvailableSize().X);
            if (SUI::Button("Multiple Values", EUIButton::Ghost) && Context.OnRevealMixed)
            {
                Context.OnRevealMixed(Row.Path);
            }
            SUI::Tooltip("The selected entities have different values here; click to set one value for all of them");
            break;
        }
        case EPropertyRow::Value:
        {
            // The field, and an arrow back to the default when the value differs from it
            const float ResetWidth = Row.bChanged ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
            bChanged = DrawValue(Row, Context, SUI::GetAvailableSize().X - ResetWidth, OnBeforeEdit) || bChanged;
            if (Row.bChanged)
            {
                SUI::SameLine();
                SUI::AlignRight(SUI::GetFieldHeight());
                if (SUI::IconButton(EUIIcon::Reset, Row.ResetTooltip))
                {
                    bChanged = FProperties::Reset(Row, OnBeforeEdit) || bChanged;
                }
            }
            break;
        }
        case EPropertyRow::Category:
            break;
        }
    }
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)
{
    // Each field edits a copy, which the library writes into the value after telling OnBeforeEdit
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const TFunction<void()> BeforeWrite = FProperties::MakeBeforeWrite(Row, OnBeforeEdit);
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    SUI::SetNextWidth(Width);
    switch (Property.Kind)
    {
    case EPropertyKind::Bool:
    {
        bool bEdited = *static_cast<bool*>(Row.Value);
        return SUI::Checkbox(FString::Format("##{}", Id), bEdited) && FProperties::Write(Row.Value, bEdited, BeforeWrite);
    }
    case EPropertyKind::Int32:
    {
        int32 Edited = *static_cast<int32*>(Row.Value);
        return SUI::DragInt(Id, Edited, Property.ClampMin.IsSet() ? static_cast<int32>(Min) : INT32_MIN, Property.ClampMax.IsSet() ? static_cast<int32>(Max) : INT32_MAX) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Float:
    {
        // Limited on both sides: a slider, with the number beside it
        float Edited = *static_cast<float*>(Row.Value);
        if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
        {
            const float NumberWidth = FMath::Min(SUI::Scaled(64.0f), Width * 0.35f);
            SUI::SetNextWidth(Width - NumberWidth - SUI::GetItemSpacing().X);
            bool bEdited = SUI::SliderFloat(FString::Format("{}.Slider", Id), Edited, Min, Max, 2);
            SUI::SameLine();
            SUI::SetNextWidth(NumberWidth);
            bEdited = SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.01f, .Decimals = 2}) || bEdited;
            return bEdited && FProperties::Write(Row.Value, Edited, BeforeWrite);
        }
        return SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.1f, .Decimals = 2}) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::String:
    {
        FString Edited = *static_cast<FString*>(Row.Value);
        return SUI::TextField(Id, Edited) && FProperties::Write(Row.Value, MoveTemp(Edited), BeforeWrite);
    }
    case EPropertyKind::Vector2:
    {
        FVector2 Edited = *static_cast<FVector2*>(Row.Value);
        return DrawNumbers(Id, &Edited.X, 2, 1.0f, "", Property, Width) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Vector:
    {
        FVector Edited = *static_cast<FVector*>(Row.Value);
        return DrawNumbers(Id, &Edited.X, 3, 1.0f, "", Property, Width) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Rotation:
    {
        float Angles[3];
        FProperties::GetAngles(Row.Value, Angles);
        return DrawNumbers(Id, Angles, 3, 0.5f, "\xC2\xB0", Property, Width) && FProperties::SetAngles(Row.Value, Angles, BeforeWrite);
    }
    case EPropertyKind::Color:
    {
        FColor Edited = *static_cast<FColor*>(Row.Value);
        return SUI::ColorHexField(Id, Edited) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Curve:
    {
        FCurve Edited = *static_cast<FCurve*>(Row.Value);
        return SUI::CurveField(Id, Edited, Width) && FProperties::Write(Row.Value, MoveTemp(Edited), BeforeWrite);
    }
    case EPropertyKind::Enum:
    case EPropertyKind::AssetId:
    case EPropertyKind::EntityRef:
    {
        // The value's name, and a menu of what it can be
        const FPropertyPickerView Picker = FProperties::DescribePicker(Row, Context);
        const EUIIcon Icon = Property.Kind == EPropertyKind::Enum ? EUIIcon::More : (Property.Kind == EPropertyKind::AssetId ? EUIIcon::Sprite : EUIIcon::Entity);
        const FString MenuId = FString::Format("{}.Choices", Id);
        if (DrawPicker(FString::Format("{}.Picker", Id), Icon, Picker.Label, Picker.bMissing, Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        if (!Picker.Tooltip.IsEmpty())
        {
            SUI::Tooltip(Picker.Tooltip);
        }
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            for (int32 Index = 0; Index < Picker.Choices.Num(); ++Index)
            {
                if (SUI::MenuItem(Picker.Choices[Index], "", Index == Picker.Chosen))
                {
                    bPicked = FProperties::Pick(Row, Context, Index, BeforeWrite) || bPicked;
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
    // Each number has its axis's color on its left edge: X red, Y green, Z blue
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Edges[] = {Colors.AxisX, Colors.AxisY, Colors.AxisZ};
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
        const FUIDragFloat Options{.Min = Property.ClampMin.Get(-3.0e38f), .Max = Property.ClampMax.Get(3.0e38f), .Speed = Speed, .Unit = Unit, .Decimals = 2, .Edge = Edges[FMath::Min(Index, 2)]};
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Id, Index), Values[Index], Options) || bChanged;
    }
    return bChanged;
}

bool SPropertyGrid::DrawPicker(FStringView Id, EUIIcon Icon, FStringView Label, bool bMissing, float Width)
{
    // A field-like button: the icon, the label, and an arrow at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Picker(Id, {Width, SUI::GetFieldHeight()});
    const FVector2 Size = Picker.GetSize();
    const float Rounding = SUI::Scaled(3.0f);
    Picker.FillRect({0.0f, 0.0f}, Size, Picker.IsHovered() ? Colors.Hover : Colors.Field, Rounding);
    Picker.StrokeRect({0.0f, 0.0f}, Size, bMissing ? Colors.Missing : Colors.ControlLine, 1.0f, Rounding);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Picker.Text({SUI::Scaled(6.0f), TextTop}, SUI::IconText(Icon), bMissing ? Colors.MissingText : Colors.TextMuted);
    Picker.TextInBox({SUI::Scaled(24.0f), TextTop}, {Size.X - SUI::Scaled(20.0f), TextTop + SUI::GetLineHeight(EUIFont::Text)}, Label, bMissing ? Colors.MissingText : Colors.Text);
    Picker.Text({Size.X - SUI::Scaled(16.0f), TextTop}, SUI::IconText(EUIIcon::ChevronDown), Colors.TextFaint);
    return Picker.WasClicked();
}
