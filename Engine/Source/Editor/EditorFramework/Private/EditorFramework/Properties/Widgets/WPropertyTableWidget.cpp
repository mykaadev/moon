#include "EditorFramework/Properties/Widgets/WPropertyTableWidget.h"

#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

// The width of the column with the names, in UI pixels
static constexpr float NameWidth = 170.0f;

// What a switch before the name adds to it
static constexpr float SwitchWidth = 36.0f;

FPropertyTableEvent WPropertyTableWidget::Draw(FStringView Id, TArrayView<const FPropertyTableRow> Rows, const FPropertyGridContext& Context,
    float Height, const TFunction<void(int32 Row, const FPropertyEdit& Edit)>& OnBeforeEdit, FUITableSort* Sort)
{
    FPropertyTableEvent Event;
    TArray<FPropertyColumnView> Properties = LPropertiesLibrary::BuildColumns(Rows);
    Properties.RemoveAll([&Context](const FPropertyColumnView& Column)
    {
        return Context.HiddenProperties.ContainsByPredicate([&Column](FStringView Hidden) { return Column.Path == Hidden || Column.Path.StartsWith(FString::Format("{}.", Hidden)); });
    });
    const bool bSwitches = Rows.Num() > 0 && Rows[0].bOn.IsSet();
    TArray<FUIColumn> Columns;
    Columns.Add(FUIColumn::Fixed("Name", NameWidth + (bSwitches ? SwitchWidth : 0.0f)));
    for (const FPropertyColumnView& Column : Properties)
    {
        Columns.Add(FUIColumn::Fixed(Column.Label, Column.Width));
    }
    if (!LUILibrary::BeginTable(Id, Columns, Height, true, Sort))
    {
        return Event;
    }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FPropertyTableRow& Row = Rows[Index];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (!LUILibrary::IsRowVisible())
        {
            continue;
        }
        const FString RowId = FString::Format("{}.{}", Id, Index);
        if (LUILibrary::SelectableRow(RowId, Row.bSelected))
        {
            Event.Picked = Index;
        }
        Event.Opened = LUILibrary::WasDoubleClicked() ? Index : Event.Opened;
        Event.Menu = LUILibrary::WasRightClicked() ? Index : Event.Menu;
        LUILibrary::Tooltip(FString::Format("{}\nClick to select it; its values are in the columns to the right.", Row.Name));
        bool bOn = Row.bOn.Get(true);
        if (Row.bOn.IsSet())
        {
            Event.Toggled = LUILibrary::Switch(FString::Format("##{}.On", RowId), bOn) ? Index : Event.Toggled;
            LUILibrary::Tooltip(FString::Format("{}\nTurns it on or off.", Row.Name));
            LUILibrary::SameLine();
        }
        LUILibrary::Icon(Row.Icon, Row.Color);
        LUILibrary::SameLine();
        if (Row.NewName != nullptr)
        {
            FUIValueField Options;
            Options.bFocus = Row.bFocusName;
            LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
            Event.Named = LUILibrary::ValueField("Name", *Row.NewName, Options) != EUIFieldEvent::None ? Index : Event.Named;
        }
        else
        {
            LUILibrary::TextClipped(Row.Name, LUILibrary::GetAvailableSize().X, bOn ? EUITone::Normal : EUITone::Faint);
        }

        // The properties of the row's own type, in their columns; the others stay empty
        const TArray<FPropertyRowView> Values = LPropertiesLibrary::BuildRows(RowId, *Row.Struct, Row.Object, Context);
        const MUIDisabledScope Disabled(Row.bReadOnly);
        const FPropertyEditFunction BeforeEdit = [&OnBeforeEdit, Index](const FPropertyEdit& Edit)
        {
            if (OnBeforeEdit)
            {
                OnBeforeEdit(Index, Edit);
            }
        };
        for (const FPropertyColumnView& Column : Properties)
        {
            LUILibrary::TableColumn();
            Event.Changed = DrawCell(Values, Column.Path, Context, BeforeEdit) ? Index : Event.Changed;
        }
    }
    LUILibrary::EndTable();
    return Event;
}

bool WPropertyTableWidget::DrawCell(const TArray<FPropertyRowView>& Values, FStringView Path, const FPropertyGridContext& Context,
    const FPropertyEditFunction& OnBeforeEdit)
{
    const FPropertyRowView* const Value = Values.FindByPredicate([Path](const FPropertyRowView& Entry)
    {
        return Entry.Path == Path && Entry.Type != EPropertyRow::Category;
    });
    if (Value == nullptr)
    {
        return false;
    }
    if (Value->Type == EPropertyRow::Value || Value->Type == EPropertyRow::AnyOf)
    {
        return WPropertyGridWidget::DrawValue(*Value, Context, LUILibrary::GetAvailableSize().X, OnBeforeEdit);
    }
    LUILibrary::TextClipped(Value->Text, LUILibrary::GetAvailableSize().X, EUITone::Faint);
    return false;
}
