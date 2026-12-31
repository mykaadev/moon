#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Math/Types/FCurve.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Types/FReflectionInfo.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesStepsLibrary.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "EditorFramework/Thumbnails/Widgets/WAssetThumbnailWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUIMenuSearchWidget.h"

/** How much of a number a drag changes for each pixel */
static constexpr float DragShare = 0.005f;

/** How many lines a text with several of them shows before it scrolls */
static constexpr int32 MostLines = 24;

bool WPropertyGridWidget::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    if (!LUILibrary::BeginProperties(Id))
    {
        return false;
    }
    FPropertyGridContext Shown = Context;
    Shown.OpenedRows = &GetOpenedRows();
    bool bChanged = false;
    int32 FoldedDepth = IndexNone;
    const bool bPopupOpen = LUILibrary::IsPopupOpen();
    TArray<FPropertyRowView> Rows = LPropertiesLibrary::BuildRows(Id, Struct, Object, Shown);
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FPropertyRowView& Row = Rows[Index];

        // The rows under a folded one stay hidden
        if (FoldedDepth != IndexNone && Row.Depth > FoldedDepth)
        {
            continue;
        }

        // A row out of view stays empty, but not the one of an open menu, nor one that can be taller than the others, such as a curve
        LUILibrary::TableRow();
        const bool bTall = Row.Property != nullptr
            && (Row.Property->Type == EPropertyType::Curve || (Row.Property->Type == EPropertyType::Struct && Row.Type == EPropertyRow::Value));
        const bool bRowChanged = (bTall || bPopupOpen || LUILibrary::IsRowVisible()) && DrawRow(Row, Shown, OnBeforeEdit);
        FoldedDepth = IsFolded(Row) ? Row.Depth : IndexNone;
        bChanged = bChanged || bRowChanged;

        // The rows after a changed list or type point at values that may be gone
        if (bRowChanged && (Row.Type == EPropertyRow::List || Row.Type == EPropertyRow::AnyOf || Row.ElementIndex != IndexNone))
        {
            Rows = LPropertiesLibrary::BuildRows(Id, Struct, Object, Shown);
        }
    }
    LUILibrary::EndProperties();
    return bChanged;
}

bool WPropertyGridWidget::DrawRows(FStringView Id, TArrayView<const FPropertyRowView> Rows, const FPropertyGridContext& Context)
{
    if (!LUILibrary::BeginProperties(Id))
    {
        return false;
    }
    bool bChanged = false;
    for (const FPropertyRowView& Row : Rows)
    {
        LUILibrary::TableRow();
        bChanged |= DrawRow(Row, Context, {});
    }
    LUILibrary::EndProperties();
    return bChanged;
}

bool WPropertyGridWidget::DrawRow(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    if (Row.Type == EPropertyRow::Category)
    {
        LUILibrary::TableColumn();
        LUILibrary::Indent(GetIndent(Row));
        LUILibrary::TextInFont(Row.Label, EUIFont::Section, EUITone::Faint);
        LUILibrary::Unindent(GetIndent(Row));
        return false;
    }
    if (Row.Type == EPropertyRow::More)
    {
        DrawMore(Row);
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
    case EPropertyRow::More:
        return false;
    }
    return false;
}

