#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Types/FUIRecordScope.h"
#include "UI/Types/FUITableSort.h"

#include <imgui_internal.h>

bool LUILibrary::BeginTable(FStringView Id, TArrayView<const FUIColumn> Columns, float Height, bool bShowHeader, FUITableSort* Sort, FUISite Site)
{
    ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX;

    // Fixed columns that need more than the place there is scroll sideways, and the first one stays
    float Wanted = 0.0f;
    bool bStretches = false;
    for (const FUIColumn& Column : Columns)
    {
        Wanted += Scaled(Column.Width) + ImGui::GetStyle().CellPadding.x * 2.0f;
        bStretches |= Column.Width <= 0.0f;
    }
    const bool bSideways = !bStretches && Wanted > ImGui::GetContentRegionAvail().x;
    Flags |= bSideways ? ImGuiTableFlags_ScrollX : ImGuiTableFlags_None;
    const FString Name(Id);
    const ImVec2 OuterSize(0.0f, Height > 0.0f ? Height : LUIImGuiLibrary::FillWidth);
    if (!ImGui::BeginTable(Name.GetCStr(), Columns.Num(), Flags, OuterSize))
    {
        return false;
    }
    const ImRect Box = ImGui::GetCurrentTable()->OuterRect;
    BeginRecordedContainer("Table", Id, "RowAlt, LineSoft, Section, CellPadding", Site, LUIImGuiLibrary::FromVec2(Box.Min), LUIImGuiLibrary::FromVec2(Box.Max));
    for (const FUIColumn& Column : Columns)
    {
        const FString Label(Column.Label);
        if (Column.Width > 0.0f)
        {
            ImGui::TableSetupColumn(Label.GetCStr(), ImGuiTableColumnFlags_WidthFixed, Scaled(Column.Width));
        }
        else
        {
            ImGui::TableSetupColumn(Label.GetCStr(), ImGuiTableColumnFlags_WidthStretch, Column.Stretch);
        }
    }
    if (bShowHeader)
    {
        ImGui::TableSetupScrollFreeze(bSideways ? 1 : 0, 1);
        const MUIFontScope Scope(EUIFont::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(GetStyle().Colors.TextFaint));
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (int32 Index = 0; Index < Columns.Num(); ++Index)
        {
            if (ImGui::TableSetColumnIndex(Index))
            {
                DrawTableHeader(Columns[Index].Label, Index, Sort);
            }
        }
        ImGui::PopStyleColor();
    }
    return true;
}

void LUILibrary::DrawTableHeader(FStringView Label, int32 Column, FUITableSort* Sort)
{
    if (Sort == nullptr)
    {
        ImGui::TableHeader(FString(Label).GetCStr());
        return;
    }

    // Up, then down, then the rows' own order again
    const FUIRecordScope Record("TableHeader", Label, "TextFaint, Text", FUISite::Here());
    const bool bSorted = Sort->Column == Column;
    const FString Text = FString::Format("{}{}##Sort.{}", Label, !bSorted ? "" : Sort->bDown ? "  \xE2\x96\xBC" : "  \xE2\x96\xB2", Column);
    if (bSorted)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(GetStyle().Colors.Text));
    }
    ImGui::TableHeader(Text.GetCStr());
    if (bSorted)
    {
        ImGui::PopStyleColor();
    }
    if (ImGui::IsItemClicked())
    {
        Sort->Column = bSorted && Sort->bDown ? IndexNone : Column;
        Sort->bDown = bSorted && !Sort->bDown;
    }
    Tooltip(FString::Format("{}\nClick to sort by it, again to turn the order around, and once more for the order of the file.", Label));
}

float LUILibrary::GetTableHeight(int32 Rows, bool bShowHeader)
{
    const ImGuiStyle& ImStyle = ImGui::GetStyle();
    const float Row = LMathLibrary::Max(Scaled(GetStyle().Metrics.RowHeight), ImGui::GetFrameHeight() + ImStyle.CellPadding.y * 2.0f);
    const float Header = bShowHeader ? ImGui::GetTextLineHeight() + ImStyle.CellPadding.y * 2.0f : 0.0f;
    return Row * static_cast<float>(LMathLibrary::Max(Rows, 1)) + Header + Scaled(4.0f);
}

