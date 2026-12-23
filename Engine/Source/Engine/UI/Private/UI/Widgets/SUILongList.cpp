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
