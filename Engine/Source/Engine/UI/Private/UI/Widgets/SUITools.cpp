#include "UI/Library/FUIDrawings.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/FUIRecordScope.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIGlyphs.h"
#include "UI/Widgets/SUIScopes.h"

#include <imgui.h>

/** The side of a panel's tool and of the drawing in it, in pixels at the normal size */
static constexpr float PanelTool = 34.0f;
static constexpr float PanelDrawing = 20.0f;

/** The side of the drawing on a bar, and how wide the lines are on the square that drawings are made on */
static constexpr float BarDrawing = 16.0f;
static constexpr float LineWidth = 2.0f;

/** Draws the lines of Drawing in Color, Side pixels wide around Middle */
static void DrawLines(FStringView Drawing, ImVec2 Middle, float Side, ImU32 Color)
{
    const TResult<TArray<TArray<FVector2>>> Lines = FUIDrawings::Read(Drawing);
    if (Lines.IsError())
    {
        return;
    }
    ImDrawList& DrawList = *ImGui::GetWindowDrawList();
    const float Scale = Side / FUIDrawings::Size;
    const float Width = LineWidth * Scale;
    const ImVec2 Corner(FMath::Round(Middle.x - Side * 0.5f), FMath::Round(Middle.y - Side * 0.5f));
    TArray<ImVec2> Points;
    for (const TArray<FVector2>& Line : *Lines)
    {
        Points.Clear();
        for (const FVector2& Place : Line)
        {
            Points.Add(ImVec2(Corner.x + Place.X * Scale, Corner.y + Place.Y * Scale));
        }
        const bool bAround = Line.Num() > 2 && Line[0] == Line.Last();
        DrawList.AddPolyline(Points.GetData(), Points.Num() - (bAround ? 1 : 0), Color,
            bAround ? ImDrawFlags_Closed : ImDrawFlags_None, Width);
        if (!bAround)
        {
            // Round ends, as the font's icons have
            DrawList.AddCircleFilled(Points[0], Width * 0.5f, Color);
            DrawList.AddCircleFilled(Points.Last(), Width * 0.5f, Color);
        }
    }
}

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
        if (Tool.Drawing.IsEmpty())
        {
            const SUIFontScope Font(bOnBar ? EUIFont::Text : EUIFont::Title);
            SUIGlyphs::DrawCentered(DrawList, Middle, IconText(Tool.Icon), Ink);
        }
        else
        {
            DrawLines(Tool.Drawing, Middle, Scaled(bOnBar ? BarDrawing : PanelDrawing), Ink);
        }
        ImGui::EndDisabled();
        SUI::Tooltip(FString::Format("{}\n{}", Tool.Name, Tool.Description));
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return Pressed;
}