// The row's gutter left of the table, holding the changed mark
class WUIRowGutterWidget final
{
public: // Functions
    WUIRowGutterWidget() = delete;

    /** Finds the panel Window's widgets sit in */
    [[nodiscard]] static ImGuiWindow* FindPanel(ImGuiWindow* Window)
    {
        static constexpr ImGuiChildFlags OwnFrame = ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders | ImGuiChildFlags_FrameStyle;
        while (Window->ParentWindow != nullptr && (Window->Flags & ImGuiWindowFlags_ChildWindow) != 0 && !Window->DockIsActive
            && (Window->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_ChildMenu)) == 0 && (Window->ChildFlags & OwnFrame) == 0)
        {
            Window = Window->ParentWindow;
        }
        return Window;
    }

    /** The left edge of the table's rows */
    [[nodiscard]] static float GetRowLeft(const ImGuiTable& Table, const ImGuiWindow& Panel)
    {
        const float Edge = Panel.Rect().Min.x;
        return Table.OuterRect.Min.x - Edge <= Panel.WindowPadding.x + LUILibrary::Scaled(2.0f) ? Edge : Table.OuterRect.Min.x;
    }

    /** Fills the current row from the panel edge to the table with Color */
    static void Paint(ImU32 Color)
    {
        const ImGuiTable* const Table = ImGui::GetCurrentTable();
        if (Table == nullptr || (Color & IM_COL32_A_MASK) == 0)
        {
            return;
        }
        ImGuiWindow* const Window = ImGui::GetCurrentWindow();
        const float Left = GetRowLeft(*Table, *FindPanel(Window));
        const float Right = Table->OuterRect.Min.x;
        if (Right <= Left)
        {
            return;
        }
        ImDrawList* const DrawList = Window->DrawList;
        DrawList->PushClipRect(ImVec2(Left, Table->BgClipRect.Min.y), ImVec2(Right, Table->BgClipRect.Max.y), false);
        DrawList->AddRectFilled(ImVec2(Left, Table->RowPosY1), ImVec2(Right, Table->RowPosY1 + Table->RowMinHeight), Color);
        DrawList->PopClipRect();
    }
};

float LUIDrawLibrary::GetTableRowHeight(float Height)
{
    // Tall enough for a field plus cell padding, so a row never grows
    const float Frame = ImGui::GetFrameHeight();
    const float Wanted = LMathLibrary::Max(LUILibrary::Scaled(Height > 0.0f ? Height : LUILibrary::GetStyle().Metrics.RowHeight), Frame + ImGui::GetStyle().CellPadding.y * 2.0f);
    return Frame + LMathLibrary::Ceil((Wanted - Frame) * 0.5f) * 2.0f;
}

void LUILibrary::TableRow(float Height)
{
    ImGui::TableNextRow(ImGuiTableRowFlags_None, LUIDrawLibrary::GetTableRowHeight(Height));

    // The stripe reaches into the gutter, as the table draws it on the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table != nullptr && (Table->Flags & ImGuiTableFlags_RowBg) != 0 && IsRowVisible())
    {
        WUIRowGutterWidget::Paint(ImGui::GetColorU32((Table->RowBgColorCounter & 1) != 0 ? ImGuiCol_TableRowBgAlt : ImGuiCol_TableRowBg));
    }
}

bool LUILibrary::IsRowVisible()
{
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    return Table == nullptr
        || LUIImGuiLibrary::IsRowNeeded(Table->RowPosY1, Table->RowPosY1 + Table->RowMinHeight, Table->InnerClipRect);
}

bool LUILibrary::IsRowHovered()
{
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    return Table != nullptr && ImGui::IsWindowHovered()
        && ImGui::IsMouseHoveringRect(ImVec2(Table->InnerClipRect.Min.x, Table->RowPosY1),
            ImVec2(Table->InnerClipRect.Max.x, Table->RowPosY1 + Table->RowMinHeight));
}

