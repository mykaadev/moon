#include "Rendering/Libraries/LFlatLightsLibrary.h"

#include "Rendering/Types/FRenderFrame.h"
#include "World/Solids/Interfaces/ISolids.h"

// At this many lux, times 2 to the exposure value, a sprite looks as its texture is. A white surface then sends the brightest light that a
// camera keeps in a 3D scene
static constexpr float LuxAtZero = 1.2f * LMathLibrary::Pi;

/** Above 0 when To is counterclockwise from From */
static float Cross(FVector2 From, FVector2 To)
{
    return From.X * To.Y - From.Y * To.X;
}

bool LFlatLightsLibrary::AreLit(const FRenderFrame& Frame)
{
    return Frame.Plane.bFlat && Frame.Scene.Look.IsPicture() && (Frame.Found.bAny || !Frame.Lights.IsEmpty());
}

FFlatLights LFlatLightsLibrary::Make(const FRenderFrame& Frame, FVector2 Min, FVector2 Max)
{
    FFlatLights Made;
    Made.Plane = Frame.Plane;
    Made.Min = Min;
    Made.Max = Max;
    Made.Fog = Frame.FlatFog;
    if (!AreLit(Frame))
    {
        // Everything shows as its texture is, and the fog in its own color
        Made.Even = FLinearColor(1.0f, 1.0f, 1.0f);
        return Made;
    }
    if (Frame.Found.bAny)
    {
        // A sky of one brightness gives pi times its nits in lux
        Made.Even = Frame.Scene.SkyLight * LMathLibrary::Pi;
        Made.Sun = Frame.Scene.SunLight;
        Made.ToSun = Frame.Plane.ToPlane((-Frame.Scene.SunDirection).GetSafeNormal());
    }
    for (const FRenderLight& Light : Frame.Lights)
    {
        const FVector2 Position = Frame.Plane.ToPlane(Light.Position);
        const FVector2 Nearest = FVector2(LMathLibrary::Clamp(Position.X, Min.X, Max.X), LMathLibrary::Clamp(Position.Y, Min.Y, Max.Y));
        if ((Nearest - Position).LengthSquared() >= Light.Range * Light.Range)
        {
            continue;
        }
        FFlatLight& Flat = Made.Each.Emplace();
        const FVector2 Way = Frame.Plane.ToPlane(Light.Direction);
        Flat.Position = Position;
        Flat.Depth = Frame.Plane.GetDepth(Light.Position);
        Flat.Range = Light.Range;
        Flat.Direction = FVector(Way.X, Way.Y, Frame.Plane.GetDepth(Light.Direction));
        Flat.Height = LMathLibrary::Max(Light.Flat.Height, 1.0f);
        Flat.Size = Light.Flat.Size;
        Flat.Intensity = Light.Intensity;
        Flat.CosInner = Light.CosInner;
        Flat.CosOuter = Light.CosOuter;
        if (Light.Flat.bCastShadows)
        {
            Flat.FirstCloseness = Made.Closeness.Num();
            Made.Closeness.SetNum(Made.Closeness.Num() + 2 * FFlatLights::Ways, 0.0f);
        }
    }
    return Made;
}

void LFlatLightsLibrary::AddShadows(TArrayView<const FSolidBody> Bodies, float Alpha, FFlatLights& Lights)
{
    for (const FSolidBody& Body : Bodies)
    {
        const TArray<FVector2> Corners = GetOutline(Body, Alpha, Lights.Plane);
        FVector2 Min = Corners[0];
        FVector2 Max = Corners[0];
        for (const FVector2 Corner : Corners)
        {
            Min = FVector2(LMathLibrary::Min(Min.X, Corner.X), LMathLibrary::Min(Min.Y, Corner.Y));
            Max = FVector2(LMathLibrary::Max(Max.X, Corner.X), LMathLibrary::Max(Max.Y, Corner.Y));
        }
        for (const FFlatLight& Light : Lights.Each)
        {
            const FVector2 Nearest = FVector2(LMathLibrary::Clamp(Light.Position.X, Min.X, Max.X), LMathLibrary::Clamp(Light.Position.Y, Min.Y, Max.Y));
            if (Light.FirstCloseness != IndexNone && (Nearest - Light.Position).LengthSquared() < Light.Range * Light.Range)
            {
                AddShadow(Corners, Light, &Lights.Closeness[Light.FirstCloseness]);
            }
        }
    }
}

TArray<FVector2> LFlatLightsLibrary::GetOutline(const FSolidBody& Body, float Alpha, const FScenePlane& Plane)
{
    static constexpr int32 RoundCorners = 24;
    const FTransform Place = FTransform::Blend(Body.Before, Body.Now, Alpha);
    const FVector2 Middle = Plane.ToPlane(Place.Location);
    TArray<FVector2> Corners;
    if (Body.Radius > 0.0f)
    {
        for (int32 Corner = 0; Corner < RoundCorners; ++Corner)
        {
            Corners.Add(Middle + FVector2::FromAngle(2.0f * LMathLibrary::Pi * static_cast<float>(Corner) / RoundCorners) * Body.Radius);
        }
        return Corners;
    }

    // Of the three sides of a box, the one that points most off the plane does not show
    const FVector Sides[3] = {Place.Rotation.RotateVector(FVector::Forward()), Place.Rotation.RotateVector(FVector::Right()), Place.Rotation.RotateVector(FVector::Up())};
    const float Halves[3] = {Body.HalfSize.X, Body.HalfSize.Y, Body.HalfSize.Z};
    int32 Off = 0;
    for (int32 Side = 1; Side < 3; ++Side)
    {
        Off = LMathLibrary::Abs(Plane.GetDepth(Sides[Side])) > LMathLibrary::Abs(Plane.GetDepth(Sides[Off])) ? Side : Off;
    }
    const FVector2 One = Plane.ToPlane(Sides[(Off + 1) % 3]) * Halves[(Off + 1) % 3];
    const FVector2 Other = Plane.ToPlane(Sides[(Off + 2) % 3]) * Halves[(Off + 2) % 3];
    const FVector2 Across = Cross(One, Other) > 0.0f ? Other : -Other;
    Corners.Add(Middle - One - Across);
    Corners.Add(Middle + One - Across);
    Corners.Add(Middle + One + Across);
    Corners.Add(Middle - One + Across);
    return Corners;
}

