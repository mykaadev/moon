#include "Rendering/Library/FShadowCascades.h"

#include <cmath>
#include <cstring>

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

        // With perspective, the farthest cascade is cached
        if (bPerspective && Count >= 2 && Index == Count - 1)
        {
            Cascades.Add(BuildCached(View, Far, CornerSlope2, Resolution));
            continue;
        }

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
        SetProjection(Cascade, LightRight, LightDown, LightForward);
    }
    return Cascades;
}

bool FShadowCascades::HasSameKey(const FShadowCascade& A, const FShadowCascade& B)
{
    return A.bCached && B.bCached && A.HalfWidthBits == B.HalfWidthBits && A.Cell[0] == B.Cell[0] && A.Cell[1] == B.Cell[1] && A.Cell[2] == B.Cell[2] && A.LightDirection[0] == B.LightDirection[0] && A.LightDirection[1] == B.LightDirection[1];
}

FShadowCascade FShadowCascades::BuildCached(const FSceneView& View, float Distance, float CornerSlope2, int32 Resolution)
{
    // The sun's direction in tenths of a degree, so a sun that turns by less keeps the map
    const FVector Sun = View.SunDirection.GetSafeNormal().IsNearlyZero() ? FVector{0.0f, 0.0f, -1.0f} : View.SunDirection.GetSafeNormal();
    FShadowCascade Cascade;
    Cascade.bCached = true;
    Cascade.LightDirection[0] = static_cast<int32>(std::lround(FMath::RadiansToDegrees(std::atan2(Sun.Y, Sun.X)) * 10.0f));
    Cascade.LightDirection[1] = static_cast<int32>(std::lround(FMath::RadiansToDegrees(std::asin(FMath::Clamp(Sun.Z, -1.0f, 1.0f))) * 10.0f));
    const float Yaw = FMath::DegreesToRadians(static_cast<float>(Cascade.LightDirection[0]) * 0.1f);
    const float Pitch = FMath::DegreesToRadians(static_cast<float>(Cascade.LightDirection[1]) * 0.1f);
    const FVector LightForward{std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch)};
    const FVector Reference = FMath::Abs(LightForward.Z) < 0.99f ? FVector::Up() : FVector::Forward();
    const FVector LightRight = FVector::CrossProduct(Reference, LightForward).GetSafeNormal();
    const FVector LightDown = FVector::CrossProduct(LightRight, LightForward);

    // A sphere around the eye holds the whole view out to Distance, whichever way the eye turns. The box
    // holds it with an eighth of its width to spare, so the eye may move half a cell either way from the cell's middle
    const float Radius = Distance * FMath::Sqrt(1.0f + CornerSlope2);
    const float Usable = static_cast<float>(Resolution - 2 * EdgeTexels) / static_cast<float>(Resolution);
    Cascade.HalfWidth = Radius / (Usable - 0.125f);
    Cascade.TexelSize = 2.0f * Cascade.HalfWidth / static_cast<float>(Resolution);
    Cascade.MinCasterRadius = 0.5f * Cascade.TexelSize;
    Cascade.SplitDistance = Distance;
    std::memcpy(&Cascade.HalfWidthBits, &Cascade.HalfWidth, sizeof(Cascade.HalfWidthBits));

    // A cell is an even number of texels, an eighth of the box's width, so the box's edges stay on the world's texel grid
    const double Step = static_cast<double>(FMath::Max(2 * (Resolution / 32), 2)) * static_cast<double>(Cascade.TexelSize);
    const FVector Axes[3] = {LightRight, LightDown, LightForward};
    FVector Center = FVector::Zero();
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        const double Along = static_cast<double>(View.Eye.X) * Axes[Axis].X + static_cast<double>(View.Eye.Y) * Axes[Axis].Y + static_cast<double>(View.Eye.Z) * Axes[Axis].Z;
        const double Cell = std::floor(Along / Step);
        Cascade.Cell[Axis] = static_cast<int32>(Cell);
        Center = Center + Axes[Axis] * static_cast<float>((Cell + 0.5) * Step - Along);
    }
    Cascade.Center = Center;
    SetProjection(Cascade, LightRight, LightDown, LightForward);
    return Cascade;
}

void FShadowCascades::SetProjection(FShadowCascade& Cascade, const FVector& Right, const FVector& Down, const FVector& Forward)
{
    // The light's eye sits one box width before the sphere, so casters outside it still reach the map
    Cascade.DepthRange = 4.0f * Cascade.HalfWidth;
    const FVector LightEye = Cascade.Center - Forward * (3.0f * Cascade.HalfWidth);
    FMatrix44 LightView;
    const FVector Rows[3] = {Right, Down, Forward};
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
