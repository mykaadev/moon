#include "Rendering/Library/FLightDebug.h"

#include "Debug/MDebugDraw.h"
#include "Rendering/Library/FLightCulling.h"
#include "Rendering/MRenderer.h"

// The false-color ramp, darkest first: one color below LowestStop, one per whole stop, one above
// HighestStop. The tonemap shader draws the same colors
static constexpr uint32 FalseColors[] = {
    0x1E0B2E, // crushed to black
    0x4B1D78, // -5
    0x2E3BB5, // -4
    0x2F78DE, // -3
    0x2AB0C8, // -2
    0x6F8F86, // -1
    0x4CB848, // middle gray
    0xE88EB0, // +1
    0xE6D04A, // +2
    0xF2892A, // +3
    0xDE3A2E, // +4
    0xFF9E9E, // +5
    0xFFFFFF, // clipped to white
};

void FLightDebug::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(ExposureCategory), .Label = "Exposure False Color", .Group = "Light", .Color = FColor::FromHex(0x4CB848)});
    Debug.AddCategory({.Name = FString(ProbeCategory), .Label = "Brightness Probe", .Group = "Light", .Color = FColor::FromHex(0xE6D04A)});
    Debug.AddCategory({.Name = FString(RangesCategory), .Label = "Light Ranges", .Group = "Light", .Color = FColor::FromHex(RangeColor)});
}

void FLightDebug::DrawRange(MRenderer& Renderer, const FRenderLight& Light)
{
    const FColor Color = FColor::FromHex(RangeColor);
    const float Range = FLightCulling::GetRange(Light);

    // Two directions across the axis, square to it and to each other
    const FVector Axis = Light.Direction.GetSafeNormal();
    const FVector Side = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) < 0.9f ? FVector::Up() : FVector::Forward()).GetSafeNormal();
    const FVector Across = FVector::CrossProduct(Axis, Side);

    // A point light: three circles of its ball
    if (Light.CosOuter <= -1.0f)
    {
        DrawCircle(Renderer, Light.Position, Axis, Side, Range);
        DrawCircle(Renderer, Light.Position, Axis, Across, Range);
        DrawCircle(Renderer, Light.Position, Side, Across, Range);
        return;
    }

    // A spot light: the rim of each cone where it meets the range, and four lines out to the outer rim
    const float CosOuter = FMath::Clamp(Light.CosOuter, 0.0f, 1.0f);
    const float CosInner = FMath::Clamp(Light.CosInner, CosOuter, 1.0f);
    const float SinOuter = FMath::Sqrt(1.0f - CosOuter * CosOuter);
    const float SinInner = FMath::Sqrt(1.0f - CosInner * CosInner);
    DrawCircle(Renderer, Light.Position + Axis * (Range * CosOuter), Side, Across, Range * SinOuter);
    DrawCircle(Renderer, Light.Position + Axis * (Range * CosInner), Side, Across, Range * SinInner);
    const FVector Rim = Light.Position + Axis * (Range * CosOuter);
    const FVector Corners[4] = {Side, Across, -Side, -Across};
    for (const FVector& Corner : Corners)
    {
        Renderer.DrawLine3D(Light.Position, Rim + Corner * (Range * SinOuter), Color);
    }
}

FColor FLightDebug::GetFalseColor(int32 Stop)
{
    const int32 Index = FMath::Clamp(Stop, LowestStop - 1, HighestStop + 1) - (LowestStop - 1);
    return FColor::FromHex(FalseColors[Index]);
}

void FLightDebug::DrawCircle(MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B, float Radius)
{
    static constexpr int32 Segments = 32;
    const FColor Color = FColor::FromHex(RangeColor);
    FVector Previous = Center + A * Radius;
    for (int32 Index = 1; Index <= Segments; ++Index)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Index) / static_cast<float>(Segments);
        const FVector Point = Center + (A * FMath::Cos(Angle) + B * FMath::Sin(Angle)) * Radius;
        Renderer.DrawLine3D(Previous, Point, Color);
        Previous = Point;
    }
}

FString FLightDebug::Describe(const FLightProbe& Probe)
{
    return FString::Format("{:.4g} nits  EV {:.1f}  {:+.1f} stops", Probe.Luminance, Probe.Ev100, Probe.Stops);
}
