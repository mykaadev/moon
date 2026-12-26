#include "Rendering/Widgets/WViewOverlayWidget.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Widgets/WTextureOverlayWidget.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Debug/Types/DebugTypes.h"

// The size of the legend's text, and of each swatch, in points
static constexpr float LegendFontSize = 12.0f;

// The size of the probe's reading, larger than a legend so it is seen at a glance
static constexpr float ProbeFontSize = 14.0f;

// How far the probe's cross reaches from the mouse, in pixels
static constexpr float ProbeArm = 9.0f;
static constexpr FVector2 SwatchSize = FVector2(30.0f, 14.0f);

// The space around the legend and the probe's reading, in points
static constexpr float Padding = 6.0f;

TOptional<FVector2> WViewOverlayWidget::Draw(const WUICanvasWidget& Canvas, FUIFont Font, const SDebugDrawSubsystem& Debug, const MRenderViewRegistry& Views, MRenderer& Renderer, FVector2 PixelScale, const ATextureAsset* Picture)
{
    if (const FDebugCategory* const Mode = Debug.FindCategory(Debug.GetMode()))
    {
        DrawLegend(Canvas, Font, *Mode);
    }
    WTextureOverlayWidget::DrawIfShown(Canvas, Font, Debug, Renderer);
    return DrawProbeUnderMouse(Canvas, Font, Debug, Views, Renderer, PixelScale, Picture);
}

TOptional<FVector2> WViewOverlayWidget::DrawProbeUnderMouse(const WUICanvasWidget& Canvas, FUIFont Font, const SDebugDrawSubsystem& Debug, const MRenderViewRegistry& Views, MRenderer& Renderer, FVector2 PixelScale, const ATextureAsset* Picture)
{
    // The probe reads the pixel under the mouse; its reading comes back a frame or two later
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FVector2 Size = Canvas.GetSize();
    if (!Debug.IsShown(LRenderViewsLibrary::ProbeCategory) || Mouse.X < 0.0f || Mouse.Y < 0.0f || Mouse.X >= Size.X || Mouse.Y >= Size.Y)
    {
        return {};
    }
    if (!LRenderViewsLibrary::HasSceneLight(Views.FindMode(Debug.GetMode()).Output))
    {
        DrawProbe(Canvas, Font, Mouse, {});
        return {};
    }
    const FVector2 Pixel = Mouse * PixelScale;
    if (Picture == nullptr)
    {
        Renderer.RequestLightProbe(Pixel);
    }
    if (const TOptional<FLightProbe> Probe = Renderer.GetLightProbe(Picture); Probe.IsSet())
    {
        DrawProbe(Canvas, Font, Mouse, Probe);
    }
    return Pixel;
}

void WViewOverlayWidget::DrawLegend(const WUICanvasWidget& Canvas, FUIFont Font, const FDebugCategory& Mode)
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
        Width = LMathLibrary::Max(Width, WUICanvasWidget::MeasureText(Font, LegendFontSize, Entry.Label).X + Padding);
    }
    const FStringView Title = Mode.Label;
    const FVector2 TitleSize = WUICanvasWidget::MeasureText(Font, LegendFontSize, Title);
    const float SwatchesWidth = Width * static_cast<float>(Count);
    const FVector2 BoxSize = FVector2(LMathLibrary::Max(SwatchesWidth, TitleSize.X) + Padding * 2.0f,
        TitleSize.Y + SwatchSize.Y + TitleSize.Y + Padding * 4.0f);
    const FVector2 BoxPosition = FVector2((Canvas.GetSize().X - BoxSize.X) * 0.5f, Canvas.GetSize().Y - BoxSize.Y - Padding);
    Canvas.FillRect(BoxPosition, BoxPosition + BoxSize, FColor::Black().WithAlpha(190));
    Canvas.Text(Font, LegendFontSize, FVector2(BoxPosition.X + (BoxSize.X - TitleSize.X) * 0.5f, BoxPosition.Y + Padding),
        Title, FColor::White());
    const float SwatchTop = BoxPosition.Y + Padding * 2.0f + TitleSize.Y;
    const float SwatchLeft = BoxPosition.X + (BoxSize.X - SwatchesWidth) * 0.5f;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FDebugLegendEntry& Entry = Mode.Legend[Index];
        const FVector2 Swatch = FVector2(SwatchLeft + Width * static_cast<float>(Index), SwatchTop);
        Canvas.FillRect(Swatch, Swatch + FVector2(Width, SwatchSize.Y), Entry.Color);
        const FVector2 LabelSize = WUICanvasWidget::MeasureText(Font, LegendFontSize, Entry.Label);
        Canvas.Text(Font, LegendFontSize,
            FVector2(Swatch.X + (Width - LabelSize.X) * 0.5f, SwatchTop + SwatchSize.Y + Padding), Entry.Label,
            FColor::White());
    }
}

void WViewOverlayWidget::DrawProbe(const WUICanvasWidget& Canvas, FUIFont Font, FVector2 At, const TOptional<FLightProbe>& Probe)
{
    const FString Line = Probe.IsSet() ? LRenderViewsLibrary::Describe(Probe.GetValue()) : FString("probe: lit modes only");
    const FVector2 TextSize = WUICanvasWidget::MeasureText(Font, ProbeFontSize, Line);
    const FVector2 BoxSize = TextSize + FVector2(Padding * 3.0f + SwatchSize.Y, Padding * 2.0f);

    // Below and right of the mouse, kept inside the area
    const FVector2 Offset = FVector2(16.0f, 16.0f);
    const FVector2 BoxPosition = FVector2(LMathLibrary::Clamp(At.X + Offset.X, 0.0f, LMathLibrary::Max(Canvas.GetSize().X - BoxSize.X, 0.0f)),
        LMathLibrary::Clamp(At.Y + Offset.Y, 0.0f, LMathLibrary::Max(Canvas.GetSize().Y - BoxSize.Y, 0.0f)));
    Canvas.FillRect(BoxPosition, BoxPosition + BoxSize, FColor::Black().WithAlpha(210));

    // A white cross with a dark edge, seen on light and dark pixels alike
    Canvas.FillRect(FVector2(At.X - ProbeArm - 1.0f, At.Y - 1.0f), FVector2(At.X + ProbeArm + 2.0f, At.Y + 2.0f), FColor::Black().WithAlpha(200));
    Canvas.FillRect(FVector2(At.X - 1.0f, At.Y - ProbeArm - 1.0f), FVector2(At.X + 2.0f, At.Y + ProbeArm + 2.0f), FColor::Black().WithAlpha(200));
    Canvas.FillRect(FVector2(At.X - ProbeArm, At.Y), FVector2(At.X + ProbeArm + 1.0f, At.Y + 1.0f), FColor::White());
    Canvas.FillRect(FVector2(At.X, At.Y - ProbeArm), FVector2(At.X + 1.0f, At.Y + ProbeArm + 1.0f), FColor::White());

    // A swatch of the reading's false color, then the reading
    const FVector2 Swatch = BoxPosition + FVector2(Padding, (BoxSize.Y - SwatchSize.Y) * 0.5f);
    Canvas.FillRect(Swatch, Swatch + FVector2(SwatchSize.Y, SwatchSize.Y),
        Probe.IsSet() ? LRenderViewsLibrary::GetFalseColor(static_cast<int32>(LMathLibrary::Round(Probe.GetValue().Stops)))
                      : FColor::FromHex(0x737373));
    Canvas.Text(
        Font, ProbeFontSize, BoxPosition + FVector2(Padding * 2.0f + SwatchSize.Y, Padding), Line, FColor::White());
}