bool WPropertyGridWidget::DrawLabel(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // Reads the label before the value's cell begins, which forgets it
    LUILibrary::TableColumn();
    LUILibrary::Indent(GetIndent(Row));
    bool bRightClicked = false;
    if (Row.Type == EPropertyRow::Struct || Row.bFolds)
    {
        // It folds the rows under it
        const bool bFolded = IsFolded(Row);
        const MUIIdScope FoldScope(Row.Id);
        if (LUILibrary::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Unfold" : "Fold"))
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
        LUILibrary::SameLine(2.0f);
        LUILibrary::Text(Row.Label);
        bRightClicked = LUILibrary::WasRightClicked();
    }
    else
    {
        LUILibrary::Text(Row.Label, EUITone::Muted);
        bRightClicked = LUILibrary::WasRightClicked();
    }
    LUILibrary::Unindent(GetIndent(Row));
    if (!Row.Tooltip.IsEmpty())
    {
        LUILibrary::Tooltip(Row.Tooltip);
    }
    LUILibrary::TableColumn();
    const FString ElementMenuId = FString::Format("{}.Element", Row.Id);
    if (bRightClicked)
    {
        if (Row.ElementIndex != IndexNone)
        {
            LUILibrary::OpenPopupMenu(ElementMenuId);
        }
        else if (Context.OnContextMenu)
        {
            Context.OnContextMenu(Row.Path);
        }
    }
    return Row.ElementIndex != IndexNone && DrawElementMenu(ElementMenuId, Row, OnBeforeEdit);
}

float WPropertyGridWidget::GetIndent(const FPropertyRowView& Row)
{
    return static_cast<float>(Row.Depth) * 12.0f;
}

TSet<FString>& WPropertyGridWidget::GetFoldedRows()
{
    static TSet<FString> Folded;
    return Folded;
}

TSet<FString>& WPropertyGridWidget::GetOpenedRows()
{
    static TSet<FString> Opened;
    return Opened;
}

void WPropertyGridWidget::DrawMore(const FPropertyRowView& Row)
{
    LUILibrary::TableColumn();
    LUILibrary::Indent(GetIndent(Row));
    const MUIIdScope MoreScope(Row.Id);
    if (LUILibrary::Button(Row.Label, EUIButton::Ghost, Row.bOpened ? EUIIcon::ChevronDown : EUIIcon::ChevronRight))
    {
        if (Row.bOpened)
        {
            GetOpenedRows().Remove(Row.Id);
        }
        else
        {
            GetOpenedRows().Add(Row.Id);
        }
    }
    LUILibrary::Tooltip(Row.Tooltip);
    LUILibrary::Unindent(GetIndent(Row));
}

bool WPropertyGridWidget::IsFolded(const FPropertyRowView& Row)
{
    return (Row.Type == EPropertyRow::Struct || Row.bFolds) && GetFoldedRows().Contains(Row.Id);
}

void WPropertyGridWidget::DrawReadOnly(const FPropertyRowView& Row)
{
    LUILibrary::Icon(EUIIcon::Lock, EUITone::Dim);
    LUILibrary::Tooltip(Row.bTransient ? "Read-only, and never saved" : "Read-only");
    LUILibrary::SameLine(5.0f);
    LUILibrary::TextInFont(Row.Text, EUIFont::MonoSmall, EUITone::Muted);
    if (Row.bTransient)
    {
        LUILibrary::SameLine(6.0f);
        LUILibrary::Tag("not saved", EUITone::Muted);
    }
}

void WPropertyGridWidget::DrawMixed(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const MUIIdScope MixedScope(Row.Path);
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    if (LUILibrary::Button("Multiple Values", EUIButton::Ghost) && Context.OnRevealMixed)
    {
        Context.OnRevealMixed(Row.Path);
    }
    LUILibrary::Tooltip("They have different values here; click to set one value for all of them");
}

bool WPropertyGridWidget::DrawValueRow(
    const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    // The field, and an arrow back to the default when the value differs from it
    const float ResetWidth = Row.bChanged ? LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().X : 0.0f;
    bool bChanged = DrawValue(Row, Context, LUILibrary::GetAvailableSize().X - ResetWidth, OnBeforeEdit);
    if (Row.bChanged)
    {
        // Every row has the same arrow, so each needs an id of its own
        const MUIIdScope ResetScope(Row.Id);
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
        if (LUILibrary::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            bChanged = LPropertiesLibrary::Reset(Row, OnBeforeEdit) || bChanged;
        }
    }
    return bChanged;
}

bool WPropertyGridWidget::DrawListRow(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    // How many elements, an add button, and a reset arrow when it differs
    const MUIIdScope ListScope(Row.Id);
    const float ButtonsWidth = (LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().X) * (Row.bChanged ? 2.0f : 1.0f);
    LUILibrary::Text(Row.Text, EUITone::Faint);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(ButtonsWidth - LUILibrary::GetItemSpacing().X);
    bool bChanged = false;
    const bool bPicksType = Row.Property->List->Element.Type == EPropertyType::AnyOf;
    if (LUILibrary::IconButton(EUIIcon::Plus, "Add an element at the end"))
    {
        if (bPicksType)
        {
            LUILibrary::OpenPopupMenu("Types");
        }
        else
        {
            bChanged = LPropertiesLibrary::AppendElement(Row, OnBeforeEdit);
        }
    }
    if (bPicksType && LUILibrary::BeginPopupMenu("Types"))
    {
        const int32 Picked = WAssetPickerWidget::DrawMenu(Row.Id, LPropertiesLibrary::DescribeTypes(Row));
        if (Picked != IndexNone)
        {
            LUILibrary::ClosePopup();
        }
        LUILibrary::EndPopupMenu();
        bChanged = Picked != IndexNone && LPropertiesLibrary::AppendType(Row, Picked, OnBeforeEdit);
    }
    if (Row.bChanged)
    {
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::RotateCcw, Row.ResetTooltip))
        {
            bChanged = LPropertiesLibrary::Reset(Row, OnBeforeEdit) || bChanged;
        }
    }
    return bChanged;
}

