#include "UI/Widgets/WUICanvasWidget.h"

#include "Core/Strings/Libraries/LCharLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

#include <imgui_internal.h>

WUICanvasWidget::WUICanvasWidget(FStringView Id, FVector2 InSize, bool bHoldsWidgets) : Size(LMathLibrary::Max(InSize.X, 1.0f), LMathLibrary::Max(InSize.Y, 1.0f))
{
    Origin = LUIImGuiLibrary::FromVec2(ImGui::GetCursorScreenPos());
    DrawList = ImGui::GetWindowDrawList();
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    if (bHoldsWidgets)
    {
        ImGui::SetNextItemAllowOverlap();
    }

    // Any button can press the canvas, so it can be dragged with the right or middle button too
    ImGui::InvisibleButton("##Canvas", LUIImGuiLibrary::ToVec2(Size),
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    WidgetId = ImGui::GetItemID();
    ImGui::PopID();
    bHovered = ImGui::IsItemHovered();
    bActive = ImGui::IsItemActive();
    bVisible = ImGui::IsItemVisible();
    ReadMouse();
    ImGui::PushClipRect(LUIImGuiLibrary::ToVec2(Origin), LUIImGuiLibrary::ToVec2(Origin + Size), true);
}

WUICanvasWidget::WUICanvasWidget(FVector2 InOrigin, FVector2 InSize, EUICanvasLayer Layer)
    : Origin(InOrigin),
      Size(InSize),
      bBehindPanels(Layer == EUICanvasLayer::BehindPanels)
{
    const ImGuiIO& Io = ImGui::GetIO();
    DrawList = bBehindPanels ? ImGui::GetBackgroundDrawList() : ImGui::GetWindowDrawList();

    // Behind the panels, the mouse is the canvas's when no panel wants it
    const FVector2 Mouse = LUIImGuiLibrary::FromVec2(Io.MousePos);
    const bool bInside =
        Mouse.X >= Origin.X && Mouse.Y >= Origin.Y && Mouse.X < Origin.X + Size.X && Mouse.Y < Origin.Y + Size.Y;
    const bool bFree =
        bBehindPanels ? !Io.WantCaptureMouse : ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    bHovered = bInside && bFree;
    ReadMouse();
    if (bBehindPanels)
    {
        DrawList->PushClipRect(LUIImGuiLibrary::ToVec2(Origin), LUIImGuiLibrary::ToVec2(Origin + Size), true);
    }
    else
    {
        ImGui::PushClipRect(LUIImGuiLibrary::ToVec2(Origin), LUIImGuiLibrary::ToVec2(Origin + Size), true);
    }
}

WUICanvasWidget::~WUICanvasWidget()
{
    if (bBehindPanels)
    {
        DrawList->PopClipRect();
    }
    else
    {
        ImGui::PopClipRect();
    }
}

void WUICanvasWidget::ReadMouse()
{
    const ImGuiIO& Io = ImGui::GetIO();
    bClicked = bHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    bDoubleClicked = bHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    bRightClicked = LUILibrary::WasRightClicked(bHovered);
    bMiddleClicked = bHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
    bPressed = bHovered
        && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)
            || ImGui::IsMouseClicked(ImGuiMouseButton_Middle));
    bMouseMoved = bHovered && (Io.MouseDelta.x != 0.0f || Io.MouseDelta.y != 0.0f);
}

bool WUICanvasWidget::IsDragging(EUIMouseButton Button) const
{
    const ImGuiMouseButton ImGuiButton = Button == EUIMouseButton::Left
        ? ImGuiMouseButton_Left
        : (Button == EUIMouseButton::Right ? ImGuiMouseButton_Right : ImGuiMouseButton_Middle);
    return bActive && ImGui::IsMouseDown(ImGuiButton);
}

FVector2 WUICanvasWidget::GetMouseDelta() const
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetIO().MouseDelta);
}

float WUICanvasWidget::GetWheel() const
{
    return bHovered ? ImGui::GetIO().MouseWheel : 0.0f;
}

void WUICanvasWidget::ShareInput() const
{
    // A panel or popup in front of the canvas keeps its own input: the canvas is not hovered there
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        Context->ShareArea(Origin, Size);
        if (bHovered || bActive)
        {
            Context->PassMouse();
        }
    }

    // A held widget takes the keyboard, but a held picture of the game has no use for it
    if (bActive)
    {
        ImGui::SetNextFrameWantCaptureKeyboard(false);
    }
}

