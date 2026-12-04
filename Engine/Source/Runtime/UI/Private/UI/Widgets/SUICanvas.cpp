#include "UI/Widgets/SUICanvas.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

#include <cfloat>

SUICanvas::SUICanvas(FStringView Id, FVector2 InSize)
    : Size(FMath::Max(InSize.X, 1.0f), FMath::Max(InSize.Y, 1.0f))
{
    Origin = FUIImGui::FromVec2(ImGui::GetCursorScreenPos());
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    // Any button can press the canvas, so it can be dragged with the right or middle button too
    ImGui::InvisibleButton("##Canvas", FUIImGui::ToVec2(Size), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    WidgetId = ImGui::GetItemID();
    ImGui::PopID();
    bHovered = ImGui::IsItemHovered();
    bClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    bActive = ImGui::IsItemActive();
    bDoubleClicked = bHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    bRightClicked = SUI::WasRightClicked();
    bPressed = bHovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle));
    ImGui::PushClipRect(FUIImGui::ToVec2(Origin), FUIImGui::ToVec2(Origin + Size), true);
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
    return FUIImGui::FromVec2(ImGui::GetIO().MouseDelta);
}

float SUICanvas::GetWheel() const
{
    return bHovered ? ImGui::GetIO().MouseWheel : 0.0f;
}

void SUICanvas::Image(uint64 TextureId, FVector2 Min, FVector2 Max) const
{
    ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(TextureId)), FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max));
}

void SUICanvas::ImagePart(uint64 TextureId, FVector2 Min, FVector2 Max, FVector2 UvMin, FVector2 UvMax, FColor Tint) const
{
    ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(TextureId)), FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max), FUIImGui::ToVec2(UvMin), FUIImGui::ToVec2(UvMax), FUIImGui::ToU32(Tint));
}

void SUICanvas::Icon(EUIIcon Icon, FVector2 Center, float Height, FColor Color) const
{
    // The font with the icons merged into it, at the size asked, the glyph's box centered
    const FString Glyph = SUI::IconText(Icon);
    ImFont* const IconFont = ImGui::GetFont();
    const ImVec2 Measured = IconFont->CalcTextSizeA(Height, FLT_MAX, 0.0f, Glyph.GetCStr());
    ImGui::GetWindowDrawList()->AddText(IconFont, Height, ImVec2(Origin.X + Center.X - Measured.x * 0.5f, Origin.Y + Center.Y - Measured.y * 0.5f), FUIImGui::ToU32(Color), Glyph.GetCStr());
}

FUIDrop SUICanvas::GetDrop(FStringView Type, bool bHideDragPicture) const
{
    // A drop target over the whole canvas, which takes the payload before it is let go, to show it is welcome
    FUIDrop Drop;
    if (!ImGui::BeginDragDropTargetCustom(ImRect(FUIImGui::ToVec2(Origin), FUIImGui::ToVec2(Origin + Size)), WidgetId))
    {
        return Drop;
    }
    const FString TypeText(Type);
    if (const ImGuiPayload* const Payload = ImGui::AcceptDragDropPayload(TypeText.GetCStr(), ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect | (bHideDragPicture ? ImGuiDragDropFlags_AcceptNoPreviewTooltip : 0)))
    {
        Drop.bOver = true;
        Drop.bDropped = Payload->IsDelivery();
        Drop.Payload = FString(FStringView(static_cast<const char*>(Payload->Data), static_cast<int32>(Payload->DataSize)));
    }
    ImGui::EndDragDropTarget();
    return Drop;
}

bool SUICanvas::BeginDragSource(FStringView Type, FStringView Payload) const
{
    return SUI::BeginDragSource(Type, Payload);
}

FVector2 SUICanvas::GetMousePosition() const
{
    return FUIImGui::FromVec2(ImGui::GetMousePos()) - Origin;
}

void SUICanvas::FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRectFilled(FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max), FUIImGui::ToU32(Color), Rounding);
}

void SUICanvas::StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness, float Rounding) const
{
    ImGui::GetWindowDrawList()->AddRect(FUIImGui::ToVec2(Origin + Min), FUIImGui::ToVec2(Origin + Max), FUIImGui::ToU32(Color), Rounding, ImDrawFlags_None, Thickness);
}

void SUICanvas::Line(FVector2 From, FVector2 To, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddLine(FUIImGui::ToVec2(Origin + From), FUIImGui::ToVec2(Origin + To), FUIImGui::ToU32(Color), Thickness);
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
    ImGui::GetWindowDrawList()->AddCircleFilled(FUIImGui::ToVec2(Origin + Center), Radius, FUIImGui::ToU32(Color));
}

void SUICanvas::Polyline(TArrayView<const FVector2> Points, FColor Color, float Thickness, bool bClosed) const
{
    TArray<ImVec2> Corners;
    Corners.Reserve(Points.Num());
    for (const FVector2 Point : Points)
    {
        Corners.Add(FUIImGui::ToVec2(Origin + Point));
    }
    ImGui::GetWindowDrawList()->AddPolyline(Corners.GetData(), Corners.Num(), FUIImGui::ToU32(Color), bClosed ? ImDrawFlags_Closed : ImDrawFlags_None, Thickness);
}

void SUICanvas::FillConvex(TArrayView<const FVector2> Points, FColor Color) const
{
    TArray<ImVec2> Corners;
    Corners.Reserve(Points.Num());
    for (const FVector2 Point : Points)
    {
        Corners.Add(FUIImGui::ToVec2(Origin + Point));
    }
    ImGui::GetWindowDrawList()->AddConvexPolyFilled(Corners.GetData(), Corners.Num(), FUIImGui::ToU32(Color));
}

void SUICanvas::StrokeCircle(FVector2 Center, float Radius, FColor Color, float Thickness) const
{
    ImGui::GetWindowDrawList()->AddCircle(FUIImGui::ToVec2(Origin + Center), Radius, FUIImGui::ToU32(Color), 0, Thickness);
}

void SUICanvas::Text(FVector2 Position, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(FUIImGui::ToVec2(Origin + Position), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text));
}

float SUICanvas::TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const
{
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), FUIImGui::ToVec2(Origin + Position), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text), Width);
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text), false, Width).y;
}

void SUICanvas::TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const
{
    const ImVec4 Clip(Origin.X + Min.X, Origin.Y + Min.Y, Origin.X + Max.X, Origin.Y + Max.Y);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), FUIImGui::ToVec2(Origin + Min), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text), 0.0f, &Clip);
}