bool WPropertyGridWidget::DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // Each field edits a copy, which the library writes into the value after telling OnBeforeEdit
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    LUILibrary::SetNextWidth(Width);
    switch (Property.Type)
    {
    case EPropertyType::Bool:
    {
        // While others differ, the box is neither on nor off, and a click switches all of them on
        const MUIMixedScope Mixed(Row.bOthersDiffer);
        bool bEdited = !Row.bOthersDiffer && LPropertiesLibrary::Read<bool>(Row);
        if (!LUILibrary::Checkbox(FString::Format("##{}", Id), bEdited))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, bEdited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Int32:
    {
        int32 Edited = LPropertiesLibrary::Read<int32>(Row);
        const int32 Min = Property.ClampMin.IsSet() ? static_cast<int32>(Property.ClampMin.GetValue()) : INT32_MIN;
        const int32 Max = Property.ClampMax.IsSet() ? static_cast<int32>(Property.ClampMax.GetValue()) : INT32_MAX;
        if (!LUILibrary::DragInt(Id, Edited, Min, Max) && !WasSetForOthers(Row))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Float:
        return DrawFloat(Row, Context, Width, OnBeforeEdit);
    case EPropertyType::String:
    {
        if (Property.bSuggests && Context.GetChoices)
        {
            return DrawSuggested(Row, Context, Width, OnBeforeEdit);
        }
        if (!Property.MeshPartOf.IsEmpty() || (Context.GetChoices && Context.GetChoices(Row).IsSet()))
        {
            return DrawChoices(Row, Context, Width, OnBeforeEdit);
        }
        return DrawText(Row, Context, OnBeforeEdit);
    }
    case EPropertyType::Vector2:
    {
        FVector2 Edited = LPropertiesLibrary::Read<FVector2>(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Edited.X, 2, 1.0f, Context.bCompact ? FString() : Property.Units, Width, Entered))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, Edited, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Vector:
    {
        FVector Edited = LPropertiesLibrary::Read<FVector>(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Edited.X, 3, 1.0f, Context.bCompact ? FString() : Property.Units, Width, Entered))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, Edited, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Rotation:
    {
        FVector Angles = LPropertiesLibrary::GetAngles(Row);
        int32 Entered = IndexNone;
        if (!DrawNumbers(Row, &Angles.X, 3, 0.5f, "\xC2\xB0", Width, Entered))
        {
            return false;
        }
        LPropertiesLibrary::SetAngles(Row, Angles, NameEntered(OnBeforeEdit, Entered));
        return true;
    }
    case EPropertyType::Color:
    {
        FColor Edited = LPropertiesLibrary::Read<FColor>(Row);
        if (!LUILibrary::ColorHexField(Id, Edited) && !WasSetForOthers(Row))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, Edited, OnBeforeEdit);
        return true;
    }
    case EPropertyType::Curve:
    {
        FCurve Edited = LPropertiesLibrary::Read<FCurve>(Row);
        if (!LUILibrary::CurveField(Id, Edited, Width))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, MoveTemp(Edited), OnBeforeEdit);
        return true;
    }
    case EPropertyType::Name:
    {
        LUILibrary::TextClipped(Property.ToText(Row.Value), Width);
        return false;
    }
    case EPropertyType::Enum:
    case EPropertyType::AssetId:
    case EPropertyType::EntityRef:
    case EPropertyType::AnyOf:
        return DrawChoices(Row, Context, Width, OnBeforeEdit);
    case EPropertyType::Struct:
    {
        const FPropertyFieldDesc* const Field = Context.Fields != nullptr ? Context.Fields->FindField(*Property.Struct) : nullptr;
        return Field != nullptr && Field->Draw(Row, Context, Width, OnBeforeEdit);
    }
    case EPropertyType::List:
        return false;
    }
    return false;
}