void WUICanvasWidget::BeginClip(FVector2 Min, FVector2 Max) const
{
    DrawList->PushClipRect(LUIImGuiLibrary::ToVec2(Origin + Min), LUIImGuiLibrary::ToVec2(Origin + Max), true);
}

void WUICanvasWidget::EndClip() const
{
    DrawList->PopClipRect();
}

void WUICanvasWidget::Image(uint64 TextureId, FVector2 Min, FVector2 Max, FColor Tint, float Angle) const
{
    // The UI had no room for the texture, and the graphics card must not draw with an empty handle
    if (TextureId == 0)
    {
        return;
    }
    const ImTextureRef Texture(static_cast<ImTextureID>(TextureId));
    if (Angle == 0.0f)
    {
        DrawList->AddImage(Texture, LUIImGuiLibrary::ToVec2(Origin + Min), LUIImGuiLibrary::ToVec2(Origin + Max), ImVec2(0.0f, 0.0f),
            ImVec2(1.0f, 1.0f), LUIImGuiLibrary::ToU32(Tint));
        return;
    }
    // The corners turned about the center; screen y points down, so the turn goes the other way
    const FVector2 Center = Origin + (Min + Max) * 0.5f;
    const FVector2 Half = (Max - Min) * 0.5f;
    const auto Corner = [&](float X, float Y)
    {
        return LUIImGuiLibrary::ToVec2(Center + FVector2(X * Half.X, Y * Half.Y).Rotated(-Angle));
    };
    DrawList->AddImageQuad(Texture, Corner(-1.0f, -1.0f), Corner(1.0f, -1.0f), Corner(1.0f, 1.0f), Corner(-1.0f, 1.0f),
        ImVec2(0.0f, 0.0f), ImVec2(1.0f, 0.0f), ImVec2(1.0f, 1.0f), ImVec2(0.0f, 1.0f), LUIImGuiLibrary::ToU32(Tint));
}

void WUICanvasWidget::ImageCorners(uint64 TextureId, const FVector2 (&Corners)[4], const FVector2 (&Uvs)[4], FColor Tint) const
{
    if (TextureId == 0)
    {
        return;
    }
    const auto Place = [this, &Corners](int32 Index) { return LUIImGuiLibrary::ToVec2(Origin + Corners[Index]); };
    const auto Uv = [&Uvs](int32 Index) { return LUIImGuiLibrary::ToVec2(Uvs[Index]); };
    DrawList->AddImageQuad(ImTextureRef(static_cast<ImTextureID>(TextureId)), Place(0), Place(1), Place(2), Place(3), Uv(0), Uv(1), Uv(2), Uv(3),
        LUIImGuiLibrary::ToU32(Tint));
}

void WUICanvasWidget::ImagePart(
    uint64 TextureId, FVector2 Min, FVector2 Max, FVector2 UvMin, FVector2 UvMax, FColor Tint) const
{
    if (TextureId == 0)
    {
        return;
    }
    DrawList->AddImage(ImTextureRef(static_cast<ImTextureID>(TextureId)), LUIImGuiLibrary::ToVec2(Origin + Min),
        LUIImGuiLibrary::ToVec2(Origin + Max), LUIImGuiLibrary::ToVec2(UvMin), LUIImGuiLibrary::ToVec2(UvMax), LUIImGuiLibrary::ToU32(Tint));
}

void WUICanvasWidget::SetSharpPixels(bool bSharp) const
{
    if (bSharp == bSharpPixels)
    {
        return;
    }
    bSharpPixels = bSharp;

    // Without a renderer, as in tests, there is nothing to tell
    const ImGuiPlatformIO& Platform = ImGui::GetPlatformIO();
    const ImDrawCallback Sampler = bSharp ? Platform.DrawCallback_SetSamplerNearest : Platform.DrawCallback_SetSamplerLinear;
    if (Sampler != nullptr)
    {
        DrawList->AddCallback(Sampler, nullptr);
    }
}

void WUICanvasWidget::Icon(FUIIcon Icon, FVector2 Center, float Height, FColor Color) const
{
    // The font with the icons merged into it, at the size asked, the glyph's box centered
    const FString Glyph = LUILibrary::IconText(Icon);
    ImFont* const IconFont = ImGui::GetFont();
    const ImVec2 Measured = IconFont->CalcTextSizeA(Height, LMathLibrary::MaxFloat, 0.0f, Glyph.GetCStr());
    DrawList->AddText(IconFont, Height,
        ImVec2(Origin.X + Center.X - Measured.x * 0.5f, Origin.Y + Center.Y - Measured.y * 0.5f),
        LUIImGuiLibrary::ToU32(Color), Glyph.GetCStr());
}

