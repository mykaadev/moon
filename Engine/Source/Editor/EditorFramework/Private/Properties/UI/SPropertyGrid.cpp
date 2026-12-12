#include "Properties/UI/SPropertyGrid.h"

#include "Assets/MAssetRegistry.h"
#include "Math/FCurve.h"
#include "Menus/FEditorMenus.h"
#include "Properties/Library/FProperties.h"
#include "Properties/Library/FPropertiesSteps.h"
#include "Reflection/Data/FReflectionInfo.h"
#include "Thumbnails/UI/SAssetThumbnail.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    bool bChanged = false;
    for (const FPropertyRowView& Row : FProperties::BuildRows(Id, Struct, Object, Context))
    {
        if (Row.Type == EPropertyRow::Category)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(Row.Label, EUIFont::Section, EUITone::Faint);
            continue;
        }
        bChanged = DrawLabel(Row, Context, OnBeforeEdit) || bChanged;
        switch (Row.Type)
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
    // The label; a changed value shows only by its reset button. A right click on it opens the caller's menu, or an
    // element's own; it is read before the value's cell begins, which forgets the label
    SUI::TableRow();
    SUI::TableColumn();
    SUI::Text(Row.Label, EUITone::Muted);
    const bool bRightClicked = SUI::WasRightClicked();
    if (!Row.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Row.Tooltip);
    }
    SUI::TableColumn();
    const FString ElementMenuId = FString::Format("{}.Element", Row.Id);
    if (bRightClicked)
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
    return Row.ElementIndex != IndexNone && DrawElementMenu(ElementMenuId, Row, OnBeforeEdit);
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

