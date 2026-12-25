#include "Properties/UI/SPropertyGrid.h"

#include "Assets/MAssetRegistry.h"
#include "Math/FCurve.h"
#include "Menus/FEditorMenus.h"
#include "Properties/Library/FProperties.h"
#include "Properties/Library/FPropertiesSteps.h"
#include "Properties/UI/SAssetPicker.h"
#include "Reflection/Data/FReflectionInfo.h"
#include "Reflection/Library/FPropertyText.h"
#include "Thumbnails/UI/SAssetThumbnail.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIMenuSearch.h"
#include "UI/Widgets/SUIScopes.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    bool bChanged = false;
    int32 FoldedDepth = IndexNone;
    const bool bPopupOpen = SUI::IsPopupOpen();
    TArray<FPropertyRowView> Rows = FProperties::BuildRows(Id, Struct, Object, Context);
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FPropertyRowView& Row = Rows[Index];

        // The rows under a folded one stay hidden
        if (FoldedDepth != IndexNone && Row.Depth > FoldedDepth)
        {
            continue;
        }

        // A row out of view stays empty, but not the one of an open menu, nor a curve, whose row is taller than the others
        SUI::TableRow();
        const bool bCurve = Row.Property != nullptr && Row.Property->Type == EPropertyType::Curve;
        const bool bRowChanged = (bCurve || bPopupOpen || SUI::IsRowVisible()) && DrawRow(Row, Context, OnBeforeEdit);
        FoldedDepth = IsFolded(Row) ? Row.Depth : IndexNone;
        bChanged = bChanged || bRowChanged;

        // The rows after a changed list or type point at values that may be gone
        if (bRowChanged && (Row.Type == EPropertyRow::List || Row.Type == EPropertyRow::AnyOf || Row.ElementIndex != IndexNone))
        {
            Rows = FProperties::BuildRows(Id, Struct, Object, Context);
        }
    }
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::DrawRow(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    if (Row.Type == EPropertyRow::Category)
    {
        SUI::TableColumn();
        SUI::Indent(GetIndent(Row));
        SUI::TextInFont(Row.Label, EUIFont::Section, EUITone::Faint);
        SUI::Unindent(GetIndent(Row));
        return false;
    }
    if (DrawLabel(Row, Context, OnBeforeEdit))
    {
        return true;
    }
    switch (Row.Type)
    {
    case EPropertyRow::ReadOnly:
        DrawReadOnly(Row);
        return false;
    case EPropertyRow::Mixed:
        DrawMixed(Row, Context);
        return false;
    case EPropertyRow::Value:
    case EPropertyRow::AnyOf:
        return DrawValueRow(Row, Context, OnBeforeEdit);
    case EPropertyRow::List:
        return DrawListRow(Row, OnBeforeEdit);
    case EPropertyRow::Category:
    case EPropertyRow::Struct:
        return false;
    }
    return false;
}