void LUILibrary::TableColumn()
{
    // Centers content in the row
    ImGui::TableNextColumn();
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable())
    {
        const float Top = Table->RowPosY1 + LMathLibrary::Max(0.0f, LMathLibrary::Round((Table->RowMinHeight - ImGui::GetFrameHeight()) * 0.5f));
        const float Left = ImGui::GetCursorScreenPos().x;
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));

        // An item of no size claims the spot, so a cell may stay empty
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));
    }
    ImGui::AlignTextToFramePadding();
}

void LUILibrary::IndentGuides(int32 Depth, float Step)
{
    // One line per level, in the middle of the level's step, the full height of the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table == nullptr || Depth <= 0)
    {
        return;
    }
    const float Left = ImGui::GetCursorScreenPos().x;
    const ImU32 Color = LUIImGuiLibrary::ToU32(GetStyle().Colors.Line);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    for (int32 Level = 0; Level < Depth; ++Level)
    {
        const float X = LMathLibrary::Round(Left + Scaled(Step) * (static_cast<float>(Level) + 0.5f));
        DrawList->AddLine(ImVec2(X + 0.5f, Table->RowPosY1), ImVec2(X + 0.5f, Table->RowPosY1 + Table->RowMinHeight), Color, 1.0f);
    }
}

bool LUILibrary::Splitter(FStringView Id, float& Size, float Min, float Max, float Height, bool bShrinksRight)
{
    // A grip as wide as the gap between the areas; the line in it shows on hover and while dragged
    const float Width = ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    ImGui::InvisibleButton("##Splitter", ImVec2(Width, Height));
    ImGui::PopID();
    const bool bActive = ImGui::IsItemActive();
    const bool bHovered = ImGui::IsItemHovered();
    if (bActive || bHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
    if (bActive)
    {
        const float Moved = ImGui::GetIO().MouseDelta.x;
        Size = LMathLibrary::Clamp(Size + (bShrinksRight ? -Moved : Moved), Min, LMathLibrary::Max(Min, Max));
    }
    if (bActive || bHovered)
    {
        const ImVec2 TopLeft = ImGui::GetItemRectMin();
        const float X = LMathLibrary::Round(TopLeft.x + Width * 0.5f);
        const FUIColors& Colors = GetStyle().Colors;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(X, TopLeft.y), ImVec2(X, TopLeft.y + Height), LUIImGuiLibrary::ToU32(bActive ? Colors.Accent : Colors.Line), Scaled(2.0f));
    }
    return ImGui::IsItemDeactivated();
}

bool LUILibrary::SelectableRow(FStringView Id, bool bSelected, float Height, FUISite Site)
{
    const FUIRecordScope Record("Row", Id, "RowAlt, Hover, Accent, CellPadding, RowHeight", Site);
    // The highlight covers the whole row, while the content stays in the middle
    const ImVec2 Start = ImGui::GetCursorPos();
    float RowHeight = Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight) - ImGui::GetStyle().CellPadding.y * 2.0f;
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable(); Table != nullptr && Height <= 0.0f)
    {
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Table->RowPosY1 + Table->RowCellPaddingY));
        RowHeight = Table->RowMinHeight - Table->RowCellPaddingY * 2.0f;

        // A selectable sits lower by the line's text offset, so the row's own top is used
        ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    }
    const FString Label = FString::Format("##{}", Id);
    const ImGuiSelectableFlags Flags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick;

    // In a table, the selectable only takes clicks
    const bool bInTable = ImGui::GetCurrentTable() != nullptr;
    if (bInTable)
    {
        ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(0, 0, 0, 0));
    }
    const bool bClicked = ImGui::Selectable(Label.GetCStr(), bSelected, Flags, ImVec2(0.0f, RowHeight));
    if (bInTable)
    {
        ImGui::PopStyleColor(3);
        const ImGuiCol State = ImGui::IsItemActive() ? ImGuiCol_HeaderActive : (ImGui::IsItemHovered() ? ImGuiCol_HeaderHovered : (bSelected ? ImGuiCol_Header : ImGuiCol_COUNT));
        if (State != ImGuiCol_COUNT)
        {
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, ImGui::GetColorU32(State));
            WUIRowGutterWidget::Paint(ImGui::GetColorU32(State));
        }
    }
    ImGui::SetCursorPos(Start);
    ImGui::AlignTextToFramePadding();
    return bClicked;
}

