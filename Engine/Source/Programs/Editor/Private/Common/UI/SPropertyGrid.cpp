#include "Common/UI/SPropertyGrid.h"

#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FProperties.h"
#include "Common/UI/SAssetThumbnail.h"
#include "Math/FCurve.h"
#include "Reflection/Data/FReflectionInfo.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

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
        bChanged = DrawLabel(Row, Context, OnBeforeEdit) || bChanged;
        switch (Row.Kind)
        {
        case EPropertyRow::Struct:
            SUI::Text(Row.Text, EUITone::Faint);
            break;
        case EPropertyRow::ReadOnly:
            DrawReadOnly(Row);
            break;
        case EPropertyRow::Mixed:
            DrawMixed(Row, Context);
            break;
        case EPropertyRow::Value:
            bChanged = DrawValueRow(Row, Context, OnBeforeEdit) || bChanged;
            break;
        case EPropertyRow::List:
            bChanged = DrawListRow(Row, OnBeforeEdit) || bChanged;
            break;
        case EPropertyRow::Category:
            break;
        }
    }
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::DrawLabel(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // The label, with the changed mark; a right click opens the caller's menu, or an element's own
    SUI::Property(Row.Label, Row.bChanged);
    const FString ElementMenuId = FString::Format("{}.Element", Row.Id);
    if (SUI::WasRightClicked())
    {
        if (Row.ElementIndex != IndexNone)
        {
            SUI::OpenPopupMenu(ElementMenuId);
        }
        else if (Context.OnContextMenu)
        {
            Context.OnContextMenu(Row.Path);
        }
    }
    const bool bChanged = Row.ElementIndex != IndexNone && DrawElementMenu(ElementMenuId, Row, OnBeforeEdit);
    if (!Row.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Row.Tooltip);
    }
    return bChanged;
}

void SPropertyGrid::DrawReadOnly(const FPropertyRowView& Row)
{
    SUI::Icon(EUIIcon::Lock, EUITone::Dim);
    SUI::Tooltip(Row.bTransient ? "Read-only, and never saved" : "Read-only");
    SUI::SameLine(5.0f);
    SUI::TextInFont(Row.Text, EUIFont::MonoSmall, EUITone::Muted);
    if (Row.bTransient)
    {
        SUI::SameLine(6.0f);
        SUI::Tag("not saved", EUITone::Muted);
    }
}

void SPropertyGrid::DrawMixed(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const SUIIdScope MixedScope(Row.Path);
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    if (SUI::Button("Multiple Values", EUIButton::Ghost) && Context.OnRevealMixed)
    {
        Context.OnRevealMixed(Row.Path);
    }
    SUI::Tooltip("The selected entities have different values here; click to set one value for all of them");
}

bool SPropertyGrid::DrawValueRow(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // The field, and an arrow back to the default when the value differs from it
    const float ResetWidth = Row.bChanged ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
    bool bChanged = DrawValue(Row, Context, SUI::GetAvailableSize().X - ResetWidth, OnBeforeEdit);
    if (Row.bChanged)
    {
        SUI::SameLine();
        SUI::AlignRight(SUI::GetFieldHeight());
        if (SUI::IconButton(EUIIcon::Reset, Row.ResetTooltip))
        {
            bChanged = FProperties::Reset(Row, OnBeforeEdit) || bChanged;
        }
    }
    return bChanged;
}

bool SPropertyGrid::DrawListRow(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    // How many elements, a button that adds one, and an arrow back to the default list when it differs
    const SUIIdScope ListScope(Row.Id);
    const float ButtonsWidth = (SUI::GetFieldHeight() + SUI::GetItemSpacing().X) * (Row.bChanged ? 2.0f : 1.0f);
    SUI::Text(Row.Text, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(ButtonsWidth - SUI::GetItemSpacing().X);
    bool bChanged = false;
    if (SUI::IconButton(EUIIcon::Plus, "Add an element at the end"))
    {
        bChanged = FProperties::AppendElement(Row, OnBeforeEdit);
    }
    if (Row.bChanged)
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Reset, Row.ResetTooltip))
        {
            bChanged = FProperties::Reset(Row, OnBeforeEdit) || bChanged;
        }
    }
    return bChanged;
}

