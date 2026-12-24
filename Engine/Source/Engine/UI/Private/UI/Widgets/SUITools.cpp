#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/FUIRecordScope.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIGlyphs.h"
#include "UI/Widgets/SUIScopes.h"

#include <imgui.h>

/** The side of a panel's tool and of the icon in it, in pixels at the normal size */
static constexpr float PanelTool = 34.0f;
static constexpr float PanelIcon = 20.0f;

/** The side of the icon on a bar */
static constexpr float BarIcon = 16.0f;

int32 SUI::Tools(FStringView Id, TArrayView<const FUITool> Shown, bool bOnBar, FUISite Site)
{
    const FUIRecordScope Record("Tools", Id, "Accent, Hover, TextMuted, TextFaint, Rounding", Site);
    const FUIColors& Colors = GetStyle().Colors;
    const float Side = bOnBar ? ImGui::GetFrameHeight() : Scaled(PanelTool);
    const float Gap = Scaled(bOnBar ? 2.0f : 4.0f);
    const float Right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    int32 Pressed = IndexNone;
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Gap, Gap));
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        // As many in a row as fit
        if (Index > 0 && (bOnBar || ImGui::GetItemRectMax().x + Gap + Side <= Right))
        {
            ImGui::SameLine();
        }
        const FUITool& Tool = Shown[Index];
        ImGui::BeginDisabled(!Tool.bEnabled);
        ImGui::PushID(Index);
        if (ImGui::InvisibleButton("Tool", ImVec2(Side, Side)))
        {
            Pressed = Index;
        }
        ImGui::PopID();
        const ImVec2 Min = ImGui::GetItemRectMin();
        const ImVec2 Max = ImGui::GetItemRectMax();
        const bool bHovered = ImGui::IsItemHovered();
        ImDrawList& DrawList = *ImGui::GetWindowDrawList();
        const float Rounding = ImGui::GetStyle().FrameRounding;
        if (Tool.bOn)
        {
            DrawList.AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.Accent.WithAlpha(56)), Rounding);
        }
        else if (bHovered || !bOnBar)
        {
            DrawList.AddRectFilled(Min, Max, FUIImGui::ToU32(bHovered ? Colors.Hover : Colors.Field), Rounding);
        }
        const FColor Color = !Tool.bEnabled ? Colors.TextFaint
            : Tool.bOn                      ? Colors.Accent
            : bHovered || !bOnBar           ? Colors.Text
                                            : Colors.TextMuted;
        const ImU32 Ink = ImGui::GetColorU32(FUIImGui::ToVec4(Color));
        const ImVec2 Middle((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f);
        SUIGlyphs::DrawIcon(DrawList, Middle, Tool.Icon, Scaled(bOnBar ? BarIcon : PanelIcon), Ink);
        ImGui::EndDisabled();
        SUI::Tooltip(FString::Format("{}\n{}", Tool.Name, Tool.Description));
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return Pressed;
}