bool SPropertyGrid::DrawLabel(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // Reads the label before the value's cell begins, which forgets it
    SUI::TableColumn();
    SUI::Indent(GetIndent(Row));
    bool bRightClicked = false;
    if (Row.Type == EPropertyRow::Struct || Row.bFolds)
    {
        // It folds the rows under it
        const bool bFolded = IsFolded(Row);
        const SUIIdScope FoldScope(Row.Id);
        if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Unfold" : "Fold"))
        {
            if (bFolded)
            {
                GetFoldedRows().Remove(Row.Id);
            }
            else
            {
                GetFoldedRows().Add(Row.Id);
            }
        }
        SUI::SameLine(2.0f);
        SUI::Text(Row.Label);
        bRightClicked = SUI::WasRightClicked();
    }
    else
    {
        SUI::Text(Row.Label, EUITone::Muted);
        bRightClicked = SUI::WasRightClicked();
    }
    SUI::Unindent(GetIndent(Row));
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

float SPropertyGrid::GetIndent(const FPropertyRowView& Row)
{
    return static_cast<float>(Row.Depth) * 12.0f;
}

TSet<FString>& SPropertyGrid::GetFoldedRows()
{
    static TSet<FString> Folded;
    return Folded;
}

bool SPropertyGrid::IsFolded(const FPropertyRowView& Row)
{
    return (Row.Type == EPropertyRow::Struct || Row.bFolds) && GetFoldedRows().Contains(Row.Id);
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
    SUI::Tooltip("They have different values here; click to set one value for all of them");
}

bool SPropertyGrid::DrawValueRow(
    const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // The field, and an arrow back to the default when the value differs from it
    const float ResetWidth = Row.bChanged ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
    bool bChanged = DrawValue(Row, Context, SUI::GetAvailableSize().X - ResetWidth, OnBeforeEdit);
    if (Row.bChanged)
    {
        // Every row has the same arrow, so each needs an id of its own
        const SUIIdScope ResetScope(Row.Id);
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
    // How many elements, an add button, and a reset arrow when it differs
    const SUIIdScope ListScope(Row.Id);
    const float ButtonsWidth = (SUI::GetFieldHeight() + SUI::GetItemSpacing().X) * (Row.bChanged ? 2.0f : 1.0f);
    SUI::Text(Row.Text, EUITone::Faint);
    SUI::SameLine();
    SUI::AlignRight(ButtonsWidth - SUI::GetItemSpacing().X);
    bool bChanged = false;
    const bool bPicksType = Row.Property->List->Element.Type == EPropertyType::AnyOf;
    if (SUI::IconButton(EUIIcon::Plus, "Add an element at the end"))
    {
        if (bPicksType)
        {
            SUI::OpenPopupMenu("Types");
        }
        else
        {
            bChanged = FProperties::AppendElement(Row, OnBeforeEdit);
        }
    }
    if (bPicksType && SUI::BeginPopupMenu("Types"))
    {
        const int32 Picked = SAssetPicker::DrawMenu(Row.Id, FProperties::DescribeTypes(Row));
        if (Picked != IndexNone)
        {
            SUI::ClosePopup();
        }
        SUI::EndPopupMenu();
        bChanged = Picked != IndexNone && FProperties::AppendType(Row, Picked, OnBeforeEdit);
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
        // While others differ, the box is neither on nor off, and a click switches all of them on
        const SUIMixedScope Mixed(Row.bOthersDiffer);
        bool bEdited = !Row.bOthersDiffer && FProperties::Read<bool>(Row);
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
        if (!SUI::DragInt(Id, Edited, Min, Max) && !WasSetForOthers(Row))
        {
            return false;
        }
        FProperties::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Float:
        return DrawFloat(Row, Context, Width, OnBeforeEdit);
    case EPropertyType::String:
    {
        if (!Property.MeshPartOf.IsEmpty() || (Context.GetChoices && Context.GetChoices(Row).IsSet()))
        {
            return DrawChoices(Row, Context, Width, OnBeforeEdit);
        }
        const FString& Before = FProperties::Read<FString>(Row);
        FString Edited = Before;
        FUIValueField Options;
        Options.Hint = Context.Hint;
        if (SUI::ValueField(Id, Edited, Options) != EUIFieldEvent::Submitted || (Edited == Before && !WasSetForOthers(Row)))
        {
            return false;
        }
        FProperties::Write(Row, MoveTemp(Edited), OnBeforeEdit);
        return true;
    }
    case EPropertyType::Vector2:
    {
        FVector2 Edited = FProperties::Read<FVector2>(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Edited.X, 2, 1.0f, Context.bCompact ? FString() : Property.Units, Width, Entered))
        {
            return false;
        }
        FProperties::Write(Row, Edited, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Vector:
    {
        FVector Edited = FProperties::Read<FVector>(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Edited.X, 3, 1.0f, Context.bCompact ? FString() : Property.Units, Width, Entered))
        {
            return false;
        }
        FProperties::Write(Row, Edited, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Rotation:
    {
        FVector Angles = FProperties::GetAngles(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Angles.X, 3, 0.5f, "\xC2\xB0", Width, Entered))
        {
            return false;
        }
        FProperties::SetAngles(Row, Angles, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Color:
    {
        FColor Edited = FProperties::Read<FColor>(Row);
        if (!SUI::ColorHexField(Id, Edited) && !WasSetForOthers(Row))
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
    case EPropertyType::AnyOf:
        return DrawChoices(Row, Context, Width, OnBeforeEdit);
    case EPropertyType::Struct:
    case EPropertyType::List:
        return false;
    }
    return false;
}

bool SPropertyGrid::WasSetForOthers(const FPropertyRowView& Row)
{
    // A field that is only clicked and left sets nothing
    return Row.bOthersDiffer && SUI::WasEntered();
}

bool SPropertyGrid::DrawFloat(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)
{
    // Limited on both sides: a slider, with the number beside it
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    FUIDragFloat Options;
    Options.Min = Property.ClampMin.Get(-3.0e38f);
    Options.Max = Property.ClampMax.Get(3.0e38f);
    Options.Unit = Property.Units;
    float Edited = FProperties::Read<float>(Row);
    bool bEdited = false;
    if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet() && !Context.bCompact)
    {
        const float NumberWidth = FMath::Min(SUI::Scaled(64.0f), Width * 0.35f);
        SUI::SetNextWidth(Width - NumberWidth - SUI::GetItemSpacing().X);
        bEdited = SUI::SliderFloat(FString::Format("{}.Slider", Id), Edited, Options.Min, Options.Max, Options.Decimals, false);
        SUI::SameLine();
        SUI::SetNextWidth(NumberWidth);
        Options.Speed = 0.01f;
        bEdited = SUI::DragFloat(Id, Edited, Options) || bEdited;
    }
    else
    {
        Options.Speed = 0.1f;
        bEdited = SUI::DragFloat(Id, Edited, Options);
    }
    if (!bEdited && !WasSetForOthers(Row))
    {
        return false;
    }
    FProperties::Write(Row, Edited, OnBeforeEdit);
    return true;
}

bool SPropertyGrid::DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // The value's name, and a menu of what it can be; the choices of a long list are made once, as the menu opens
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    FPropertyPickerView Picker = FProperties::DescribeField(Row, Context);
    if (IsFolded(Row))
    {
        // A folded value says what is in it
        Picker.Label = Row.Text;
    }
    // An entity field shows the plain entity icon, an asset field its type's icon in the type's color
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FUIIcon Icon = EUIIcon::Box;
    FColor IconColor = Colors.EntityOther;
    if (Property.Type == EPropertyType::Enum || Property.Type == EPropertyType::String || Property.Type == EPropertyType::AnyOf)
    {
        // In a narrow place its name says enough
        Icon = Context.bCompact ? EUIIcon::None : EUIIcon::Ellipsis;
        IconColor = Colors.TextMuted;
    }
    else if (Property.Type == EPropertyType::AssetId)
    {
        const FAssetTypeDesc* const Type =
            Context.Assets != nullptr ? Context.Assets->GetAssetTypes().FindDesc(FPropertiesSteps::GetAssetType(Property)) : nullptr;
        Icon = Type != nullptr ? Type->Icon : EUIIcon::Image;
        IconColor = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : Colors.EntityOther;
    }
    if (Context.bCompact)
    {
        ShortenLabel(Picker, Context.Hint);
    }
    const FString MenuId = FString::Format("{}.Choices", Id);
    // An asset dragged from the Content Browser that the field takes; set on drop
    const TOptional<FString> Dragged = SUI::GetDragged(FEditorMenus::AssetDrag.GetText());
    const bool bWelcome = Dragged.IsSet() && FProperties::CanDrop(Row, Context, Dragged.GetValue());
    // An asset field ends with a Show in Content Browser button
    const bool bBrowse = Property.Type == EPropertyType::AssetId && Context.OnBrowseAsset;
    const float BrowseWidth = bBrowse ? SUI::GetFieldHeight() + SUI::GetItemSpacing().X : 0.0f;
    FUIDrop Drop;
    if (SAssetPicker::DrawField(FString::Format("{}.Picker", Id), Icon, IconColor, Picker.Label, Picker.bMissing, Picker.bFaint, Width - BrowseWidth,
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
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return false;
    }
    const TFunction<FPropertyPickerView()> GetPicker = [&Row, &Context]()
    {
        return FProperties::DescribePicker(Row, Context);
    };
    FPropertyPickerView Choices;
    const int32 Picked = SAssetPicker::DrawMenu(Id, GetPicker, Choices);
    if (Picked != IndexNone)
    {
        SUI::ClosePopup();
    }
    SUI::EndPopupMenu();
    return Picked != IndexNone && FProperties::Pick(Row, Context, Choices, Picked, OnBeforeEdit);
}

void SPropertyGrid::ShortenLabel(FPropertyPickerView& Picker, FStringView Hint)
{
    if (Picker.Label.IsEmpty() || Picker.Label == "None")
    {
        Picker.Label = Hint.IsEmpty() ? FString("None") : FString(Hint);
        Picker.bFaint = true;
        return;
    }

    // Without the component that a property is of, which the tooltip has
    const int32 Dot = Picker.Label.View().Find(".");
    if (Dot != IndexNone && !Picker.Label.Contains(" "))
    {
        Picker.Tooltip = Picker.Tooltip.IsEmpty() ? Picker.Label : FString::Format("{}\n{}", Picker.Label, Picker.Tooltip);
        Picker.Label = Picker.Label.Mid(Dot + 1).Replace(".", " ");
    }
}

void SPropertyGrid::DrawBrowseButton(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const FAssetId& Asset = FProperties::Read<FAssetId>(Row);
    const bool bKnown = Asset.IsValid() && Context.Assets != nullptr && Context.Assets->FindAsset(Asset) != nullptr;
    const SUIIdScope Scope(Row.Id);
    SUI::SameLine();
    const SUIDisabledScope Disabled(!bKnown);
    if (SUI::IconButton(EUIIcon::Search, bKnown ? "Show in Content Browser" : "No asset to show: pick one first."))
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
    if (SUI::MenuItem("Duplicate"))
    {
        bEdited = FProperties::DuplicateElement(Row, OnBeforeEdit);
    }
    if (Row.List->Element.Type == EPropertyType::AnyOf)
    {
        // Also from and to another list of the same kind
        if (SUI::MenuItem("Copy"))
        {
            SUI::CopyToClipboard(FPropertyText::WriteValue(*Row.Property, Row.Value));
        }
        const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
        if (SUI::MenuItem("Paste Below", "", false, FProperties::CanPasteElement(Row, Clipboard)))
        {
            bEdited = FProperties::PasteElement(Row, Clipboard, OnBeforeEdit);
        }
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

FPropertyEditFunction SPropertyGrid::NameEntered(const FPropertyEditFunction& OnBeforeEdit, int32 Entered)
{
    return [&OnBeforeEdit, Entered](const FPropertyEdit& Edit)
    {
        FPropertyEdit Named = Edit;
        Named.EnteredNumber = Entered;
        FPropertiesSteps::NotifyBeforeEdit(OnBeforeEdit, Named);
    };
}

bool SPropertyGrid::DrawNumbers(const FPropertyRowView& Row, float* Values, int32 Count, float Speed, FStringView Unit,
    float Width, int32& OutEntered)
{
    // Each number has its axis's color on its left edge: X red, Y green, Z blue
    const FPropertyInfo& Property = *Row.Property;
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Edges[] = {Colors.AxisX, Colors.AxisY, Colors.AxisZ};
    const float Spacing = SUI::GetItemSpacing().X;
    const float FieldWidth = (Width - Spacing * static_cast<float>(Count - 1)) / static_cast<float>(Count);
    FUIDragFloat Options;
    Options.Min = Property.ClampMin.Get(-3.0e38f);
    Options.Max = Property.ClampMax.Get(3.0e38f);
    Options.Decimals = Unit == "px" ? 0 : Options.Decimals;
    Options.Speed = Speed;
    Options.Unit = Unit;
    bool bChanged = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine();
        }
        SUI::SetNextWidth(FieldWidth);
        Options.Edge = Edges[FMath::Min(Index, 2)];
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Row.Id, Index), Values[Index], Options) || bChanged;
        OutEntered = WasSetForOthers(Row) ? Index : OutEntered;
    }
    return bChanged || OutEntered != IndexNone;
}