void LFlatLightsLibrary::AddShadow(TArrayView<const FVector2> Corners, const FFlatLight& Light, float* Closeness)
{
    static constexpr float ToWays = static_cast<float>(FFlatLights::Ways) / (2.0f * LMathLibrary::Pi);

    // The way that each number stands for, once and for all
    static const TArray<FVector2> Ways = []
    {
        TArray<FVector2> Made;
        for (int32 Way = 0; Way < FFlatLights::Ways; ++Way)
        {
            Made.Add(FVector2::FromAngle(static_cast<float>(Way) / ToWays));
        }
        return Made;
    }();

    // A light that has all edges at its far side is inside
    const auto GetAcross = [&Light, Corners](int32 Corner)
    {
        const FVector2 From = Corners[Corner] - Light.Position;
        return Cross(From, Corners[(Corner + 1) % Corners.Num()] - Corners[Corner]);
    };
    bool bInside = true;
    for (int32 Corner = 0; Corner < Corners.Num(); ++Corner)
    {
        bInside = bInside && GetAcross(Corner) > 0.0f;
    }
    if (bInside)
    {
        return;
    }
    for (int32 Corner = 0; Corner < Corners.Num(); ++Corner)
    {
        const float Turn = GetAcross(Corner);
        if (Turn == 0.0f)
        {
            continue;
        }

        // Counterclockwise from one corner to the other, less than half around. Seen so, the edges at the near side go backwards
        const bool bFar = Turn > 0.0f;
        const float Share = 1.0f / LMathLibrary::Max(LMathLibrary::Abs(Turn), 1.0e-3f);
        float* const Kept = bFar ? Closeness : Closeness + FFlatLights::Ways;
        const FVector2 From = Corners[bFar ? Corner : (Corner + 1) % Corners.Num()] - Light.Position;
        const FVector2 To = Corners[bFar ? (Corner + 1) % Corners.Num() : Corner] - Light.Position;
        const FVector2 Along = To - From;
        const float Start = LMathLibrary::Atan2(From.Y, From.X) * ToWays;
        float Stop = LMathLibrary::Atan2(To.Y, To.X) * ToWays;
        Stop += Stop < Start ? static_cast<float>(FFlatLights::Ways) : 0.0f;
        for (int32 Way = static_cast<int32>(LMathLibrary::Ceil(Start)); static_cast<float>(Way) <= Stop; ++Way)
        {
            const int32 Index = Way & (FFlatLights::Ways - 1);
            const float Facing = Cross(Ways[Index], Along);
            Kept[Index] = LMathLibrary::Max(Kept[Index], Facing * Share);
        }
    }
}

FLinearColor LFlatLightsLibrary::GetLight(const FFlatLights& Lights, FVector2 At)
{
    FLinearColor Sum = Lights.Even + Lights.Sun;
    for (const FFlatLight& Light : Lights.Each)
    {
        // As the shader FlatLight works it out for a flat sprite
        const FVector2 Offset = At - Light.Position;
        const float Ratio = Offset.LengthSquared() / (Light.Range * Light.Range);
        const float Window = LMathLibrary::Max(1.0f - Ratio * Ratio, 0.0f);
        const FVector Way = FVector(Offset.X, Offset.Y, -Light.Depth);
        const float Cosine = FVector::DotProduct(Way, Light.Direction) / LMathLibrary::Max(Way.Length(), 1.0e-2f);
        const float Cone = LMathLibrary::Clamp((Cosine - Light.CosOuter) / (Light.CosInner - Light.CosOuter), 0.0f, 1.0f);
        Sum = Sum + Light.Intensity * (10000.0f / (Offset.LengthSquared() + Light.Height * Light.Height) * Window * Window * Cone * Cone);
    }
    return Sum;
}

float LFlatLightsLibrary::Measure(const FFlatLights& Lights, FVector2 Min, FVector2 Max)
{
    // The mean of the squares, so that a lamp in a dark place counts for more than the dark around it
    static constexpr int32 Across = 8;
    float Sum = 0.0f;
    for (int32 Index = 0; Index < Across * Across; ++Index)
    {
        const FVector2 Share = FVector2(static_cast<float>(Index % Across) + 0.5f, static_cast<float>(Index / Across) + 0.5f) / static_cast<float>(Across);
        const FLinearColor Light = GetLight(Lights, FVector2(LMathLibrary::Lerp(Min.X, Max.X, Share.X), LMathLibrary::Lerp(Min.Y, Max.Y, Share.Y)));
        const float Brightness = Light.R * 0.2126f + Light.G * 0.7152f + Light.B * 0.0722f;
        Sum += Brightness * Brightness;
    }
    return LMathLibrary::Log2(LMathLibrary::Max(LMathLibrary::Sqrt(Sum / (Across * Across)), 1.0e-6f) / LuxAtZero);
}

float LFlatLightsLibrary::GetScale(float Ev)
{
    return 1.0f / (LuxAtZero * LMathLibrary::Pow(2.0f, Ev));
}
