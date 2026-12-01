#include "UI/UICanvas.h"

#include "UI/UI.h"
#include "UIImGui.h"

SUICanvas::SUICanvas(FStringView Id, FVector2 InSize)
    : Size(FMath::Max(InSize.X, 1.0f), FMath::Max(InSize.Y, 1.0f))
{
    Origin = SUIImGui::FromVec2(ImGui::GetCursorScreenPos());
    ImGui::PushID(SUIImGui::Begin(Id), SUIImGui::End(Id));
    // Any button can press the canvas, so it can be dragged with the right or middle button too
    ImGui::InvisibleButton("##Canvas", SUIImGui::ToVec2(Size), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    ImGui::PopID();
    bHovered = ImGui::IsItemHovered();
    bClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    bActive = ImGui::IsItemActive();
    bDoubleClicked = bHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    bRightClicked = SUI::WasRightClicked();
    ImGui::PushClipRect(SUIImGui::ToVec2(Origin), SUIImGui::ToVec2(Origin + Size), true);
}

SUICanvas::~SUICanvas()
{
    ImGui::PopClipRect();
}

bool SUICanvas::IsDragging(EUIMouseButton Button) const
{
    const ImGuiMouseButton ImGuiButton = Button == EUIMouseButton::Left ? ImGuiMouseButton_Left : (Button == EUIMouseButton::Right ? ImGuiMouseButton_Right : ImGuiMouseButton_Middle);
    return bActive && ImGui::IsMouseDown(ImGuiButton);
}

FVector2 SUICanvas::GetMouseDelta() const
{
    return SUIImGui::FromVec2(ImGui::GetIO().MouseDelta);
}

float SUICanvas::GetWheel() const
{
    return bHovered ? ImGui::GetIO().MouseWheel : 0.0f;
}

void SUICanvas::Image(uint64 TextureId, FVector2 Min, FVector2 Max) const
{
    ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(TextureId)), SUIImGui::ToVec2(Origin + Min), SUIImGui::ToVec2(Origin + Max));
}

FVector2 SUICanvas::GetMousePosition() const
{
    return SUIImGui::FromVec2(ImGui::GetMousePos()) - Origin;
}

void SUICanvas::FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRectFilled(SUIImGui::ToVec2(Origin + Min), SUIImGui::ToVec2(Origin + Max), SUIImGui::ToU32(Color), Rounding);
}

void SUICanvas::StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRect(SUIImGui::ToVec2(Origin + Min), SUIImGui::ToVec2(Origin + Max), SUIImGui::ToU32(Color), Rounding, ImDrawFlags_None, Thickness);
}

void SUICanvas::Line(FVector2 From, FVector2 To, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddLine(SUIImGui::ToVec2(Origin + From), SUIImGui::ToVec2(Origin + To), SUIImGui::ToU32(Color), Thickness);
}

void SUICanvas::DashedLine(FVector2 From, FVector2 To, FColor Color, float Dash, float Gap) const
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

void SUICanvas::FillCircle(FVector2 Center, float Radius, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddCircleFilled(SUIImGui::ToVec2(Origin + Center), Radius, SUIImGui::ToU32(Color));
}

void SUICanvas::StrokeCircle(FVector2 Center, float Radius, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddCircle(SUIImGui::ToVec2(Origin + Center), Radius, SUIImGui::ToU32(Color), 0, Thickness);
}

void SUICanvas::Text(FVector2 Position, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(SUIImGui::ToVec2(Origin + Position), SUIImGui::ToU32(Color), SUIImGui::Begin(Text), SUIImGui::End(Text));
}

float SUICanvas::TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), SUIImGui::ToVec2(Origin + Position), SUIImGui::ToU32(Color), SUIImGui::Begin(Text), SUIImGui::End(Text), Width);
    return ImGui::CalcTextSize(SUIImGui::Begin(Text), SUIImGui::End(Text), false, Width).y;
}

void SUICanvas::TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const
{
    const ImVec4 Clip(Origin.X + Min.X, Origin.Y + Min.Y, Origin.X + Max.X, Origin.Y + Max.Y);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), SUIImGui::ToVec2(Origin + Min), SUIImGui::ToU32(Color), SUIImGui::Begin(Text), SUIImGui::End(Text), 0.0f, &Clip);
}