bool SPropertyGrid::DrawValueRow(
    const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // The field, and an arrow back to the default when the value differs from it
    const float ResetWidth = Row.bChanged ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
    bool bChanged = DrawValue(Row, Context, SUI::GetAvailableSize().X - ResetWidth, OnBeforeEdit);
    if (Row.bChanged)
    {
        SUI::SameLine();
        SUI::AlignRight(SUI::GetFieldHeight());
        if (SUI::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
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
        if (SUI::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            bChanged = FProperties::Reset(Row, OnBeforeEdit) || bChanged;
        }
    }
    return bChanged;
}

bool SPropertyGrid::DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // Each field edits a copy, which the library writes into the value after telling OnBeforeEdit
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    SUI::SetNextWidth(Width);
    switch (Property.Type)
    {
    case EPropertyType::Bool:
    {
        bool bEdited = FProperties::Read<bool>(Row);
        if (!SUI::Checkbox(FString::Format("##{}", Id), bEdited))
        {
            return false;
        }
        FProperties::Write(Row, bEdited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Int32:
    {
        int32 Edited = FProperties::Read<int32>(Row);
        const int32 Min = Property.ClampMin.IsSet() ? static_cast<int32>(Property.ClampMin.GetValue()) : INT32_MIN;
        const int32 Max = Property.ClampMax.IsSet() ? static_cast<int32>(Property.ClampMax.GetValue()) : INT32_MAX;
        if (!SUI::DragInt(Id, Edited, Min, Max))
        {
            return false;
        }
        FProperties::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Float:
        return DrawFloat(Row, Width, OnBeforeEdit);
    case EPropertyType::String:
    {
        if (!Property.MeshPartOf.IsEmpty())
        {
            return DrawChoices(Row, Context, Width, OnBeforeEdit);
        }
        FString Edited = FProperties::Read<FString>(Row);
        if (!SUI::TextField(Id, Edited))
        {
            return false;
        }
        FProperties::Write(Row, MoveTemp(Edited), OnBeforeEdit);
        return true;
    }
    case EPropertyType::Vector2:
    {
        FVector2 Edited = FProperties::Read<FVector2>(Row);
        if (!DrawNumbers(Id, &Edited.X, 2, 1.0f, Property.Units, Property, Width))
        {
            return false;
        }
        FProperties::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Vector:
    {
        FVector Edited = FProperties::Read<FVector>(Row);
        if (!DrawNumbers(Id, &Edited.X, 3, 1.0f, Property.Units, Property, Width))
        {
            return false;
        }
        FProperties::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Rotation:
    {
        FVector Angles = FProperties::GetAngles(Row);
        if (!DrawNumbers(Id, &Angles.X, 3, 0.5f, "\xC2\xB0", Property, Width))
        {
            return false;
        }
        FProperties::SetAngles(Row, Angles, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Color:
    {
        FColor Edited = FProperties::Read<FColor>(Row);
        if (!SUI::ColorHexField(Id, Edited))
        {
            return false;
        }
        FProperties::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Curve:
    {
        FCurve Edited = FProperties::Read<FCurve>(Row);
        if (!SUI::CurveField(Id, Edited, Width))
        {
            return false;
        }
        FProperties::Write(Row, MoveTemp(Edited), OnBeforeEdit);
        return true;
    }
    case EPropertyType::Name:
    {
        SUI::TextClipped(Property.ToText(Row.Value), Width);
        return false;
    }
    case EPropertyType::Enum:
    case EPropertyType::AssetId:
    case EPropertyType::EntityRef:
        return DrawChoices(Row, Context, Width, OnBeforeEdit);
    case EPropertyType::Struct:
    case EPropertyType::List:
        return false;
    }
    return false;
}

bool SPropertyGrid::DrawFloat(const FPropertyRowView& Row, float Width, const FPropertyEditFunction& OnBeforeEdit)
{
    // Limited on both sides: a slider, with the number beside it
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    float Edited = FProperties::Read<float>(Row);
    bool bEdited = false;
    if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
    {
        const float NumberWidth = FMath::Min(SUI::Scaled(64.0f), Width * 0.35f);
        SUI::SetNextWidth(Width - NumberWidth - SUI::GetItemSpacing().X);
        bEdited = SUI::SliderFloat(FString::Format("{}.Slider", Id), Edited, Min, Max, 2);
        SUI::SameLine();
        SUI::SetNextWidth(NumberWidth);
        bEdited = SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.01f, .Unit = Property.Units, .Decimals = 2}) || bEdited;
    }
    else
    {
        bEdited = SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.1f, .Unit = Property.Units, .Decimals = 2});
    }
    if (bEdited)
    {
        FProperties::Write(Row, Edited, OnBeforeEdit);
    }
    return bEdited;
}

bool SPropertyGrid::DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // The value's name, and a menu of what it can be
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    const FPropertyPickerView Picker = FProperties::DescribePicker(Row, Context);
    // An entity field shows the plain entity icon, an asset field its type's icon in the type's color
    const FUIColors& Colors = SUI::GetStyle().Colors;
    EUIIcon Icon = EUIIcon::Box;
    FColor IconColor = Colors.EntityOther;
    if (Property.Type == EPropertyType::Enum || Property.Type == EPropertyType::String)
    {
        Icon = EUIIcon::Ellipsis;
        IconColor = Colors.TextMuted;
    }
    else if (Property.Type == EPropertyType::AssetId)
    {
        const FAssetTypeDesc* const Type =
            Context.Assets != nullptr ? Context.Assets->GetAssetTypes().FindDesc(FPropertiesSteps::GetAssetType(Property)) : nullptr;
        Icon = Type != nullptr ? Type->Icon : EUIIcon::Image;
        IconColor = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : Colors.EntityOther;
    }
    const FString MenuId = FString::Format("{}.Choices", Id);
    // An asset dragged from the Content Browser that the field takes: outlined while it is dragged, set when let go on it
    const TOptional<FString> Dragged = SUI::GetDragged(FEditorMenus::AssetDrag.GetText());
    const bool bWelcome = Dragged.IsSet() && FProperties::CanDrop(Row, Context, Dragged.GetValue());
    // An asset field ends with Browse to Asset, which shows the asset in the Content Browser
    const bool bBrowse = Property.Type == EPropertyType::AssetId && Context.OnBrowseAsset;
    const float BrowseWidth = bBrowse ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
    FUIDrop Drop;
    if (DrawPicker(FString::Format("{}.Picker", Id), Icon, IconColor, Picker.Label, Picker.bMissing, Width - BrowseWidth,
            Picker.Current.IsSet() ? &Picker.Current.GetValue() : nullptr, bWelcome, Drop))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (!Picker.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Picker.Tooltip);
    }
    if (bBrowse)
    {
        DrawBrowseButton(Row, Context);
    }
    if (Drop.bDropped && FProperties::Drop(Row, Context, Drop.Payload, OnBeforeEdit))
    {
        return true;
    }
    bool bPicked = false;
    if (!Picker.Thumbnails.IsEmpty() && SUI::BeginPopupMenu(MenuId))
    {
        // Assets as rows, each with its picture and type
        const int32 Picked = DrawAssetMenu(Id, Picker);
        SUI::EndPopupMenu();
        return Picked != IndexNone && FProperties::Pick(Row, Context, Picked, OnBeforeEdit);
    }
    if (Picker.Thumbnails.IsEmpty() && SUI::BeginPopupMenu(MenuId))
    {
        for (int32 Index = 0; Index < Picker.Choices.Num(); ++Index)
        {
            if (SUI::MenuItem(Picker.Choices[Index], "", Index == Picker.Chosen))
            {
                bPicked = FProperties::Pick(Row, Context, Index, OnBeforeEdit) || bPicked;
            }
        }
        SUI::EndPopupMenu();
    }
    return bPicked;
}

void SPropertyGrid::DrawBrowseButton(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FAssetId& Asset = FProperties::Read<FAssetId>(Row);
    const bool bKnown = Asset.IsValid() && Context.Assets != nullptr && Context.Assets->FindAsset(Asset) != nullptr;
    const SUIIdScope Scope(Row.Id);
    SUI::SameLine();
    const SUIDisabledScope Disabled(!bKnown);
    if (SUI::IconButton(EUIIcon::Search, bKnown ? "Browse to Asset" : "No asset to browse to: pick one first."))
    {
        Context.OnBrowseAsset(Asset);
    }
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

bool SPropertyGrid::DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit,
    const FPropertyInfo& Property, float Width)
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
        const FUIDragFloat Options{.Min = Property.ClampMin.Get(-3.0e38f),
            .Max = Property.ClampMax.Get(3.0e38f),
            .Speed = Speed,
            .Unit = Unit,
            .Decimals = 2,
            .Edge = Edges[FMath::Min(Index, 2)]};
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Id, Index), Values[Index], Options) || bChanged;
    }
    return bChanged;
}

