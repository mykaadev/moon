#include "UI/Widgets/SUIPainter.h"

#include "UI/Library/FUIImGui.h"

#include <imgui.h>

#include <cfloat>

SUIPainter::SUIPainter(FVector2 InOrigin, FVector2 InSize, EUIPainterLayer Layer)
    : Origin(InOrigin), Size(InSize)
{
    const ImGuiIO& Io = ImGui::GetIO();
    const bool bBehind = Layer == EUIPainterLayer::BehindPanels;
    DrawList = bBehind ? ImGui::GetBackgroundDrawList() : ImGui::GetWindowDrawList();
    DrawList->PushClipRect(FUIImGui::ToVec2(Origin), FUIImGui::ToVec2(Origin + Size), true);

    // Behind the panels, the mouse is the game's when no panel wants it
    const FVector2 Mouse = FUIImGui::FromVec2(Io.MousePos);
    const bool bInside = Mouse.X >= Origin.X && Mouse.Y >= Origin.Y && Mouse.X < Origin.X + Size.X && Mouse.Y < Origin.Y + Size.Y;
    const bool bFree = bBehind ? !Io.WantCaptureMouse : ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    bHovered = bInside && bFree;
    bClicked = bHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    bMouseMoved = bHovered && (Io.MouseDelta.x != 0.0f || Io.MouseDelta.y != 0.0f);
}

SUIPainter::~SUIPainter()
{
    DrawList->PopClipRect();
}

FVector2 SUIPainter::GetMousePosition() const
{
    return FUIImGui::FromVec2(ImGui::GetIO().MousePos) - Origin;
}

void SUIPainter::FillRect(FVector2 Position, FVector2 RectSize, FColor Color) const
{
    DrawList->AddRectFilled(FUIImGui::ToVec2(Origin + Position), FUIImGui::ToVec2(Origin + Position + RectSize), FUIImGui::ToU32(Color));
}

void SUIPainter::Line(FVector2 From, FVector2 To, FColor Color, float Thickness) const
{
    DrawList->AddLine(FUIImGui::ToVec2(Origin + From), FUIImGui::ToVec2(Origin + To), FUIImGui::ToU32(Color), Thickness);
}

void SUIPainter::Image(uint64 TextureId, FVector2 Center, FVector2 ImageSize, float Angle, FColor Tint) const
{
    // The corners turned about the center; screen y points down, so a counterclockwise turn uses -sin
    const float Cos = FMath::Cos(Angle);
    const float Sin = FMath::Sin(Angle);
    const auto Corner = [&](float X, float Y)
    {
        const FVector2 Local{X * ImageSize.X * 0.5f, Y * ImageSize.Y * 0.5f};
        return FUIImGui::ToVec2(Origin + Center + FVector2{Local.X * Cos + Local.Y * Sin, -Local.X * Sin + Local.Y * Cos});
    };
    DrawList->AddImageQuad(ImTextureRef(static_cast<ImTextureID>(TextureId)), Corner(-1.0f, -1.0f), Corner(1.0f, -1.0f), Corner(1.0f, 1.0f), Corner(-1.0f, 1.0f), {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}, FUIImGui::ToU32(Tint));
}

void SUIPainter::Text(FUIFont Font, float FontSize, FVector2 Position, FStringView Text, FColor Color) const
{
    if (Font.IsValid())
    {
        DrawList->AddText(Font.Font, FontSize, FUIImGui::ToVec2(Origin + Position), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text));
    }
}

FVector2 SUIPainter::MeasureText(FUIFont Font, float FontSize, FStringView Text)
{
    if (!Font.IsValid())
    {
        return {};
    }
    return FUIImGui::FromVec2(Font.Font->CalcTextSizeA(FontSize, FLT_MAX, 0.0f, FUIImGui::Begin(Text), FUIImGui::End(Text)));
}