void WUICanvasWidget::Record(FStringView Type, FStringView Id, FVector2 Min, FVector2 Max, FStringView Tokens, bool bPartHovered, FUISite Site) const
{
    MUIWidgetRecorder* const Recorder = LUILibrary::FindRecording();
    if (Recorder == nullptr)
    {
        return;
    }
    FUIWidgetRecord Widget;
    Widget.Type = Type;
    Widget.Id = FString(Id);
    Widget.Min = Origin + FVector2(LMathLibrary::Max(Min.X, 0.0f), LMathLibrary::Max(Min.Y, 0.0f));
    Widget.Max = Origin + FVector2(LMathLibrary::Min(Max.X, Size.X), LMathLibrary::Min(Max.Y, Size.Y));
    Widget.Tokens = Tokens;
    Widget.Site = Site;
    Widget.bHovered = bPartHovered;
    (void)Recorder->AddWidget(MoveTemp(Widget));
}

FUIDrop WUICanvasWidget::GetDrop(FStringView Type, bool bHideDragPicture) const
{
    // A drop target over the whole canvas
    if (WidgetId == 0
        || !ImGui::BeginDragDropTargetCustom(
            ImRect(LUIImGuiLibrary::ToVec2(Origin), LUIImGuiLibrary::ToVec2(Origin + Size)), WidgetId))
    {
        return FUIDrop();
    }
    return LUIImGuiLibrary::TakeDrop(Type, bHideDragPicture);
}

bool WUICanvasWidget::BeginDragSource(FStringView Type, FStringView Payload) const
{
    return WidgetId != 0 && LUILibrary::BeginDragSource(Type, Payload);
}

FVector2 WUICanvasWidget::GetMousePosition() const
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetMousePos()) - Origin;
}

void WUICanvasWidget::FillRect(FVector2 Min, FVector2 Max, FColor Color, float Rounding) const
{
    DrawList->AddRectFilled(
        LUIImGuiLibrary::ToVec2(Origin + Min), LUIImGuiLibrary::ToVec2(Origin + Max), LUIImGuiLibrary::ToU32(Color), Rounding);
}

int32 WUICanvasWidget::PartBar(FVector2 Min, FVector2 Max, TArrayView<const FUIBarPart> Parts, float Whole) const
{
    const float Width = Max.X - Min.X;
    const float Rounding = (Max.Y - Min.Y) * 0.5f;
    const float Least = LUILibrary::Scaled(3.0f);
    const FVector2 Mouse = GetMousePosition();
    const bool bOver = bHovered && Mouse.X >= Min.X && Mouse.X < Max.X && Mouse.Y >= Min.Y - Least && Mouse.Y < Max.Y + Least;
    FillRect(Min, Max, LUILibrary::GetStyle().Colors.Line, Rounding);

    // What small parts need more than their share, the widest part gives
    int32 Widest = 0;
    float Missing = 0.0f;
    TArray<float> Widths;
    for (int32 Index = 0; Index < Parts.Num(); ++Index)
    {
        const float Share = Whole > 0.0f ? Width * Parts[Index].Amount / Whole : 0.0f;
        const float Shown = Parts[Index].Amount > 0.0f ? LMathLibrary::Max(Share, Least) : 0.0f;
        Missing += Shown - Share;
        Widths.Add(Shown);
        Widest = Widths[Index] > Widths[Widest] ? Index : Widest;
    }
    if (!Widths.IsEmpty())
    {
        Widths[Widest] = LMathLibrary::Max(Widths[Widest] - Missing, LMathLibrary::Min(Widths[Widest], Least));
    }

    // Only the ends of the bar are round
    int32 Over = bOver ? static_cast<int32>(Parts.Num()) : IndexNone;
    float Left = Min.X;
    for (int32 Index = 0; Index < Parts.Num(); ++Index)
    {
        const float Right = LMathLibrary::Min(Left + Widths[Index], Max.X);
        if (Right <= Left)
        {
            continue;
        }
        const ImDrawFlags Corners = (Left <= Min.X ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_None) | (Right >= Max.X - 0.5f ? ImDrawFlags_RoundCornersRight : ImDrawFlags_None);
        DrawList->AddRectFilled(LUIImGuiLibrary::ToVec2(Origin + FVector2(Left, Min.Y)), LUIImGuiLibrary::ToVec2(Origin + FVector2(Right, Max.Y)),
            LUIImGuiLibrary::ToU32(Parts[Index].Color), Rounding, Corners != ImDrawFlags_None ? Corners : ImDrawFlags_RoundCornersNone);
        Over = bOver && Mouse.X >= Left && Mouse.X < Right ? Index : Over;
        Left = Right;
    }
    return Over;
}

