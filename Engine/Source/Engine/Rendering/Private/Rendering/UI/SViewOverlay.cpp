#include "Rendering/UI/SViewOverlay.h"

#include "Debug/DebugTypes.h"
#include "Debug/MDebugDraw.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/UI/STextureOverlay.h"
#include "UI/Widgets/SUIPainter.h"

// The size of the legend's text, and of each swatch, in points
static constexpr float LegendFontSize = 12.0f;
static constexpr FVector2 SwatchSize{30.0f, 14.0f};

// The space around the legend and the probe's reading, in points
static constexpr float Padding = 6.0f;

TOptional<FVector2> SViewOverlay::Draw(const SUIPainter& Painter, FUIFont Font, const MDebugDraw& Debug, MRenderer& Renderer, FVector2 PixelScale, const MTexture* Picture)
{
    if (const FDebugCategory* const Mode = Debug.FindCategory(Debug.GetMode()))
    {
        DrawLegend(Painter, Font, *Mode);
    }
    STextureOverlay::DrawIfShown(Painter, Font, Debug, Renderer);

    // The probe reads the pixel under the mouse, in the modes that keep the scene's light; its reading comes back a frame or two later
    const FVector2 Mouse = Painter.GetMousePosition();
    const FVector2 Size = Painter.GetSize();
    if (!Debug.IsShown(FRenderViews::ProbeCategory) || Mouse.X < 0.0f || Mouse.Y < 0.0f || Mouse.X >= Size.X || Mouse.Y >= Size.Y)
    {
        return {};
    }
    if (!FRenderViews::HasSceneLight(FRenderViews::FindMode(Debug.GetMode())))
    {
        DrawProbe(Painter, Font, Mouse, {});
        return {};
    }
    const FVector2 Pixel = Mouse * PixelScale;
    if (Picture == nullptr)
    {
        Renderer.RequestLightProbe(Pixel);
    }
    if (const TOptional<FLightProbe> Probe = Renderer.GetLightProbe(Picture); Probe.IsSet())
    {
        DrawProbe(Painter, Font, Mouse, Probe);
    }
    return Pixel;
}

void SViewOverlay::DrawLegend(const SUIPainter& Painter, FUIFont Font, const FDebugCategory& Mode)
{
    const int32 Count = Mode.Legend.Num();
    if (Count == 0)
    {
        return;
    }

    // Every swatch as wide as the widest label, so the labels never overlap
    float Width = SwatchSize.X;
    for (const FDebugLegendEntry& Entry : Mode.Legend)
    {
        Width = FMath::Max(Width, SUIPainter::MeasureText(Font, LegendFontSize, Entry.Label).X + Padding);
    }
    const FStringView Title = Mode.Label;
    const FVector2 TitleSize = SUIPainter::MeasureText(Font, LegendFontSize, Title);
    const float SwatchesWidth = Width * static_cast<float>(Count);
    const FVector2 BoxSize{FMath::Max(SwatchesWidth, TitleSize.X) + Padding * 2.0f,
        TitleSize.Y + SwatchSize.Y + TitleSize.Y + Padding * 4.0f};
    const FVector2 BoxPosition{(Painter.GetSize().X - BoxSize.X) * 0.5f, Painter.GetSize().Y - BoxSize.Y - Padding};
    Painter.FillRect(BoxPosition, BoxSize, FColor::Black().WithAlpha(190));
    Painter.Text(Font, LegendFontSize, {BoxPosition.X + (BoxSize.X - TitleSize.X) * 0.5f, BoxPosition.Y + Padding},
        Title, FColor::White());
    const float SwatchTop = BoxPosition.Y + Padding * 2.0f + TitleSize.Y;
    const float SwatchLeft = BoxPosition.X + (BoxSize.X - SwatchesWidth) * 0.5f;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FDebugLegendEntry& Entry = Mode.Legend[Index];
        const FVector2 Swatch{SwatchLeft + Width * static_cast<float>(Index), SwatchTop};
        Painter.FillRect(Swatch, {Width, SwatchSize.Y}, Entry.Color);
        const FVector2 LabelSize = SUIPainter::MeasureText(Font, LegendFontSize, Entry.Label);
        Painter.Text(Font, LegendFontSize,
            {Swatch.X + (Width - LabelSize.X) * 0.5f, SwatchTop + SwatchSize.Y + Padding}, Entry.Label,
            FColor::White());
    }
}

void SViewOverlay::DrawProbe(const SUIPainter& Painter, FUIFont Font, FVector2 At, const TOptional<FLightProbe>& Probe)
{
    const FString Line = Probe.IsSet() ? FRenderViews::Describe(Probe.GetValue()) : FString("probe: lit modes only");
    const FVector2 TextSize = SUIPainter::MeasureText(Font, LegendFontSize, Line);
    const FVector2 BoxSize = TextSize + FVector2{Padding * 3.0f + SwatchSize.Y, Padding * 2.0f};

    // Below and right of the mouse, kept inside the area
    const FVector2 Offset{16.0f, 16.0f};
    const FVector2 BoxPosition{FMath::Clamp(At.X + Offset.X, 0.0f, FMath::Max(Painter.GetSize().X - BoxSize.X, 0.0f)),
        FMath::Clamp(At.Y + Offset.Y, 0.0f, FMath::Max(Painter.GetSize().Y - BoxSize.Y, 0.0f))};
    Painter.FillRect(BoxPosition, BoxSize, FColor::Black().WithAlpha(190));
    Painter.FillRect({At.X - 4.0f, At.Y}, {9.0f, 1.0f}, FColor::White());
    Painter.FillRect({At.X, At.Y - 4.0f}, {1.0f, 9.0f}, FColor::White());

    // A swatch of the reading's false color, then the reading
    const FVector2 Swatch = BoxPosition + FVector2{Padding, (BoxSize.Y - SwatchSize.Y) * 0.5f};
    Painter.FillRect(Swatch, {SwatchSize.Y, SwatchSize.Y},
        Probe.IsSet() ? FRenderViews::GetFalseColor(static_cast<int32>(FMath::Round(Probe.GetValue().Stops)))
                      : FColor::FromHex(0x737373));
    Painter.Text(
        Font, LegendFontSize, BoxPosition + FVector2{Padding * 2.0f + SwatchSize.Y, Padding}, Line, FColor::White());
}
