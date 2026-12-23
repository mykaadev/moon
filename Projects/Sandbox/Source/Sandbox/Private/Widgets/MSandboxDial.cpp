#include "Widgets/MSandboxDial.h"

#include "UI/Widgets/SUICanvas.h"

// Where the needle points at 0, and how far it turns until 1, in radians clockwise from the right
static constexpr float Start = 2.4f;
static constexpr float Turn = 4.6f;

void MSandboxDial::OnDraw(const SUICanvas& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const MLocalization& /*Localization*/, float Scale)
{
    const FVector2 Center = Rect.Position + Rect.Size * 0.5f;
    const float Radius = FMath::Min(Rect.Size.X, Rect.Size.Y) * 0.5f;
    const auto GetPoint = [Center](float Share, float Length)
    {
        const float Angle = Start + Turn * Share;
        return Center + FVector2(FMath::Cos(Angle), FMath::Sin(Angle)) * Length;
    };
    Canvas.StrokeCircle(Center, Radius, FColor::White(), 2.0f * Scale);
    for (int32 Mark = 0; Mark < Marks; ++Mark)
    {
        const float Share = static_cast<float>(Mark) / static_cast<float>(Marks - 1);
        Canvas.Line(GetPoint(Share, Radius * 0.8f), GetPoint(Share, Radius * 0.92f), FColor::White(), 2.0f * Scale);
    }
    const float* const Bound = Bindings.Numbers.Find(Value);
    Canvas.Line(Center, GetPoint(Bound != nullptr ? FMath::Clamp(*Bound, 0.0f, 1.0f) : 0.0f, Radius * 0.75f), Needle, 4.0f * Scale);
}
