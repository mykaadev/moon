#include "Rendering/Library/FShadowCascades.h"

#include <cmath>

TArray<float> FShadowCascades::GetSplits(float Near, float Far, int32 Count, float Distribution)
{
    const float Start = FMath::Max(Near, 1.0f);
    const float End = FMath::Max(Far, Start + 1.0f);
    const float Blend = FMath::Clamp(Distribution, 0.0f, 1.0f);
    TArray<float> Splits;
    for (int32 Index = 1; Index <= Count; ++Index)
    {
        const float Fraction = static_cast<float>(Index) / static_cast<float>(Count);
        const float Even = Start + (End - Start) * Fraction;
        const float Growing = Start * std::pow(End / Start, Fraction);
        Splits.Add(FMath::Lerp(Even, Growing, Blend));
    }
    Splits.Last() = End;
    return Splits;
}

TArray<FShadowCascade> FShadowCascades::Build(const FSceneView& View, float Aspect)
{
    TArray<FShadowCascade> Cascades;
    if (!View.bSunShadows || View.ShadowDistance <= 0.0f)
    {
        return Cascades;
    }
    const int32 Count = FMath::Clamp(View.ShadowCascades, 1, 4);
    const int32 Resolution = FMath::Max(View.ShadowResolution, 64);
    const float SafeAspect = FMath::Max(Aspect, 0.01f);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const bool bPerspective = View.Projection == ECameraProjection::Perspective;

    // The light's axes, fixed by the sun alone, so the maps do not turn with the eye
    const FVector LightForward = View.SunDirection.GetSafeNormal().IsNearlyZero() ? FVector{0.0f, 0.0f, -1.0f} : View.SunDirection.GetSafeNormal();
    const FVector Reference = FMath::Abs(LightForward.Z) < 0.99f ? FVector::Up() : FVector::Forward();
    const FVector LightRight = FVector::CrossProduct(Reference, LightForward).GetSafeNormal();
    const FVector LightDown = FVector::CrossProduct(LightRight, LightForward);

    // Each part of the view: with perspective, from the near clip outward; without, around the eye
    TArray<float> Starts;
    TArray<float> Ends;
    if (bPerspective)
    {
        const float Near = FMath::Max(View.NearClip, 1.0f);
        Ends = GetSplits(Near, FMath::Max(View.ShadowDistance, Near + 1.0f), Count, View.ShadowCascadeDistribution);
        Starts.Add(Near);
    }
    else
    {
        const float Half = View.ShadowDistance * 0.5f;
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            Ends.Add(-Half + View.ShadowDistance * static_cast<float>(Index) / static_cast<float>(Count));
        }
        Starts.Add(-Half);
    }
    for (int32 Index = 1; Index < Count; ++Index)
    {
        Starts.Add(Ends[Index - 1]);
    }

    const float TanVertical = std::tan(FMath::DegreesToRadians(FMath::Clamp(View.FieldOfView, 1.0f, 170.0f)) * 0.5f);
    const float CornerSlope2 = TanVertical * TanVertical * (1.0f + SafeAspect * SafeAspect);
    const float Shorter = FMath::Max(View.ViewSize, 1.0f);
    const float HalfWidth = (SafeAspect >= 1.0f ? Shorter * SafeAspect : Shorter) * 0.5f;
    const float HalfHeight = (SafeAspect >= 1.0f ? Shorter : Shorter / SafeAspect) * 0.5f;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Near = Starts[Index];
        const float Far = Ends[Index];

        // The smallest sphere around the part: its center lies on the view's axis
        float Depth = 0.0f;
        float Radius = 0.0f;
        if (bPerspective)
        {
            Depth = FMath::Min((Far + Near) * (1.0f + CornerSlope2) * 0.5f, Far);
            Radius = FMath::Sqrt((Far - Depth) * (Far - Depth) + Far * Far * CornerSlope2);
        }
        else
        {
            Depth = (Near + Far) * 0.5f;
            const float HalfDepth = (Far - Near) * 0.5f;
            Radius = FMath::Sqrt(HalfWidth * HalfWidth + HalfHeight * HalfHeight + HalfDepth * HalfDepth);
        }

        // The box leaves room at its edges for filtering, and moves by whole texels in the world
        FShadowCascade& Cascade = Cascades.Emplace();
        Cascade.HalfWidth = Radius * static_cast<float>(Resolution) / static_cast<float>(Resolution - 2 * EdgeTexels);
        Cascade.TexelSize = 2.0f * Cascade.HalfWidth / static_cast<float>(Resolution);
        Cascade.MinCasterRadius = 0.5f * Cascade.TexelSize;
        Cascade.SplitDistance = Far;
        const FVector Center = Forward * Depth;
        const double Texel = static_cast<double>(Cascade.TexelSize);
        const auto SnapOffset = [Texel, &View, &Center](const FVector& Axis)
        {
            const double Along = static_cast<double>(FVector::DotProduct(View.Eye, Axis)) + static_cast<double>(FVector::DotProduct(Center, Axis));
            return static_cast<float>(std::floor(Along / Texel) * Texel - Along);
        };
        Cascade.Center = Center + LightRight * SnapOffset(LightRight) + LightDown * SnapOffset(LightDown);

        // The light's eye sits one box width before the sphere, so casters outside it still reach the map
        Cascade.DepthRange = 4.0f * Cascade.HalfWidth;
        const FVector LightEye = Cascade.Center - LightForward * (3.0f * Cascade.HalfWidth);
        FMatrix44 LightView;
        const FVector Rows[3] = {LightRight, LightDown, LightForward};
        for (int32 Row = 0; Row < 3; ++Row)
        {
            LightView.M[0][Row] = Rows[Row].X;
            LightView.M[1][Row] = Rows[Row].Y;
            LightView.M[2][Row] = Rows[Row].Z;
            LightView.M[3][Row] = -FVector::DotProduct(Rows[Row], LightEye);
        }
        LightView.M[3][3] = 1.0f;
        Cascade.ViewProjection = FMatrix44::Orthographic(2.0f * Cascade.HalfWidth, 2.0f * Cascade.HalfWidth, 0.0f, Cascade.DepthRange) * LightView;
    }
    return Cascades;
}