void WUICanvasWidget::StrokeRect(FVector2 Min, FVector2 Max, FColor Color, float Thickness, float Rounding) const
{
    DrawList->AddRect(LUIImGuiLibrary::ToVec2(Origin + Min), LUIImGuiLibrary::ToVec2(Origin + Max), LUIImGuiLibrary::ToU32(Color), Rounding,
        ImDrawFlags_None, Thickness);
}

void WUICanvasWidget::Line(FVector2 From, FVector2 To, FColor Color, float Thickness) const
{
    DrawList->AddLine(
        LUIImGuiLibrary::ToVec2(Origin + From), LUIImGuiLibrary::ToVec2(Origin + To), LUIImGuiLibrary::ToU32(Color), Thickness);
}

void WUICanvasWidget::DashedLine(FVector2 From, FVector2 To, FColor Color, float Dash, float Gap) const
{
    const FVector2 Delta = To - From;
    const float Length = Delta.Length();
    if (Length <= 0.0f || Dash <= 0.0f)
    {
        return;
    }
    const FVector2 Direction = Delta / Length;
    for (float Start = 0.0f; Start < Length; Start += Dash + LMathLibrary::Max(Gap, 0.0f))
    {
        const float End = LMathLibrary::Min(Start + Dash, Length);
        Line(From + Direction * Start, From + Direction * End, Color);
    }
}

void WUICanvasWidget::FillCircle(FVector2 Center, float Radius, FColor Color) const
{
    DrawList->AddCircleFilled(LUIImGuiLibrary::ToVec2(Origin + Center), Radius, LUIImGuiLibrary::ToU32(Color));
}

void WUICanvasWidget::Polyline(TArrayView<const FVector2> Points, FColor Color, float Thickness, bool bClosed) const
{
    AddPath(Points);
    DrawList->PathStroke(LUIImGuiLibrary::ToU32(Color), Thickness, bClosed ? ImDrawFlags_Closed : ImDrawFlags_None);
}

void WUICanvasWidget::FillConvex(TArrayView<const FVector2> Points, FColor Color) const
{
    AddPath(Points);
    DrawList->PathFillConvex(LUIImGuiLibrary::ToU32(Color));
}

void WUICanvasWidget::AddPath(TArrayView<const FVector2> Points) const
{
    for (const FVector2 Point : Points)
    {
        DrawList->PathLineTo(LUIImGuiLibrary::ToVec2(Origin + Point));
    }
}

void WUICanvasWidget::StrokeCircle(FVector2 Center, float Radius, FColor Color, float Thickness) const
{
    DrawList->AddCircle(LUIImGuiLibrary::ToVec2(Origin + Center), Radius, LUIImGuiLibrary::ToU32(Color), 0, Thickness);
}

