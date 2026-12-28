#include "Rendering/Widgets/WViewOverlayWidget.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LAntiAliasingLibrary.h"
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

// How large one pixel is drawn in the magnified pixel, in points, and how many pixels are around it on each side
static constexpr float MagnifiedSize = 64.0f;
static constexpr int32 MagnifiedAround = 2;

// How large the dot of a place in the magnified pixel is, and how far it is from the mouse, in points
static constexpr float PlaceRadius = 6.0f;
static constexpr float MagnifiedAway = 24.0f;

TOptional<FVector2> WViewOverlayWidget::Draw(const WUICanvasWidget& Canvas, FUIFont Font, const SDebugDrawSubsystem& Debug, const MRenderViewRegistry& Views, MRenderer& Renderer, FVector2 PixelScale, const ATextureAsset* Picture)
{
    if (const FDebugCategory* const Mode = Debug.FindCategory(Debug.GetMode()))
    {
        DrawLegend(Canvas, Font, *Mode);
    }
    WTextureOverlayWidget::DrawIfShown(Canvas, Font, Debug, Renderer);
    return DrawUnderMouse(Canvas, Font, Debug, Views, Renderer, PixelScale, Picture);
}

TOptional<FVector2> WViewOverlayWidget::DrawUnderMouse(const WUICanvasWidget& Canvas, FUIFont Font, const SDebugDrawSubsystem& Debug, const MRenderViewRegistry& Views, MRenderer& Renderer, FVector2 PixelScale, const ATextureAsset* Picture)
{
    // Both read the pixel under the mouse with the probe; its reading comes back a frame or two later
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FVector2 Size = Canvas.GetSize();
    const bool bProbe = Debug.IsShown(LRenderViewsLibrary::ProbeCategory);
    const bool bPixel = Debug.IsShown(LRenderViewsLibrary::PixelCategory);
    if ((!bProbe && !bPixel) || Mouse.X < 0.0f || Mouse.Y < 0.0f || Mouse.X >= Size.X || Mouse.Y >= Size.Y)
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
        if (bPixel)
        {
            DrawPixel(Canvas, Font, Mouse, Probe.GetValue(), Picture);
        }
        if (bProbe)
        {
            DrawProbe(Canvas, Font, Mouse, Probe);
        }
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

void WViewOverlayWidget::DrawPixel(const WUICanvasWidget& Canvas, FUIFont Font, FVector2 At, const FLightProbe& Probe, const ATextureAsset* Picture)
{
    static_assert(FLightProbe::PlaceCount == static_cast<int32>(LAntiAliasingLibrary::ShiftCount), "The probe keeps what each place saw.");
    const FStringView Words = Probe.Place.IsSet() ? "Each dot is what one frame saw" : "Smooth edges are off here";
    const FVector2 TextSize = WUICanvasWidget::MeasureText(Font, LegendFontSize, Words);
    const FVector2 Around = FVector2::One() * static_cast<float>(MagnifiedAround);
    const FVector2 PixelSize = FVector2::One() * MagnifiedSize;
    const FVector2 Pixels = PixelSize + Around * (2.0f * MagnifiedSize);
    const FVector2 BoxSize = FVector2(LMathLibrary::Max(Pixels.X, TextSize.X), Pixels.Y + TextSize.Y + Padding) + FVector2::One() * (2.0f * Padding);

    // Right of the mouse and above it, as the probe's reading is below, and on the other side where there is no room
    const bool bRight = At.X + MagnifiedAway + BoxSize.X <= Canvas.GetSize().X;
    const FVector2 Box = FVector2(bRight ? At.X + MagnifiedAway : LMathLibrary::Max(At.X - MagnifiedAway - BoxSize.X, 0.0f),
        LMathLibrary::Clamp(At.Y - BoxSize.Y, 0.0f, LMathLibrary::Max(Canvas.GetSize().Y - BoxSize.Y, 0.0f)));
    const FVector2 Corner = Box + FVector2((BoxSize.X - Pixels.X) * 0.5f, Padding);
    Canvas.FillRect(Box, Box + BoxSize, FColor::Black().WithAlpha(210));

    // The pixel and those around it, as the picture has them
    if (Picture != nullptr)
    {
        const FVector2 Texel = FVector2(1.0f / Picture->GetSize().X, 1.0f / Picture->GetSize().Y);
        const FVector2 First = Probe.Pixel - Around;
        const FVector2 Last = Probe.Pixel + Around + FVector2::One();
        Canvas.SetSharpPixels(true);
        Canvas.ImagePart(Picture->GetUITextureId(), Corner, Corner + Pixels, FVector2(First.X * Texel.X, First.Y * Texel.Y), FVector2(Last.X * Texel.X, Last.Y * Texel.Y));
        Canvas.SetSharpPixels(false);
    }

    // The pixel itself, and in it what each frame saw at its own place
    const FVector2 Pixel = Corner + Around * MagnifiedSize;
    if (Picture == nullptr)
    {
        Canvas.FillRect(Pixel, Pixel + PixelSize, Probe.Shown);
    }
    Canvas.StrokeRect(Pixel - FVector2::One(), Pixel + PixelSize + FVector2::One(), FColor::Black(), 1.0f);
    Canvas.StrokeRect(Pixel, Pixel + PixelSize, FColor::White(), 1.0f);
    for (int32 Place = 0; Probe.Place.IsSet() && Place < FLightProbe::PlaceCount; ++Place)
    {
        if (!Probe.Seen[Place].IsSet())
        {
            continue;
        }

        // The scene is drawn aside, so the middle of the pixel sees what is as far on the other side
        const FVector2 Shift = LAntiAliasingLibrary::GetShift(static_cast<uint32>(Place));
        const FVector2 Center = Pixel + PixelSize * 0.5f - Shift * MagnifiedSize;
        const bool bNow = Place == Probe.Place.GetValue();
        Canvas.FillCircle(Center, PlaceRadius + (bNow ? 3.0f : 1.5f), FColor::Black());
        Canvas.FillCircle(Center, PlaceRadius + (bNow ? 2.0f : 0.5f), FColor::White());
        Canvas.FillCircle(Center, PlaceRadius - 0.5f, Probe.Seen[Place].GetValue());
    }
    Canvas.Text(Font, LegendFontSize, FVector2(Box.X + (BoxSize.X - TextSize.X) * 0.5f, Corner.Y + Pixels.Y + Padding), Words, FColor::White());
}