void LUILibrary::EndTable()
{
    ImGui::EndTable();
    EndRecordedContainer();
}

bool LUILibrary::WasDoubleClicked()
{
    return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

bool LUILibrary::IsHovered()
{
    return ImGui::IsItemHovered();
}

bool LUILibrary::IsHeld()
{
    return ImGui::IsItemActive();
}

bool LUILibrary::BeginProperties(FStringView Id, FUISite Site)
{
    const FString Name(Id);
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX;
    if (!ImGui::BeginTable(Name.GetCStr(), 2, Flags))
    {
        return false;
    }
    const FVector2 Start = LUIImGuiLibrary::FromVec2(ImGui::GetCursorScreenPos());
    BeginRecordedContainer("Properties", Id, "RowAlt, LineSoft, CellPadding", Site, Start, Start);
    ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.42f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.58f);
    return true;
}

void LUILibrary::Property(FStringView Label, FUISite Site)
{
    const FUIRecordScope Record("Property", Label, "TextMuted, RowAlt, CellPadding", Site);
    TableRow();
    TableColumn();
    Text(Label, EUITone::Muted);
    TableColumn();
    ImGui::SetNextItemWidth(LUIImGuiLibrary::FillWidth);
}

void LUILibrary::MarkRowChanged()
{
    // Places the mark at a fixed distance over the row's left edge in any row
    ImGuiWindow* const Panel = WUIRowGutterWidget::FindPanel(ImGui::GetCurrentWindow());
    const ImGuiTable* const RowTable = ImGui::GetCurrentTable();
    const float Edge = RowTable != nullptr ? WUIRowGutterWidget::GetRowLeft(*RowTable, *Panel) : Panel->Rect().Min.x;
    const float Center = Edge + Scaled(5.0f);
    // In a table, the middle of the row; elsewhere, the middle of this frame-high line
    const float Middle = RowTable != nullptr ? RowTable->RowPosY1 + RowTable->RowMinHeight * 0.5f : ImGui::GetCursorScreenPos().y + ImGui::GetFrameHeight() * 0.5f;

    // Only as high as the table shows: when nothing else is in the column, all columns of the table are clipped like the mark
    const float Top = RowTable != nullptr ? RowTable->BgClipRect.Min.y : Panel->Rect().Min.y;
    const float Bottom = RowTable != nullptr ? RowTable->BgClipRect.Max.y : Panel->Rect().Max.y;
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->PushClipRect(ImVec2(Panel->Rect().Min.x, Top), ImVec2(Panel->Rect().Max.x, Bottom), false);
    DrawList->AddCircleFilled(ImVec2(Center, Middle), Scaled(2.5f), LUIImGuiLibrary::ToU32(GetStyle().Colors.Accent));
    DrawList->PopClipRect();
}

void LUILibrary::Property(FStringView Label, bool bChanged, FUISite Site)
{
    const FUIRecordScope Record("Property", Label, "TextMuted, RowAlt, CellPadding", Site);
    TableRow();
    TableColumn();
    if (bChanged)
    {
        MarkRowChanged();
    }
    Text(Label, bChanged ? EUITone::Normal : EUITone::Muted);
    TableColumn();
    ImGui::SetNextItemWidth(LUIImGuiLibrary::FillWidth);
}

bool LUILibrary::WasBackgroundRightClicked()
{
    return WasRightClicked(ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered());
}

bool LUILibrary::WasRightClicked()
{
    return WasRightClicked(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem));
}

bool LUILibrary::WasRightClicked(bool bHovered)
{
    // A drag of a few pixels still counts as a click; a longer one pans or orbits instead
    const float Limit = ImGui::GetIO().MouseDragThreshold;
    return bHovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right)
        && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < Limit * Limit;
}

void LUILibrary::EndProperties()
{
    ImGui::EndTable();
    EndRecordedContainer();
}