bool WPropertyGridWidget::WasSetForOthers(const FPropertyRowView& Row)
{
    // A field that is only clicked and left sets nothing
    return Row.bOthersDiffer && LUILibrary::WasEntered();
}

bool WPropertyGridWidget::DrawFloat(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit)
{
    // Limited on both sides: a slider, with the number beside it
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    FUIDragFloat Options;
    Options.Min = Property.ClampMin.Get(-3.0e38f);
    Options.Max = Property.ClampMax.Get(3.0e38f);
    Options.Unit = Property.Units;
    float Edited = LPropertiesLibrary::Read<float>(Row);
    bool bEdited = false;
    if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet() && !Context.bCompact)
    {
        const float NumberWidth = LMathLibrary::Min(LUILibrary::Scaled(64.0f), Width * 0.35f);
        LUILibrary::SetNextWidth(Width - NumberWidth - LUILibrary::GetItemSpacing().X);
        bEdited = LUILibrary::SliderFloat(FString::Format("{}.Slider", Id), Edited, Options.Min, Options.Max, Options.Decimals, false);
        LUILibrary::SameLine();
        LUILibrary::SetNextWidth(NumberWidth);

        // The unit shows only when it fits beside every value of the range, so it does not come and go
        const FString Longest = FString::Format("{:.{}f} {}", LMathLibrary::Max(LMathLibrary::Abs(Options.Min), LMathLibrary::Abs(Options.Max)),
            Options.Decimals, Options.Unit);
        if (LUILibrary::MeasureText(Longest) + LUILibrary::Scaled(16.0f) > NumberWidth)
        {
            Options.Unit = FStringView();
        }
        Options.Speed = 0.01f;
        bEdited = LUILibrary::DragFloat(Id, Edited, Options) || bEdited;
    }
    else
    {
        // A large number moves faster, so that a drag across the field is worth it at any size. One without a unit is most often a share,
        // near 0 to 1
        const bool bFine = Property.ClampMax.IsSet() || Property.Units.IsEmpty();
        Options.Speed = LMathLibrary::Clamp(LMathLibrary::Abs(Edited) * DragShare, bFine ? 0.01f : 0.1f, 1000.0f);
        bEdited = LUILibrary::DragFloat(Id, Edited, Options);
    }
    if (!bEdited && !WasSetForOthers(Row))
    {
        return false;
    }
    LPropertiesLibrary::Write(Row, Edited, OnBeforeEdit);
    return true;
}

bool WPropertyGridWidget::DrawText(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    const FString& Before = LPropertiesLibrary::Read<FString>(Row);
    FString Edited = Before;
    if (Row.Property->bMultiLine && !Context.bCompact)
    {
        FUITextArea Lines;
        Lines.Hint = Context.Hint;
        Lines.MaxLines = MostLines;
        if (!LUILibrary::TextArea(Row.Id, Edited, Lines))
        {
            return false;
        }
        LPropertiesLibrary::Write(Row, MoveTemp(Edited), OnBeforeEdit);
        return true;
    }
    FUIValueField Options;
    Options.Hint = Context.Hint;
    if (LUILibrary::ValueField(Row.Id, Edited, Options) != EUIFieldEvent::Submitted || (Edited == Before && !WasSetForOthers(Row)))
    {
        return false;
    }
    LPropertiesLibrary::Write(Row, MoveTemp(Edited), OnBeforeEdit);
    return true;
}

bool WPropertyGridWidget::DrawSuggested(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // The field to type in, then an arrow that opens the menu; what it lists is looked up only while it is open
    LUILibrary::SetNextWidth(Width - LUILibrary::GetFieldHeight() - LUILibrary::GetItemSpacing().X);
    bool bChanged = DrawText(Row, Context, OnBeforeEdit);
    LUILibrary::SameLine();
    const MUIIdScope Scope(Row.Id);
    if (LUILibrary::IconButton(EUIIcon::ChevronDown, "Take one that is there"))
    {
        LUILibrary::OpenPopupMenu("Suggested");
    }
    if (!LUILibrary::BeginPopupMenu("Suggested"))
    {
        return bChanged;
    }
    const TFunction<FPropertyPickerView()> GetPicker = [&Row, &Context]()
    {
        return LPropertiesLibrary::DescribePicker(Row, Context);
    };
    FPropertyPickerView Choices;
    const int32 Picked = WAssetPickerWidget::DrawMenu(Row.Id, GetPicker, Choices);
    if (Picked != IndexNone)
    {
        LUILibrary::ClosePopup();
        bChanged = LPropertiesLibrary::Pick(Row, Context, Choices, Picked, OnBeforeEdit) || bChanged;
    }
    LUILibrary::EndPopupMenu();
    return bChanged;
}

