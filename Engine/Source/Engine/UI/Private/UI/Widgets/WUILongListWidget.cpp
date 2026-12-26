#include "UI/Widgets/WUILongListWidget.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"

#include <imgui_internal.h>

bool WUILongListWidget::SkipRow(float Height)
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float Top = Window->DC.CursorPos.y;
    if (LUIImGuiLibrary::IsRowNeeded(Top, Top + Height, Window->ClipRect))
    {
        return false;
    }
    ImGui::Dummy(ImVec2(0.0f, Height));
    return true;
}

bool WUILongListWidget::SkipMenuItem()
{
    return SkipRow(LUIDrawLibrary::GetMenuRowHeight());
}

void WUILongListWidget::FindRows(float Height, int32& OutFirst, int32& OutCount)
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float Top = Window->DC.CursorPos.y;
    OutFirst = LMathLibrary::Max(0, static_cast<int32>(LMathLibrary::Floor((Window->ClipRect.Min.y - Top) / Height)));
    const int32 Last = static_cast<int32>(LMathLibrary::Floor((Window->ClipRect.Max.y - Top) / Height));
    OutCount = LMathLibrary::Max(0, Last + 1 - OutFirst);
}

void WUILongListWidget::LeaveRows(int32 Count, float Height)
{
    if (Count > 0)
    {
        ImGui::Dummy(ImVec2(0.0f, static_cast<float>(Count) * Height - ImGui::GetStyle().ItemSpacing.y));
    }
}

void WUILongListWidget::FindTableRows(int32 Count, int32 Shown, int32& OutFirst, int32& OutCount)
{
    ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table->IsInsideRow)
    {
        ImGui::TableEndRow(Table);
    }
    const float Height = LUIDrawLibrary::GetTableRowHeight();
    const float Top = Table->RowPosY2;
    if (Shown != IndexNone)
    {
        // The row above is in it too, as the header that stays in view covers one row
        const float Row = Top + static_cast<float>(Shown) * Height;
        ImGui::ScrollToRect(Table->InnerWindow, ImRect(Table->InnerClipRect.Min.x, Row - Height, Table->InnerClipRect.Max.x, Row + Height), ImGuiScrollFlags_KeepVisibleEdgeY);
    }
    OutFirst = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor((Table->InnerClipRect.Min.y - Top) / Height)), 0, Count);
    const int32 End = static_cast<int32>(LMathLibrary::Floor((Table->InnerClipRect.Max.y - Top) / Height)) + 1;
    OutCount = LMathLibrary::Clamp(End, OutFirst, Count) - OutFirst;
}

void WUILongListWidget::LeaveTableRows(int32 Count)
{
    if (Count <= 0)
    {
        return;
    }

    // What a table does for a row, so that the stripes and the scroll bar stay right
    ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table->IsInsideRow)
    {
        ImGui::TableEndRow(Table);
    }
    Table->CurrentRow += Count;
    Table->RowBgColorCounter += Count;
    Table->RowPosY2 += static_cast<float>(Count) * LUIDrawLibrary::GetTableRowHeight();
    ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    Layout.CursorPos.y = Table->RowPosY2;
    Layout.CursorMaxPos.y = LMathLibrary::Max(Layout.CursorMaxPos.y, Table->RowPosY2);
}

void WUILongListWidget::KeepWidth(float& InOutWidth)
{
    ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    const float LetterSize = ImGui::GetFontSize();
    InOutWidth = LMathLibrary::Max(InOutWidth, LMathLibrary::Floor(Layout.CursorMaxPos.x - Layout.CursorStartPos.x) / LetterSize);
    Layout.CursorMaxPos.x = LMathLibrary::Max(Layout.CursorMaxPos.x, Layout.CursorStartPos.x + LMathLibrary::Round(InOutWidth * LetterSize));
}
