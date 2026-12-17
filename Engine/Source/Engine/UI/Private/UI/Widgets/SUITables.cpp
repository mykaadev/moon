#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/FUIRecordScope.h"

#include <imgui_internal.h>

bool SUI::BeginTable(FStringView Id, TArrayView<const FUIColumn> Columns, float Height, bool bShowHeader, FUISite Site)
{
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX;
    const FString Name(Id);
    const ImVec2 OuterSize(0.0f, Height > 0.0f ? Height : FUIImGui::FillWidth);
    if (!ImGui::BeginTable(Name.GetCStr(), Columns.Num(), Flags, OuterSize))
    {
        return false;
    }
    const ImRect Box = ImGui::GetCurrentTable()->OuterRect;
    BeginRecordedContainer("Table", Id, "RowAlt, LineSoft, Section, CellPadding", Site, FUIImGui::FromVec2(Box.Min), FUIImGui::FromVec2(Box.Max));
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
        ImGui::TableSetupScrollFreeze(0, 1);
        const SUIFontScope Scope(EUIFont::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextFaint));
        ImGui::TableHeadersRow();
        ImGui::PopStyleColor();
    }
    return true;
}

float SUI::GetTableHeight(int32 Rows, bool bShowHeader)
{
    const ImGuiStyle& ImStyle = ImGui::GetStyle();
    const float Row = FMath::Max(Scaled(GetStyle().Metrics.RowHeight), ImGui::GetFrameHeight() + ImStyle.CellPadding.y * 2.0f);
    const float Header = bShowHeader ? ImGui::GetTextLineHeight() + ImStyle.CellPadding.y * 2.0f : 0.0f;
    return Row * static_cast<float>(FMath::Max(Rows, 1)) + Header + Scaled(4.0f);
}

// The part of a table row left of the table, in the panel's margin: the column of the changed
// mark. It takes the row's color, so the mark sits on the row like the rest of its content
class SUIRowGutter final
{
public: // Functions
    SUIRowGutter() = delete;

    /** The panel that Window's widgets sit in: Window itself, or the nearest window above it that is a top or docked
        window, or a sub-panel with its own padding or border. Plain regions, such as a table's scrolling area, belong
        to the panel around them */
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

    /** The left edge of the rows in the current table: the panel's edge when the table starts in the panel's margin,
        or the table's own edge when other content lies to its left */
    [[nodiscard]] static float GetRowLeft(const ImGuiTable& Table, const ImGuiWindow& Panel)
    {
        const float Edge = Panel.Rect().Min.x;
        return Table.OuterRect.Min.x - Edge <= Panel.WindowPadding.x + SUI::Scaled(2.0f) ? Edge : Table.OuterRect.Min.x;
    }

    /** Fills the current row from the panel's edge to the table with Color, so the row's color reaches the edge; nothing outside a table, or for a transparent color */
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

void SUI::TableRow(float Height)
{
    // Tall enough for a field and the cell padding above and below it, so a row never grows and its middle is exact
    // The space above and below a field is whole pixels, the same on both sides, so the middle falls on a pixel
    const float Frame = ImGui::GetFrameHeight();
    const float Wanted = FMath::Max(Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight), Frame + ImGui::GetStyle().CellPadding.y * 2.0f);
    const float Space = FMath::Ceil((Wanted - Frame) * 0.5f);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, Frame + Space * 2.0f);

    // The stripe reaches into the gutter, as the table draws it on the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table != nullptr && (Table->Flags & ImGuiTableFlags_RowBg) != 0)
    {
        SUIRowGutter::Paint(ImGui::GetColorU32((Table->RowBgColorCounter & 1) != 0 ? ImGuiCol_TableRowBgAlt : ImGuiCol_TableRowBg));
    }
}

void SUI::TableColumn()
{
    // The content sits in the middle of the row: a field or a button fills the frame height there, and text lines up with it
    ImGui::TableNextColumn();
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable())
    {
        const float Top = Table->RowPosY1 + FMath::Max(0.0f, FMath::Round((Table->RowMinHeight - ImGui::GetFrameHeight()) * 0.5f));
        const float Left = ImGui::GetCursorScreenPos().x;
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));

        // An item of no size claims the spot, so a cell may stay empty; the content then starts at the same place
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));
    }
    ImGui::AlignTextToFramePadding();
}

void SUI::IndentGuides(int32 Depth, float Step)
{
    // One line per level, in the middle of the level's step, the full height of the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table == nullptr || Depth <= 0)
    {
        return;
    }
    const float Left = ImGui::GetCursorScreenPos().x;
    const ImU32 Color = FUIImGui::ToU32(GetStyle().Colors.Line);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    for (int32 Level = 0; Level < Depth; ++Level)
    {
        const float X = FMath::Round(Left + Scaled(Step) * (static_cast<float>(Level) + 0.5f));
        DrawList->AddLine(ImVec2(X + 0.5f, Table->RowPosY1), ImVec2(X + 0.5f, Table->RowPosY1 + Table->RowMinHeight), Color, 1.0f);
    }
}

