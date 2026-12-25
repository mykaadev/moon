#include "Properties/UI/SPropertyTable.h"

#include "Properties/Library/FProperties.h"
#include "Properties/UI/SPropertyGrid.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

// The width of the column with the names, in UI pixels
static constexpr float NameWidth = 170.0f;

// What a switch before the name adds to it
static constexpr float SwitchWidth = 36.0f;

FPropertyTableEvent SPropertyTable::Draw(FStringView Id, TArrayView<const FPropertyTableRow> Rows, const FPropertyGridContext& Context,
    float Height, const TFunction<void(int32 Row, const FPropertyEdit& Edit)>& OnBeforeEdit)
{
    FPropertyTableEvent Event;
    TArray<FPropertyColumnView> Properties = FProperties::BuildColumns(Rows);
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
    if (!SUI::BeginTable(Id, Columns, Height))
    {
        return Event;
    }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FPropertyTableRow& Row = Rows[Index];
        SUI::TableRow();
        SUI::TableColumn();
        if (!SUI::IsRowVisible())
        {
            continue;
        }
        const FString RowId = FString::Format("{}.{}", Id, Index);
        if (SUI::SelectableRow(RowId, Row.bSelected))
        {
            Event.Picked = Index;
        }
        Event.Opened = SUI::WasDoubleClicked() ? Index : Event.Opened;
        Event.Menu = SUI::WasRightClicked() ? Index : Event.Menu;
        SUI::Tooltip(FString::Format("{}\nClick to select it; its values are in the columns to the right.", Row.Name));
        bool bOn = Row.bOn.Get(true);
        if (Row.bOn.IsSet())
        {
            Event.Toggled = SUI::Switch(FString::Format("##{}.On", RowId), bOn) ? Index : Event.Toggled;
            SUI::Tooltip(FString::Format("{}\nTurns it on or off.", Row.Name));
            SUI::SameLine();
        }
        SUI::Icon(Row.Icon, Row.Color);
        SUI::SameLine();
        SUI::TextClipped(Row.Name, SUI::GetAvailableSize().X, bOn ? EUITone::Normal : EUITone::Faint);

        // The properties of the row's own type, in their columns; the others stay empty
        const TArray<FPropertyRowView> Values = FProperties::BuildRows(RowId, *Row.Struct, Row.Object, Context);
        const SUIDisabledScope Disabled(Row.bReadOnly);
        const FPropertyEditFunction BeforeEdit = [&OnBeforeEdit, Index](const FPropertyEdit& Edit)
        {
            if (OnBeforeEdit)
            {
                OnBeforeEdit(Index, Edit);
            }
        };
        for (const FPropertyColumnView& Column : Properties)
        {
            SUI::TableColumn();
            Event.Changed = DrawCell(Values, Column.Path, Context, BeforeEdit) ? Index : Event.Changed;
        }
    }
    SUI::EndTable();
    return Event;
}

bool SPropertyTable::DrawCell(const TArray<FPropertyRowView>& Values, FStringView Path, const FPropertyGridContext& Context,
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
        return SPropertyGrid::DrawValue(*Value, Context, SUI::GetAvailableSize().X, OnBeforeEdit);
    }
    SUI::TextClipped(Value->Text, SUI::GetAvailableSize().X, EUITone::Faint);
    return false;
}
