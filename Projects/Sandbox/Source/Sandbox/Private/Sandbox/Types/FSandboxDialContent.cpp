#include "Sandbox/Types/FSandboxDialContent.h"

#include "GameUI/Types/FWidgetDrawing.h"
#include "GameUI/Types/FWidgetValues.h"
#include "UI/Widgets/WUICanvasWidget.h"

// Where the needle points at 0, and how far it turns until 1, in radians clockwise from the right
static constexpr float Start = 2.4f;
static constexpr float Turn = 4.6f;

void FSandboxDialContent::Draw(const FWidgetDrawing& Drawing) const
{
    const WUICanvasWidget& Canvas = Drawing.Canvas;
    const FWidgetRect& Rect = Drawing.Rect;
    const float Thickness = 2.0f * Drawing.Scale;
    const FVector2 Center = Rect.Position + Rect.Size * 0.5f;
    const float Radius = LMathLibrary::Min(Rect.Size.X, Rect.Size.Y) * 0.5f;
    const auto GetPoint = [Center](float Share, float Length)
    {
        const float Angle = Start + Turn * Share;
        return Center + FVector2(LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle)) * Length;
    };
    Canvas.StrokeCircle(Center, Radius, FColor::White(), Thickness);
    for (int32 Mark = 0; Mark < Marks; ++Mark)
    {
        const float Share = static_cast<float>(Mark) / static_cast<float>(Marks - 1);
        Canvas.Line(GetPoint(Share, Radius * 0.8f), GetPoint(Share, Radius * 0.92f), FColor::White(), Thickness);
    }
    const float* const Bound = Drawing.Values.FindNumber(Value);
    Canvas.Line(Center, GetPoint(Bound != nullptr ? LMathLibrary::Clamp(*Bound, 0.0f, 1.0f) : 0.0f, Radius * 0.75f), Needle, Thickness * 2.0f);
}