bool WPropertyGridWidget::DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
    const FPropertyEditFunction& OnBeforeEdit)
{
    // The value's name, and a menu of what it can be; the choices of a long list are made once, as the menu opens
    const FPropertyInfo& Property = *Row.Property;
    const FStringView Id = Row.Id;
    FPropertyPickerView Picker = LPropertiesLibrary::DescribeField(Row, Context);
    if (IsFolded(Row))
    {
        // A folded value says what is in it
        Picker.Label = Row.Text;
    }
    // An entity field shows the plain entity icon, an asset field its type's icon in the type's color
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    FUIIcon Icon = EUIIcon::Box;
    FColor IconColor = Colors.EntityOther;
    if (Property.Type == EPropertyType::Enum || Property.Type == EPropertyType::String || Property.Type == EPropertyType::AnyOf)
    {
        // Its name says enough
        Icon = EUIIcon::None;
    }
    else if (Property.Type == EPropertyType::AssetId)
    {
        const FAssetTypeDesc* const Type =
            Context.Assets != nullptr ? Context.Assets->GetAssetTypes().FindDesc(LPropertiesStepsLibrary::GetAssetType(Property)) : nullptr;
        Icon = Type != nullptr ? Type->Icon : EUIIcon::Image;
        IconColor = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : Colors.EntityOther;
    }
    if (Context.bCompact)
    {
        ShortenLabel(Picker, Context.Hint);
    }
    const FString MenuId = FString::Format("{}.Choices", Id);
    // An asset dragged from the Content Browser that the field takes; set on drop
    const TOptional<FString> Dragged = LUILibrary::GetDragged(FEditorMenus::AssetDrag.GetText());
    const bool bWelcome = Dragged.IsSet() && LPropertiesLibrary::CanDrop(Row, Context, Dragged.GetValue());
    // An asset field ends with a Show in Content Browser button, when it has an asset to show
    const bool bBrowse = Property.Type == EPropertyType::AssetId && Context.OnBrowseAsset && Context.Assets != nullptr
        && Context.Assets->FindAsset(LPropertiesLibrary::Read<FAssetId>(Row)) != nullptr;
    const float BrowseWidth = bBrowse ? LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().X : 0.0f;
    FUIDrop Drop;
    if (WAssetPickerWidget::DrawField(FString::Format("{}.Picker", Id), Icon, IconColor, Picker.Label, Picker.bMissing, Picker.bFaint, Width - BrowseWidth,
            Picker.Current.IsSet() ? &Picker.Current.GetValue() : nullptr, bWelcome, Drop))
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    if (!Picker.Tooltip.IsEmpty())
    {
        LUILibrary::Tooltip(Picker.Tooltip);
    }
    if (bBrowse)
    {
        DrawBrowseButton(Row, Context);
    }
    if (Drop.bDropped && LPropertiesLibrary::Drop(Row, Context, Drop.Payload, OnBeforeEdit))
    {
        return true;
    }
    if (!LUILibrary::BeginPopupMenu(MenuId))
    {
        return false;
    }
    const TFunction<FPropertyPickerView()> GetPicker = [&Row, &Context]()
    {
        return LPropertiesLibrary::DescribePicker(Row, Context);
    };
    FPropertyPickerView Choices;
    const int32 Picked = WAssetPickerWidget::DrawMenu(Id, GetPicker, Choices);
    if (Picked != IndexNone)
    {
        LUILibrary::ClosePopup();
    }
    LUILibrary::EndPopupMenu();
    return Picked != IndexNone && LPropertiesLibrary::Pick(Row, Context, Choices, Picked, OnBeforeEdit);
}

void WPropertyGridWidget::ShortenLabel(FPropertyPickerView& Picker, FStringView Hint)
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