bool SPropertyGrid::DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)
{
    // Each field edits a copy, which the library writes into the value after telling OnBeforeEdit
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const TFunction<void()> BeforeWrite = FProperties::MakeBeforeWrite(Row, OnBeforeEdit);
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
        return SUI::DragInt(Id, Edited, Property.ClampMin.IsSet() ? static_cast<int32>(Property.ClampMin.GetValue()) : INT32_MIN, Property.ClampMax.IsSet() ? static_cast<int32>(Property.ClampMax.GetValue()) : INT32_MAX) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Float:
        return DrawFloat(Row, Width, BeforeWrite);
    case EPropertyKind::String:
    {
        if (!Property.MeshPartOf.IsEmpty())
        {
            return DrawChoices(Row, Context, Width, BeforeWrite);
        }
        FString Edited = *static_cast<FString*>(Row.Value);
        return SUI::TextField(Id, Edited) && FProperties::Write(Row.Value, MoveTemp(Edited), BeforeWrite);
    }
    case EPropertyKind::Vector2:
    {
        FVector2 Edited = *static_cast<FVector2*>(Row.Value);
        return DrawNumbers(Id, &Edited.X, 2, 1.0f, Property.Units, Property, Width) && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Vector:
    {
        FVector Edited = *static_cast<FVector*>(Row.Value);
        return DrawNumbers(Id, &Edited.X, 3, 1.0f, Property.Units, Property, Width) && FProperties::Write(Row.Value, Edited, BeforeWrite);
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
        return DrawChoices(Row, Context, Width, BeforeWrite);
    case EPropertyKind::Struct:
    case EPropertyKind::List:
        return false;
    }
    return false;
}

bool SPropertyGrid::DrawFloat(const FPropertyRowView& Row, float Width, const TFunction<void()>& BeforeWrite)
{
    // Limited on both sides: a slider, with the number beside it
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    float Edited = *static_cast<float*>(Row.Value);
    if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
    {
        const float NumberWidth = FMath::Min(SUI::Scaled(64.0f), Width * 0.35f);
        SUI::SetNextWidth(Width - NumberWidth - SUI::GetItemSpacing().X);
        bool bEdited = SUI::SliderFloat(FString::Format("{}.Slider", Id), Edited, Min, Max, 2);
        SUI::SameLine();
        SUI::SetNextWidth(NumberWidth);
        bEdited = SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.01f, .Unit = Property.Units, .Decimals = 2}) || bEdited;
        return bEdited && FProperties::Write(Row.Value, Edited, BeforeWrite);
    }
    return SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.1f, .Unit = Property.Units, .Decimals = 2}) && FProperties::Write(Row.Value, Edited, BeforeWrite);
}

bool SPropertyGrid::DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite)
{
    // The value's name, and a menu of what it can be
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const FPropertyPickerView Picker = FProperties::DescribePicker(Row, Context);
    const EUIIcon Icon = Property.Kind == EPropertyKind::Enum || Property.Kind == EPropertyKind::String ? EUIIcon::More : (Property.Kind == EPropertyKind::AssetId ? EUIIcon::Sprite : EUIIcon::Entity);
    const FString MenuId = FString::Format("{}.Choices", Id);
    // An asset dragged from the Content Browser that the field takes: outlined while it is dragged, set when let go on it
    const TOptional<FString> Dragged = SUI::GetDragged(FAssetPlacement::DragType);
    const bool bWelcome = Dragged.IsSet() && FProperties::CanDrop(Row, Context, Dragged.GetValue());
    FUIDrop Drop;
    if (DrawPicker(FString::Format("{}.Picker", Id), Icon, Picker.Label, Picker.bMissing, Width, Picker.Current.IsSet() ? &Picker.Current.GetValue() : nullptr, bWelcome, Drop))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (Drop.bDropped && FProperties::Drop(Row, Context, Drop.Payload, BeforeWrite))
    {
        return true;
    }
    if (!Picker.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Picker.Tooltip);
    }
    bool bPicked = false;
    if (!Picker.Thumbnails.IsEmpty() && SUI::BeginPopupMenu(MenuId))
    {
        // Assets as rows, each with its picture and kind
        const int32 Picked = DrawAssetMenu(Id, Picker);
        SUI::EndPopupMenu();
        return Picked != IndexNone && FProperties::Pick(Row, Context, Picked, BeforeWrite);
    }
    if (Picker.Thumbnails.IsEmpty() && SUI::BeginPopupMenu(MenuId))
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

bool SPropertyGrid::DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return false;
    }
    const int32 Count = Row.List->GetNum(Row.ListValue);
    bool bEdited = false;
    if (SUI::MenuItem("Remove"))
    {
        bEdited = FProperties::RemoveElement(Row, OnBeforeEdit);
    }
    if (SUI::MenuItem("Move Up", "", false, Row.ElementIndex > 0))
    {
        bEdited = FProperties::MoveElement(Row, Row.ElementIndex - 1, OnBeforeEdit);
    }
    if (SUI::MenuItem("Move Down", "", false, Row.ElementIndex + 1 < Count))
    {
        bEdited = FProperties::MoveElement(Row, Row.ElementIndex + 1, OnBeforeEdit);
    }
    SUI::EndPopupMenu();
    return bEdited;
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

