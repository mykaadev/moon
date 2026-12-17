#include "Properties/UI/SPropertyTable.h"

#include "Properties/Library/FProperties.h"
#include "Properties/UI/SPropertyGrid.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

// The width of the column with the names, in UI pixels
static constexpr float NameWidth = 170.0f;

FPropertyTableEvent SPropertyTable::Draw(FStringView Id, TArrayView<const FPropertyTableRow> Rows, const FPropertyGridContext& Context,
    float Height, const TFunction<void(int32 Row, const FPropertyEdit& Edit)>& OnBeforeEdit)
{
    FPropertyTableEvent Event;
    TArray<FPropertyColumnView> Properties = FProperties::BuildColumns(Rows);
    Properties.RemoveAll([&Context](const FPropertyColumnView& Column)
    {
        return Column.Path == Context.HiddenProperty;
    });
    TArray<FUIColumn> Columns;
    Columns.Add(FUIColumn::Fixed("Name", NameWidth));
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
        SUI::Icon(Row.Icon, Row.Color);
        SUI::SameLine();
        SUI::TextClipped(Row.Name, SUI::GetAvailableSize().X);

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
    if (Value->Type == EPropertyRow::Value)
    {
        return SPropertyGrid::DrawValue(*Value, Context, SUI::GetAvailableSize().X, OnBeforeEdit);
    }
    SUI::TextClipped(Value->Text, SUI::GetAvailableSize().X, EUITone::Faint);
    return false;
}