bool SUI::Splitter(FStringView Id, float& Size, float Min, float Max, float Height, bool bShrinksRight)
{
    // A grip as wide as the gap between the areas; the line in it shows on hover and while dragged
    const float Width = ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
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
        Size = FMath::Clamp(Size + (bShrinksRight ? -Moved : Moved), Min, FMath::Max(Min, Max));
    }
    if (bActive || bHovered)
    {
        const ImVec2 TopLeft = ImGui::GetItemRectMin();
        const float X = FMath::Round(TopLeft.x + Width * 0.5f);
        const FUIColors& Colors = GetStyle().Colors;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(X, TopLeft.y), ImVec2(X, TopLeft.y + Height), FUIImGui::ToU32(bActive ? Colors.Accent : Colors.Line), Scaled(2.0f));
    }
    return ImGui::IsItemDeactivated();
}

bool SUI::SelectableRow(FStringView Id, bool bSelected, float Height, FUISite Site)
{
    const FUIRecordScope Record("Row", Id, "RowAlt, Hover, Accent, CellPadding, RowHeight", Site);
    // The highlight covers the whole row, from its top padding, while the content after it stays in the middle
    const ImVec2 Start = ImGui::GetCursorPos();
    float RowHeight = Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight) - ImGui::GetStyle().CellPadding.y * 2.0f;
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable(); Table != nullptr && Height <= 0.0f)
    {
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Table->RowPosY1 + Table->RowCellPaddingY));
        RowHeight = Table->RowMinHeight - Table->RowCellPaddingY * 2.0f;

        // A selectable sits lower by the line's text offset; the row's own top is where it belongs, or the row grows
        ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    }
    const FString Label = FString::Format("##{}", Id);
    const ImGuiSelectableFlags Flags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick;

    // In a table, the selectable only takes the clicks: the row's background shows its state, over the whole row and its gutter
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
            SUIRowGutter::Paint(ImGui::GetColorU32(State));
        }
    }
    ImGui::SetCursorPos(Start);
    ImGui::AlignTextToFramePadding();
    return bClicked;
}

void SUI::EndTable()
{
    ImGui::EndTable();
    EndRecordedContainer();
}

bool SUI::WasDoubleClicked()
{
    return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

bool SUI::IsHovered()
{
    return ImGui::IsItemHovered();
}

bool SUI::BeginProperties(FStringView Id, FUISite Site)
{
    const FString Name(Id);
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX;
    if (!ImGui::BeginTable(Name.GetCStr(), 2, Flags))
    {
        return false;
    }
    const FVector2 Start = FUIImGui::FromVec2(ImGui::GetCursorScreenPos());
    BeginRecordedContainer("Properties", Id, "RowAlt, LineSoft, CellPadding", Site, Start, Start);
    ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.42f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.58f);
    return true;
}

void SUI::Property(FStringView Label, FUISite Site)
{
    const FUIRecordScope Record("Property", Label, "TextMuted, RowAlt, CellPadding", Site);
    TableRow();
    TableColumn();
    Text(Label, EUITone::Muted);
    TableColumn();
    ImGui::SetNextItemWidth(FUIImGui::FillWidth);
}

void SUI::MarkRowChanged()
{
    // Over the row's left edge, always the same distance from it, whether the row is in the panel itself, in a
    // table, or in a list inside the panel: every mark lines up, and none takes space of its own
    ImGuiWindow* const Panel = SUIRowGutter::FindPanel(ImGui::GetCurrentWindow());
    const ImGuiTable* const RowTable = ImGui::GetCurrentTable();
    const float Edge = RowTable != nullptr ? SUIRowGutter::GetRowLeft(*RowTable, *Panel) : Panel->Rect().Min.x;
    const float Center = Edge + Scaled(5.0f);
    // In a table, the middle of the row; elsewhere, the middle of the frame-high line that starts here
    const float Middle = RowTable != nullptr ? RowTable->RowPosY1 + RowTable->RowMinHeight * 0.5f : ImGui::GetCursorScreenPos().y + ImGui::GetFrameHeight() * 0.5f;
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->PushClipRect(Panel->Rect().Min, Panel->Rect().Max, false);
    DrawList->AddCircleFilled(ImVec2(Center, Middle), Scaled(2.5f), FUIImGui::ToU32(GetStyle().Colors.Accent));
    DrawList->PopClipRect();
}

void SUI::Property(FStringView Label, bool bChanged, FUISite Site)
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
    ImGui::SetNextItemWidth(FUIImGui::FillWidth);
}

bool SUI::WasBackgroundRightClicked()
{
    return WasRightClicked(ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered());
}

bool SUI::WasRightClicked()
{
    return WasRightClicked(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem));
}

bool SUI::WasRightClicked(bool bHovered)
{
    // A drag of a few pixels still counts as a click; a longer one pans or orbits instead
    const float Limit = ImGui::GetIO().MouseDragThreshold;
    return bHovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right)
        && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < Limit * Limit;
}

void SUI::EndProperties()
{
    ImGui::EndTable();
    EndRecordedContainer();
}