bool SPropertyGrid::DrawPicker(FStringView Id, EUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, float Width,
    const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop)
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
        Picker.Text({SUI::Scaled(6.0f), TextTop}, SUI::IconText(Icon), bMissing ? Colors.MissingText : IconColor);
    }
    Picker.TextInBox({SUI::Scaled(24.0f), TextTop},
        {Size.X - SUI::Scaled(20.0f), TextTop + SUI::GetLineHeight(EUIFont::Text)}, Label,
        bMissing ? Colors.MissingText : Colors.Text);
    Picker.Text({Size.X - SUI::Scaled(16.0f), TextTop}, SUI::IconText(EUIIcon::ChevronDown), Colors.TextFaint);

    // While an asset it takes is dragged: outlined, and filled while the drag is over it
    if (bWelcome)
    {
        OutDrop = Picker.GetDrop(FEditorMenus::AssetDrag.GetText());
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
        // A row: the picture, then the name over the type in its color; the one in use is marked
        bool bClicked = false;
        {
            const SUICanvas Row(FString::Format("{}.Choice{}", Id, Index), {RowWidth, RowHeight});
            const FVector2 Size = Row.GetSize();
            const bool bChosen = Index == Picker.Chosen;
            if (bChosen || Row.IsHovered())
            {
                Row.FillRect({0.0f, 0.0f}, Size, bChosen ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(3.0f));
            }
            SAssetThumbnail::Draw(Row, Picker.Thumbnails[Index], {Inset, Inset},
                {Inset + PictureSide, Inset + PictureSide}, SUI::Scaled(3.0f));
            const float TextLeft = Inset * 3.0f + PictureSide;
            const float NameTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text) - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
            Row.TextInBox({TextLeft, NameTop}, {Size.X - Inset, NameTop + SUI::GetLineHeight(EUIFont::Text)},
                Picker.Choices[Index], Colors.Text);
            {
                const SUIFontScope Small(EUIFont::Small);
                Row.Text({TextLeft, NameTop + SUI::GetLineHeight(EUIFont::Text)}, Picker.Notes[Index], Picker.Thumbnails[Index].Color);
            }
            if (bChosen)
            {
                Row.Text({Size.X - SUI::Scaled(20.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f},
                    SUI::IconText(EUIIcon::Check), Colors.Accent);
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
            SUI::TextInFont(Picker.Paths[Index], EUIFont::Small, EUITone::Muted);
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
