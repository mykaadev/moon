#include "UI/Widgets/SUILongList.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/SUIDraw.h"

#include <imgui_internal.h>

bool SUILongList::SkipRow(float Height)
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float Top = Window->DC.CursorPos.y;
    if (FUIImGui::IsRowNeeded(Top, Top + Height, Window->ClipRect))
    {
        return false;
    }
    ImGui::Dummy(ImVec2(0.0f, Height));
    return true;
}

bool SUILongList::SkipMenuItem()
{
    return SkipRow(SUIDraw::GetMenuRowHeight());
}

void SUILongList::FindRows(float Height, int32& OutFirst, int32& OutCount)
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float Top = Window->DC.CursorPos.y;
    OutFirst = FMath::Max(0, static_cast<int32>(FMath::Floor((Window->ClipRect.Min.y - Top) / Height)));
    const int32 Last = static_cast<int32>(FMath::Floor((Window->ClipRect.Max.y - Top) / Height));
    OutCount = FMath::Max(0, Last + 1 - OutFirst);
}

void SUILongList::LeaveRows(int32 Count, float Height)
{
    if (Count > 0)
    {
        ImGui::Dummy(ImVec2(0.0f, static_cast<float>(Count) * Height - ImGui::GetStyle().ItemSpacing.y));
    }
}

void SUILongList::KeepWidth(float& InOutWidth)
{
    ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    const float LetterSize = ImGui::GetFontSize();
    InOutWidth = FMath::Max(InOutWidth, FMath::Floor(Layout.CursorMaxPos.x - Layout.CursorStartPos.x) / LetterSize);
    Layout.CursorMaxPos.x = FMath::Max(Layout.CursorMaxPos.x, Layout.CursorStartPos.x + FMath::Round(InOutWidth * LetterSize));
}