bool SPropertyGrid::DrawPicker(FStringView Id, EUIIcon Icon, FStringView Label, bool bMissing, float Width, const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop)
{
    // A field-like button: the icon or the asset's small picture, the label, and an arrow at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Picker(Id, {Width, SUI::GetFieldHeight()});
    const FVector2 Size = Picker.GetSize();
    const float Rounding = SUI::Scaled(3.0f);
    Picker.FillRect({0.0f, 0.0f}, Size, Picker.IsHovered() ? Colors.Hover : Colors.Field, Rounding);
    Picker.StrokeRect({0.0f, 0.0f}, Size, bMissing ? Colors.Missing : Colors.ControlLine, 1.0f, Rounding);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    if (Thumbnail != nullptr)
    {
        const float Inset = SUI::Scaled(2.0f);
        SAssetThumbnail::Draw(Picker, *Thumbnail, {Inset, Inset}, {Inset + Size.Y - Inset * 2.0f, Size.Y - Inset}, SUI::Scaled(2.0f));
    }
    else
    {
        Picker.Text({SUI::Scaled(6.0f), TextTop}, SUI::IconText(Icon), bMissing ? Colors.MissingText : Colors.TextMuted);
    }
    Picker.TextInBox({SUI::Scaled(24.0f), TextTop}, {Size.X - SUI::Scaled(20.0f), TextTop + SUI::GetLineHeight(EUIFont::Text)}, Label, bMissing ? Colors.MissingText : Colors.Text);
    Picker.Text({Size.X - SUI::Scaled(16.0f), TextTop}, SUI::IconText(EUIIcon::ChevronDown), Colors.TextFaint);

    // While an asset it takes is dragged: outlined, and filled while the drag is over it
    if (bWelcome)
    {
        OutDrop = Picker.GetDrop(FAssetPlacement::DragType);
        if (OutDrop.bOver)
        {
            Picker.FillRect({0.0f, 0.0f}, Size, Colors.Accent.WithAlpha(40), Rounding);
        }
        Picker.StrokeRect({0.0f, 0.0f}, Size, Colors.Accent, OutDrop.bOver ? 2.0f : 1.0f, Rounding);
    }
    return Picker.WasClicked();
}

int32 SPropertyGrid::DrawAssetMenu(FStringView Id, const FPropertyPickerView& Picker)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(36.0f);
    const float RowWidth = SUI::Scaled(250.0f);
    const float Inset = SUI::Scaled(3.0f);
    const float PictureSide = RowHeight - Inset * 2.0f;
    int32 Picked = IndexNone;
    for (int32 Index = 0; Index < Picker.Choices.Num(); ++Index)
    {
        // A row: the picture, then the name over the kind in its color; the one in use is marked
        bool bClicked = false;
        {
            const SUICanvas Row(FString::Format("{}.Choice{}", Id, Index), {RowWidth, RowHeight});
            const FVector2 Size = Row.GetSize();
            const bool bChosen = Index == Picker.Chosen;
            if (bChosen || Row.IsHovered())
            {
                Row.FillRect({0.0f, 0.0f}, Size, bChosen ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(3.0f));
            }
            SAssetThumbnail::Draw(Row, Picker.Thumbnails[Index], {Inset, Inset}, {Inset + PictureSide, Inset + PictureSide}, SUI::Scaled(3.0f));
            const float TextLeft = Inset * 3.0f + PictureSide;
            const float NameTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text) - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
            Row.TextInBox({TextLeft, NameTop}, {Size.X - Inset, NameTop + SUI::GetLineHeight(EUIFont::Text)}, Picker.Choices[Index], Colors.Text);
            {
                const SUIFontScope Small(EUIFont::Small);
                Row.Text({TextLeft, NameTop + SUI::GetLineHeight(EUIFont::Text)}, Picker.Notes[Index], Picker.Thumbnails[Index].Color);
            }
            if (bChosen)
            {
                Row.Text({Size.X - SUI::Scaled(20.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f}, SUI::IconText(EUIIcon::Check), Colors.Accent);
            }
            bClicked = Row.WasClicked();
        }

        // Resting on a row shows its picture large
        if (Index > 0 && SUI::BeginTooltipPanel())
        {
            {
                const float Side = SUI::Scaled(128.0f);
                const SUICanvas Preview(FString::Format("{}.Preview", Id), {Side, Side});
                SAssetThumbnail::Draw(Preview, Picker.Thumbnails[Index], {0.0f, 0.0f}, {Side, Side}, SUI::Scaled(4.0f));
            }
            SUI::TextInFont(Picker.Choices[Index], EUIFont::Small, EUITone::Muted);
            SUI::EndTooltipPanel();
        }
        if (bClicked)
        {
            Picked = Index;
            SUI::ClosePopup();
        }
    }
    return Picked;
}
