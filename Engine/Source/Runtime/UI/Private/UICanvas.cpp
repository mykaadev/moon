#include "UI/UICanvas.h"

#include "UIImGui.h"

FUICanvas::FUICanvas(FStringView Id, FVector2 InSize)
    : Size(FMath::Max(InSize.X, 1.0f), FMath::Max(InSize.Y, 1.0f))
{
    Origin = FUIImGui::FromVec2(ImGui::GetCursorScreenPos());
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::InvisibleButton("##Canvas", FUIImGui::ToVec2(Size));
    ImGui::PopID();
    bHovered = ImGui::IsItemHovered();
    bClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    ImGui::PushClipRect(FUIImGui::ToVec2(Origin), FUIImGui::ToVec2(Origin + Size), true);
}

FUICanvas::~FUICanvas()
{
    ImGui::PopClipRect();
}

FVector2 FUICanvas::GetMousePosition() const
{
    return FUIImGui::FromVec2(ImGui::GetMousePos()) - Origin;
}

void FUICanvas::FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRectFilled(FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max), FUIImGui::ToU32(Color), Rounding);
}

void FUICanvas::StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRect(FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max), FUIImGui::ToU32(Color), Rounding, ImDrawFlags_None, Thickness);
}

void FUICanvas::Line(FVector2 From, FVector2 To, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddLine(FUIImGui::ToVec2(Origin + From), FUIImGui::ToVec2(Origin + To), FUIImGui::ToU32(Color), Thickness);
}

void FUICanvas::DashedLine(FVector2 From, FVector2 To, FColor Color, float Dash, float Gap) const
{
    const FVector2 Delta = To - From;
    const float Length = Delta.Length();
    if (Length <= 0.0f || Dash <= 0.0f)
    {
        return;
    }
    const FVector2 Direction = Delta / Length;
    for (float Start = 0.0f; Start < Length; Start += Dash + FMath::Max(Gap, 0.0f))
    {
        const float End = FMath::Min(Start + Dash, Length);
        Line(From + Direction * Start, From + Direction * End, Color);
    }
}

void FUICanvas::FillCircle(FVector2 Center, float Radius, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddCircleFilled(FUIImGui::ToVec2(Origin + Center), Radius, FUIImGui::ToU32(Color));
}

void FUICanvas::StrokeCircle(FVector2 Center, float Radius, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddCircle(FUIImGui::ToVec2(Origin + Center), Radius, FUIImGui::ToU32(Color), 0, Thickness);
}

void FUICanvas::Text(FVector2 Position, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(FUIImGui::ToVec2(Origin + Position), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text));
}

float FUICanvas::TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), FUIImGui::ToVec2(Origin + Position), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text), Width);
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text), false, Width).y;
}

void FUICanvas::TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const
{
    const ImVec4 Clip(Origin.X + Min.X, Origin.Y + Min.Y, Origin.X + Max.X, Origin.Y + Max.Y);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), FUIImGui::ToVec2(Origin + Min), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text), 0.0f, &Clip);
}
