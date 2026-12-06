#include "Rendering/Library/FShadowCascades.h"

#include <bit>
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

TArray<FShadowCascade> FShadowCascades::Build(const FSceneView& View, float Aspect, bool bCacheFar)
{
    TArray<FShadowCascade> Cascades;
    if (!View.bSunShadows || View.Shadows.Distance <= 0.0f)
    {
        return Cascades;
    }
    const int32 Count = FMath::Clamp(View.Shadows.CascadeCount, 1, 4);
    const int32 Resolution = FMath::Max(View.Shadows.Resolution, 64);
    const float SafeAspect = FMath::Max(Aspect, 0.01f);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const bool bPerspective = View.Projection == ECameraProjection::Perspective;
    const bool bCache = bCacheFar && bPerspective && Count >= 2;

    // The light's axes, fixed by the sun alone, so the maps do not turn with the eye; while the farthest map is cached, every cascade uses its snapped sun, so near and far shadows agree
    const FVector LightForward = GetSunDirection(View, bCache);
    FVector LightRight;
    FVector LightDown;
    GetLightAxes(LightForward, LightRight, LightDown);

    // Each part of the view: with perspective, from the near clip outward; without, around the eye
    TArray<float> Starts;
    TArray<float> Ends;
    if (bPerspective)
    {
        const float Near = FMath::Max(View.NearClip, 1.0f);
        Ends = GetSplits(Near, FMath::Max(View.Shadows.Distance, Near + 1.0f), Count, View.Shadows.CascadeDistribution);
        Starts.Add(Near);
    }
    else
    {
        const float Half = View.Shadows.Distance * 0.5f;
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            Ends.Add(-Half + View.Shadows.Distance * static_cast<float>(Index) / static_cast<float>(Count));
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

        // The farthest cascade, when cached, sits around the eye
        if (bCache && Index == Count - 1)
        {
            Cascades.Add(BuildCached(View, Aspect));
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

FShadowCascade FShadowCascades::BuildCached(const FSceneView& View, float Aspect)
{
    const int32 Count = FMath::Clamp(View.Shadows.CascadeCount, 1, 4);
    if (!View.bSunShadows || View.Shadows.Distance <= 0.0f || View.Projection != ECameraProjection::Perspective || Count < 2)
    {
        return {};
    }

    // The sun's direction in tenths of a degree, so a sun that turns by less keeps the map
    FShadowCascade Cascade;
    Cascade.bCached = true;
    GetSunSteps(View, Cascade.LightDirection);
    const FVector LightForward = GetSunDirection(View, true);
    FVector LightRight;
    FVector LightDown;
    GetLightAxes(LightForward, LightRight, LightDown);

    // A sphere around the eye holds the whole view out to the shadow distance, whichever way the eye turns. A
    // cell is 1/16 of the box's width, and the eye moves at most half a cell from the box's middle, so the box
    // holds the sphere with 1/16 of its width to spare
    const int32 Resolution = FMath::Max(View.Shadows.Resolution, 64);
    const float SafeAspect = FMath::Max(Aspect, 0.01f);
    const float TanVertical = std::tan(FMath::DegreesToRadians(FMath::Clamp(View.FieldOfView, 1.0f, 170.0f)) * 0.5f);
    const float Distance = FMath::Max(View.Shadows.Distance, FMath::Max(View.NearClip, 1.0f) + 1.0f);
    const float Radius = Distance * FMath::Sqrt(1.0f + TanVertical * TanVertical * (1.0f + SafeAspect * SafeAspect));
    const float Usable = static_cast<float>(Resolution - 2 * EdgeTexels) / static_cast<float>(Resolution);
    Cascade.HalfWidth = Radius / (Usable - 0.0625f);
    Cascade.TexelSize = 2.0f * Cascade.HalfWidth / static_cast<float>(Resolution);
    Cascade.SplitDistance = Distance;

    // A cell is an even number of texels, so the box's edges stay on the world's texel grid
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

FVector FShadowCascades::GetSunDirection(const FSceneView& View, bool bSnapped)
{
    if (!bSnapped)
    {
        return View.SunDirection.GetSafeNormal().IsNearlyZero() ? FVector{0.0f, 0.0f, -1.0f} : View.SunDirection.GetSafeNormal();
    }
    int32 Steps[2];
    GetSunSteps(View, Steps);
    const float Yaw = FMath::DegreesToRadians(static_cast<float>(Steps[0]) * 0.1f);
    const float Pitch = FMath::DegreesToRadians(static_cast<float>(Steps[1]) * 0.1f);
    return {std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch)};
}

bool FShadowCascades::HasSameKey(const FShadowCascade& A, const FShadowCascade& B)
{
    return A.bCached && B.bCached && std::bit_cast<uint32>(A.HalfWidth) == std::bit_cast<uint32>(B.HalfWidth) && A.Cell[0] == B.Cell[0] && A.Cell[1] == B.Cell[1] && A.Cell[2] == B.Cell[2] && A.LightDirection[0] == B.LightDirection[0] && A.LightDirection[1] == B.LightDirection[1];
}

uint64 FShadowCascades::GetRegions(const FShadowCascade& Cascade, const FVector& EyeRelativeCenter, float Radius)
{
    // Across the map, clip space runs from -1 to 1 over twice the half width; the sphere's disc is grown by a texel, as filtering reads one texel past it
    float Clip[4];
    Cascade.ViewProjection.TransformPoint(EyeRelativeCenter, Clip);
    const float Reach = (FMath::Max(Radius, 0.0f) + Cascade.TexelSize) / FMath::Max(Cascade.HalfWidth, 1.0e-6f);
    const float Lowest[2] = {Clip[0] - Reach, Clip[1] - Reach};
    const float Highest[2] = {Clip[0] + Reach, Clip[1] + Reach};
    if (Highest[0] < -1.0f || Highest[1] < -1.0f || Lowest[0] > 1.0f || Lowest[1] > 1.0f)
    {
        return 0;
    }
    const auto ToRegion = [](float Value)
    {
        return FMath::Clamp(static_cast<int32>(std::floor((Value * 0.5f + 0.5f) * static_cast<float>(RegionsAcross))), 0, RegionsAcross - 1);
    };
    const int32 FirstColumn = ToRegion(Lowest[0]);
    const int32 LastColumn = ToRegion(Highest[0]);
    const int32 FirstRow = ToRegion(Lowest[1]);
    const int32 LastRow = ToRegion(Highest[1]);

    // One row's run of columns, repeated down the rows
    const uint64 Columns = ((1ull << (LastColumn - FirstColumn + 1)) - 1) << FirstColumn;
    uint64 Regions = 0;
    for (int32 Row = FirstRow; Row <= LastRow; ++Row)
    {
        Regions |= Columns << (Row * RegionsAcross);
    }
    return Regions;
}

void FShadowCascades::AddToRegions(TArrayView<uint64> Sums, uint64 Regions, uint64 Hash)
{
    ENGINE_CHECK(Sums.Num() == RegionCount);

    // Only the regions marked, lowest first, as most casters cover a few
    for (uint64 Left = Regions; Left != 0; Left &= Left - 1)
    {
        Sums[std::countr_zero(Left)] += Hash;
    }
}

uint64 FShadowCascades::GetChangedRegions(TArrayView<const uint64> Old, TArrayView<const uint64> New)
{
    ENGINE_CHECK(Old.Num() == RegionCount && New.Num() == RegionCount);
    uint64 Changed = 0;
    for (int32 Region = 0; Region < RegionCount; ++Region)
    {
        if (Old[Region] != New[Region])
        {
            Changed |= 1ull << Region;
        }
    }
    return Changed;
}

FShadowMapArea FShadowCascades::GetRegionArea(uint64 Regions, int32 Resolution, uint64& OutRegions)
{
    // The smallest run of rows and columns that holds every region in Regions
    OutRegions = 0;
    if (Regions == 0)
    {
        return {};
    }
    int32 FirstColumn = RegionsAcross;
    int32 LastColumn = -1;
    int32 FirstRow = RegionsAcross;
    int32 LastRow = -1;
    for (uint64 Left = Regions; Left != 0; Left &= Left - 1)
    {
        const int32 Region = std::countr_zero(Left);
        FirstColumn = FMath::Min(FirstColumn, Region % RegionsAcross);
        LastColumn = FMath::Max(LastColumn, Region % RegionsAcross);
        FirstRow = FMath::Min(FirstRow, Region / RegionsAcross);
        LastRow = FMath::Max(LastRow, Region / RegionsAcross);
    }
    const uint64 Columns = ((1ull << (LastColumn - FirstColumn + 1)) - 1) << FirstColumn;
    for (int32 Row = FirstRow; Row <= LastRow; ++Row)
    {
        OutRegions |= Columns << (Row * RegionsAcross);
    }

    // A region edge falls on a whole texel, rounded down, so the regions of a map whose side is not a multiple of theirs still cover it
    const auto ToTexels = [Resolution](int32 Edge)
    {
        return Edge * Resolution / RegionsAcross;
    };
    return {
        .Left = ToTexels(FirstColumn),
        .Top = ToTexels(FirstRow),
        .Width = ToTexels(LastColumn + 1) - ToTexels(FirstColumn),
        .Height = ToTexels(LastRow + 1) - ToTexels(FirstRow),
    };
}

FMatrix44 FShadowCascades::GetAreaViewProjection(const FShadowCascade& Cascade, const FShadowMapArea& Area, int32 Resolution)
{
    // Area's edges in clip space, which runs from -1 to 1 across the map, top to bottom
    const float Side = static_cast<float>(FMath::Max(Resolution, 1));
    const float Left = 2.0f * static_cast<float>(Area.Left) / Side - 1.0f;
    const float Right = 2.0f * static_cast<float>(Area.Left + FMath::Max(Area.Width, 1)) / Side - 1.0f;
    const float Top = 2.0f * static_cast<float>(Area.Top) / Side - 1.0f;
    const float Bottom = 2.0f * static_cast<float>(Area.Top + FMath::Max(Area.Height, 1)) / Side - 1.0f;

    // Scales and moves X and Y so those edges land on -1 and 1; depth stays
    FMatrix44 Crop;
    Crop.M[0][0] = 2.0f / (Right - Left);
    Crop.M[1][1] = 2.0f / (Bottom - Top);
    Crop.M[2][2] = 1.0f;
    Crop.M[3][0] = -(Right + Left) / (Right - Left);
    Crop.M[3][1] = -(Bottom + Top) / (Bottom - Top);
    Crop.M[3][3] = 1.0f;
    return Crop * Cascade.ViewProjection;
}

void FShadowCascades::GetSliceCorners(const FSceneView& View, float Aspect, float Near, float Far, FVector (&OutCorners)[8])
{
    const float TanVertical = std::tan(FMath::DegreesToRadians(FMath::Clamp(View.FieldOfView, 1.0f, 170.0f)) * 0.5f);
    const float TanHorizontal = TanVertical * FMath::Max(Aspect, 0.01f);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const FVector Right = View.Rotation.RotateVector(FVector::Right());
    const FVector Up = View.Rotation.RotateVector(FVector::Up());
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const float Depth = (Corner & 4) != 0 ? Far : Near;
        const float Across = (Corner & 1) != 0 ? Depth * TanHorizontal : -Depth * TanHorizontal;
        const float Upward = (Corner & 2) != 0 ? Depth * TanVertical : -Depth * TanVertical;
        OutCorners[Corner] = Forward * Depth + Right * Across + Up * Upward;
    }
}

int32 FShadowCascades::GetCasterPlanes(const FVector (&Corners)[8], const FVector& TowardSun, float Margin, float (&OutPlanes)[12][4])
{
    // The slice's middle lies inside every plane, which turns each one to face in. Past 12 planes the rest are left out, which only keeps more
    FVector Middle = FVector::Zero();
    for (const FVector& Corner : Corners)
    {
        Middle += Corner * 0.125f;
    }
    int32 Count = 0;
    const auto AddPlane = [&Middle, Margin, &OutPlanes, &Count](const FVector& Direction, const FVector& Point)
    {
        FVector Normal = Direction.GetSafeNormal();
        if (Count == 12 || Normal == FVector::Zero())
        {
            return;
        }
        if (FVector::DotProduct(Normal, Middle - Point) < 0.0f)
        {
            Normal = -Normal;
        }
        const float Plane[4] = {Normal.X, Normal.Y, Normal.Z, Margin - FVector::DotProduct(Normal, Point)};
        std::memcpy(OutPlanes[Count++], Plane, sizeof(Plane));
    };

    // Face Axis * 2 + Side holds the corners whose bit Axis is Side. A face turned from the sun bounds what shades the slice; one turned to it, or nearly along the light, does not
    bool bTurnedAway[6] = {};
    FVector FaceNormals[6];
    for (int32 Face = 0; Face < 6; ++Face)
    {
        const int32 Axis = Face / 2;
        const int32 Base = (Face % 2) << Axis;
        const int32 First = 1 << ((Axis + 1) % 3);
        const int32 Second = 1 << ((Axis + 2) % 3);
        FVector Normal = FVector::CrossProduct(Corners[Base | First] - Corners[Base], Corners[Base | Second] - Corners[Base]).GetSafeNormal();
        if (FVector::DotProduct(Normal, Middle - Corners[Base]) < 0.0f)
        {
            Normal = -Normal;
        }
        FaceNormals[Face] = Normal;
        bTurnedAway[Face] = FVector::DotProduct(Normal, TowardSun) > 1.0e-3f;
    }
    for (int32 Face = 0; Face < 6; ++Face)
    {
        if (bTurnedAway[Face])
        {
            AddPlane(FaceNormals[Face], Corners[(Face % 2) << (Face / 2)]);
        }
    }

    // Each edge between a face turned away and one that is not lies on the outline seen from the sun; the light through it bounds the rest
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            if ((Corner & (1 << Axis)) != 0)
            {
                continue;
            }
            const int32 FirstAxis = (Axis + 1) % 3;
            const int32 SecondAxis = (Axis + 2) % 3;
            const bool bFirst = bTurnedAway[FirstAxis * 2 + ((Corner >> FirstAxis) & 1)];
            const bool bSecond = bTurnedAway[SecondAxis * 2 + ((Corner >> SecondAxis) & 1)];
            if (bFirst != bSecond)
            {
                AddPlane(FVector::CrossProduct(Corners[Corner | (1 << Axis)] - Corners[Corner], TowardSun), Corners[Corner]);
            }
        }
    }
    return Count;
}

void FShadowCascades::GetSunSteps(const FSceneView& View, int32 (&OutSteps)[2])
{
    // Within half a degree of straight up or down, where the yaw swings wildly with tiny turns, the sun is snapped to the pole itself
    const FVector Sun = GetSunDirection(View, false);
    OutSteps[1] = static_cast<int32>(std::lround(FMath::RadiansToDegrees(std::asin(FMath::Clamp(Sun.Z, -1.0f, 1.0f))) * 10.0f));
    OutSteps[0] = static_cast<int32>(std::lround(FMath::RadiansToDegrees(std::atan2(Sun.Y, Sun.X)) * 10.0f));
    if (FMath::Abs(OutSteps[1]) >= 895)
    {
        OutSteps[0] = 0;
        OutSteps[1] = OutSteps[1] > 0 ? 900 : -900;
    }
}

void FShadowCascades::GetLightAxes(const FVector& Forward, FVector& OutRight, FVector& OutDown)
{
    const FVector Reference = FMath::Abs(Forward.Z) < 0.99f ? FVector::Up() : FVector::Forward();
    OutRight = FVector::CrossProduct(Reference, Forward).GetSafeNormal();
    OutDown = FVector::CrossProduct(OutRight, Forward);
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
