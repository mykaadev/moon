#include "Rendering/UI/SViewOverlay.h"

#include "Rendering/Library/FRenderViews.h"
#include "UI/Widgets/SUIPainter.h"

// The size of the legend's text, and of each swatch, in points
static constexpr float LegendFontSize = 12.0f;
static constexpr FVector2 SwatchSize{30.0f, 14.0f};

// The space around the legend and the probe's reading, in points
static constexpr float Padding = 6.0f;

void SViewOverlay::DrawLegend(const SUIPainter& Painter, FUIFont Font)
{
    const int32 Count = FRenderViews::HighestStop - FRenderViews::LowestStop + 3;
    const FStringView Title = "Stops from middle gray";
    const FVector2 TitleSize = SUIPainter::MeasureText(Font, LegendFontSize, Title);
    const FVector2 BoxSize{SwatchSize.X * static_cast<float>(Count) + Padding * 2.0f, TitleSize.Y + SwatchSize.Y + TitleSize.Y + Padding * 4.0f};
    const FVector2 BoxPosition{(Painter.GetSize().X - BoxSize.X) * 0.5f, Painter.GetSize().Y - BoxSize.Y - Padding};
    Painter.FillRect(BoxPosition, BoxSize, FColor::Black().WithAlpha(190));
    Painter.Text(Font, LegendFontSize, {BoxPosition.X + (BoxSize.X - TitleSize.X) * 0.5f, BoxPosition.Y + Padding}, Title, FColor::White());
    const float SwatchTop = BoxPosition.Y + Padding * 2.0f + TitleSize.Y;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int32 Stop = FRenderViews::LowestStop - 1 + Index;
        const FVector2 Swatch{BoxPosition.X + Padding + SwatchSize.X * static_cast<float>(Index), SwatchTop};
        Painter.FillRect(Swatch, SwatchSize, FRenderViews::GetFalseColor(Stop));

        // The ends stand for everything past them
        const FString Label = Stop < FRenderViews::LowestStop ? FString("<") : Stop > FRenderViews::HighestStop ? FString(">")
            : Stop == 0                                                                                       ? FString("0")
                                                                                                              : FString::Format("{:+d}", Stop);
        const FVector2 LabelSize = SUIPainter::MeasureText(Font, LegendFontSize, Label);
        Painter.Text(Font, LegendFontSize, {Swatch.X + (SwatchSize.X - LabelSize.X) * 0.5f, SwatchTop + SwatchSize.Y + Padding}, Label, FColor::White());
    }
}

void SViewOverlay::DrawProbe(const SUIPainter& Painter, FUIFont Font, FVector2 At, const FLightProbe& Probe)
{
    const FString Line = FRenderViews::Describe(Probe);
    const FVector2 TextSize = SUIPainter::MeasureText(Font, LegendFontSize, Line);
    const FVector2 BoxSize = TextSize + FVector2{Padding * 3.0f + SwatchSize.Y, Padding * 2.0f};

    // Below and right of the mouse, kept inside the area
    const FVector2 Offset{16.0f, 16.0f};
    const FVector2 BoxPosition{FMath::Clamp(At.X + Offset.X, 0.0f, FMath::Max(Painter.GetSize().X - BoxSize.X, 0.0f)), FMath::Clamp(At.Y + Offset.Y, 0.0f, FMath::Max(Painter.GetSize().Y - BoxSize.Y, 0.0f))};
    Painter.FillRect(BoxPosition, BoxSize, FColor::Black().WithAlpha(190));
    Painter.FillRect({At.X - 4.0f, At.Y}, {9.0f, 1.0f}, FColor::White());
    Painter.FillRect({At.X, At.Y - 4.0f}, {1.0f, 9.0f}, FColor::White());

    // A swatch of the reading's false color, then the reading
    const FVector2 Swatch = BoxPosition + FVector2{Padding, (BoxSize.Y - SwatchSize.Y) * 0.5f};
    Painter.FillRect(Swatch, {SwatchSize.Y, SwatchSize.Y}, FRenderViews::GetFalseColor(static_cast<int32>(FMath::Round(Probe.Stops))));
    Painter.Text(Font, LegendFontSize, BoxPosition + FVector2{Padding * 2.0f + SwatchSize.Y, Padding}, Line, FColor::White());
}