void WUICanvasWidget::Text(FVector2 Position, FStringView Text, FColor Color) const
{
    DrawList->AddText(
        LUIImGuiLibrary::ToVec2(Origin + Position), LUIImGuiLibrary::ToU32(Color), LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
}

void WUICanvasWidget::Text(FUIFont Font, float FontSize, FVector2 Position, FStringView Text, FColor Color) const
{
    if (Font.IsValid())
    {
        DrawList->AddText(Font.Font, FontSize, LUIImGuiLibrary::ToVec2(Origin + Position), LUIImGuiLibrary::ToU32(Color),
            LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    }
}

FString WUICanvasWidget::FindMissingLetters(FUIFont Font, FStringView Text)
{
    FString Missing;
    int32 Start = 0;
    while (Font.IsValid() && Start < Text.Len())
    {
        const FStringView Rest = Text.RightChop(Start);
        unsigned int Character = 0;
        const int32 Length = LMathLibrary::Max(ImTextCharFromUtf8(&Character, LUIImGuiLibrary::Begin(Rest), LUIImGuiLibrary::End(Rest)), 1);
        const FStringView Letter = Rest.Left(Length);
        const bool bDrawn = Character >= ' ';
        const bool bKnown = Character <= IM_UNICODE_CODEPOINT_MAX && Font.Font->IsGlyphInFont(static_cast<ImWchar>(Character));
        if (bDrawn && !bKnown && !Missing.Contains(Letter))
        {
            Missing += Letter;
        }
        Start += Length;
    }
    return Missing;
}

FVector2 WUICanvasWidget::MeasureText(FUIFont Font, float FontSize, FStringView Text)
{
    if (!Font.IsValid())
    {
        return {};
    }
    if (Text.IsEmpty())
    {
        // A line without words is as high as one with them
        return FVector2(0.0f, FontSize);
    }
    return LUIImGuiLibrary::FromVec2(
        Font.Font->CalcTextSizeA(FontSize, LMathLibrary::MaxFloat, 0.0f, LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text)));
}

float WUICanvasWidget::TextWrapped(FVector2 Position, float Width, FStringView Text, FColor Color) const
{
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), LUIImGuiLibrary::ToVec2(Origin + Position),
        LUIImGuiLibrary::ToU32(Color), LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text), Width);
    return MeasureWrapped(Text, Width);
}

float WUICanvasWidget::MeasureWrapped(FStringView Text, float Width)
{
    return ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text), false, Width).y;
}

float WUICanvasWidget::TextLines(FVector2 Position, float InWidth, int32 MaxLines, FStringView Text, FColor Color) const
{
    // Each line takes the words that fit; the last line allowed takes the rest, cut with an ellipsis
    ImFont* const Font = ImGui::GetFont();
    const float FontSize = ImGui::GetFontSize();
    const float Width = LMathLibrary::Max(InWidth, 1.0f);
    const float LineHeight = ImGui::GetTextLineHeight();
    const int32 Lines = LMathLibrary::Max(1, MaxLines);
    const char* Cursor = LUIImGuiLibrary::Begin(Text);
    const char* const End = LUIImGuiLibrary::End(Text);
    int32 Drawn = 0;
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToU32(Color));
    while (Drawn < Lines && Cursor < End)
    {
        const ImVec2 LineMin =
            LUIImGuiLibrary::ToVec2(Origin + FVector2(Position.X, Position.Y + LineHeight * static_cast<float>(Drawn)));
        ++Drawn;
        if (Drawn == Lines)
        {
            const ImVec2 LineMax(LineMin.x + Width, LineMin.y + LineHeight);
            ImGui::RenderTextEllipsis(DrawList, LineMin, LineMax, LineMax.x, Cursor, End, nullptr);
            break;
        }
        const char* LineEnd = Font->CalcWordWrapPosition(FontSize, Cursor, End, Width);
        LineEnd = LineEnd > Cursor ? LineEnd : End;

        // A word cut in two breaks where a capital starts one of its parts
        if (LineEnd < End && *LineEnd != ' ' && *(LineEnd - 1) != ' ')
        {
            for (const char* Split = LineEnd; Split > Cursor + 1 && *(Split - 1) != ' '; --Split)
            {
                if (LCharLibrary::IsUpper(*Split) && LCharLibrary::IsLower(*(Split - 1)))
                {
                    LineEnd = Split;
                    break;
                }
            }
        }
        DrawList->AddText(Font, FontSize, LineMin, LUIImGuiLibrary::ToU32(Color), Cursor, LineEnd);
        Cursor = LineEnd;
        while (Cursor < End && *Cursor == ' ')
        {
            ++Cursor;
        }
    }
    ImGui::PopStyleColor();
    return LineHeight * static_cast<float>(LMathLibrary::Max(Drawn, 1));
}

void WUICanvasWidget::TextInBox(FVector2 Min, FVector2 Max, FStringView Text, FColor Color) const
{
    // Text starts on a whole pixel, so the box does too, or it would cut the first letter
    const ImVec4 Clip(LMathLibrary::Floor(Origin.X + Min.X), LMathLibrary::Floor(Origin.Y + Min.Y), Origin.X + Max.X, Origin.Y + Max.Y);
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), LUIImGuiLibrary::ToVec2(Origin + Min), LUIImGuiLibrary::ToU32(Color),
        LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text), 0.0f, &Clip);
}