void WPropertyGridWidget::DrawBrowseButton(const FPropertyRowView& Row, const FPropertyGridContext& Context)
{
    const MUIIdScope Scope(Row.Id);
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Search, "Show in Content Browser"))
    {
        Context.OnBrowseAsset(LPropertiesLibrary::Read<FAssetId>(Row));
    }
}

bool WPropertyGridWidget::DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!LUILibrary::BeginPopupMenu(MenuId))
    {
        return false;
    }
    const int32 Count = Row.List->GetNum(Row.ListValue);
    bool bEdited = false;
    if (LUILibrary::MenuItem("Remove"))
    {
        bEdited = LPropertiesLibrary::RemoveElement(Row, OnBeforeEdit);
    }
    if (LUILibrary::MenuItem("Duplicate"))
    {
        bEdited = LPropertiesLibrary::DuplicateElement(Row, OnBeforeEdit);
    }
    if (Row.List->Element.Type == EPropertyType::AnyOf)
    {
        // Also from and to another list of the same kind
        if (LUILibrary::MenuItem("Copy"))
        {
            LUILibrary::CopyToClipboard(LPropertyTextLibrary::WriteValue(*Row.Property, Row.Value));
        }
        const FString Clipboard(LUILibrary::GetClipboard().View().TrimStartAndEnd());
        if (LUILibrary::MenuItem("Paste Below", "", false, LPropertiesLibrary::CanPasteElement(Row, Clipboard)))
        {
            bEdited = LPropertiesLibrary::PasteElement(Row, Clipboard, OnBeforeEdit);
        }
    }
    if (LUILibrary::MenuItem("Move Up", "", false, Row.ElementIndex > 0))
    {
        bEdited = LPropertiesLibrary::MoveElement(Row, Row.ElementIndex - 1, OnBeforeEdit);
    }
    if (LUILibrary::MenuItem("Move Down", "", false, Row.ElementIndex + 1 < Count))
    {
        bEdited = LPropertiesLibrary::MoveElement(Row, Row.ElementIndex + 1, OnBeforeEdit);
    }
    LUILibrary::EndPopupMenu();
    return bEdited;
}

FPropertyEditFunction WPropertyGridWidget::NameEntered(const FPropertyEditFunction& OnBeforeEdit, int32 Entered)
{
    return [&OnBeforeEdit, Entered](const FPropertyEdit& Edit)
    {
        FPropertyEdit Named = Edit;
        Named.EnteredNumber = Entered;
        LPropertiesStepsLibrary::NotifyBeforeEdit(OnBeforeEdit, Named);
    };
}

bool WPropertyGridWidget::DrawNumbers(const FPropertyRowView& Row, float* Values, int32 Count, float Speed, FStringView Unit,
    float Width, int32& OutEntered)
{
    // Each number has its axis's color on its left edge: X red, Y green, Z blue
    const FPropertyInfo& Property = *Row.Property;
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FColor Edges[] = {Colors.AxisX, Colors.AxisY, Colors.AxisZ};
    const float Spacing = LUILibrary::GetItemSpacing().X;
    const float FieldWidth = (Width - Spacing * static_cast<float>(Count - 1)) / static_cast<float>(Count);
    FUIDragFloat Options;
    Options.Min = Property.ClampMin.Get(-3.0e38f);
    Options.Max = Property.ClampMax.Get(3.0e38f);
    Options.Decimals = Unit == "px" ? 0 : Options.Decimals;
    Options.Speed = Speed;

    // All of them show the unit, or none does
    float Widest = 0.0f;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Widest = LMathLibrary::Max(Widest, LUILibrary::MeasureText(FString::Format("{:.{}f} {}", Values[Index], Options.Decimals, Unit)));
    }
    Options.Unit = Widest + LUILibrary::GetItemSpacing().X * 2.0f <= FieldWidth ? Unit : FStringView();
    bool bChanged = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Index > 0)
        {
            LUILibrary::SameLine();
        }
        LUILibrary::SetNextWidth(FieldWidth);
        Options.Edge = Edges[LMathLibrary::Min(Index, 2)];
        bChanged = LUILibrary::DragFloat(FString::Format("{}.{}", Row.Id, Index), Values[Index], Options) || bChanged;
        OutEntered = WasSetForOthers(Row) ? Index : OutEntered;
    }
    return bChanged || OutEntered != IndexNone;
}

