#include "ProceduralContent/Carving/Libraries/LTubesLibrary.h"

#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"

namespace
{
    /** The seeds of a walk's bends sideways and up, and of its radius */
    constexpr uint64 YawSalt = 1;
    constexpr uint64 PitchSalt = 2;
    constexpr uint64 RadiusSalt = 3;

    /** The distance from a point to an empty tube */
    constexpr float FarAway = 1.0e30f;

    /** Angle in degrees brought to -180 to 180 */
    float Unwind(float Degrees)
    {
        return Degrees - 360.0f * LMathLibrary::Floor((Degrees + 180.0f) / 360.0f);
    }

    /** The direction of Yaw and Pitch, in degrees */
    FVector GetDirection(float Yaw, float Pitch)
    {
        const float YawRadians = LMathLibrary::DegreesToRadians(Yaw);
        const float PitchRadians = LMathLibrary::DegreesToRadians(Pitch);
        const float Flat = LMathLibrary::Cos(PitchRadians);
        return FVector(Flat * LMathLibrary::Cos(YawRadians), Flat * LMathLibrary::Sin(YawRadians), LMathLibrary::Sin(PitchRadians));
    }
}

TArray<FTubePoint> LTubesLibrary::Walk(const FVector& Start, const FVector& Direction, const FTubeSettings& Settings, uint64 Seed,
    const FTubeSteer& Steer, const FTubeContinue& Continue)
{
    TArray<FTubePoint> Tube;
    const float Step = LMathLibrary::Max(Settings.Step, 1.0f);
    const float Length = LMathLibrary::Max(Settings.Length, 0.0f);
    const float BendLength = LMathLibrary::Max(Settings.BendLength, 1.0f);
    const FVector Heading = Direction.IsNearlyZero() ? FVector::Forward() : Direction.GetSafeNormal();
    float Yaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(Heading.Y, Heading.X));
    float Pitch = LMathLibrary::Clamp(LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(Heading.Z, -1.0f, 1.0f))), -Settings.MaxPitch, Settings.MaxPitch);
    const float TaperLength = LMathLibrary::Min(Settings.Radius * 4.0f, Length * 0.5f);

    FVector Location = Start;
    float Along = 0.0f;
    while (true)
    {
        // The radius swells and narrows over twice the bend length, and eases to a point at the ends
        float Radius = Settings.Radius
                       * (1.0f + Settings.RadiusVariation * LNoiseLibrary::Gradient(LSeedLibrary::Combine(Seed, RadiusSalt), FVector2(Along / (BendLength * 2.0f), 0.5f)));
        if (Settings.bTaper && TaperLength > 0.0f)
        {
            const float Ease = LMathLibrary::Clamp(LMathLibrary::Min(Along, Length - Along) / TaperLength, 0.0f, 1.0f);
            Radius *= Ease * (2.0f - Ease);
        }
        FTubePoint Point;
        Point.Location = Location;
        Point.Radius = LMathLibrary::Max(Radius, 0.0f);
        Tube.Add(Point);
        if (Along >= Length || (Continue && !Continue(Point)))
        {
            break;
        }

        // It bends by a smooth noise along its length, then toward where the steer points
        const float Move = LMathLibrary::Min(Step, Length - Along);
        const float MostTurn = Settings.Turn * Move / 100.0f;
        Yaw += LNoiseLibrary::Gradient(LSeedLibrary::Combine(Seed, YawSalt), FVector2(Along / BendLength, 0.5f)) * MostTurn;
        if (Settings.MaxPitch > 0.0f)
        {
            Pitch += LNoiseLibrary::Gradient(LSeedLibrary::Combine(Seed, PitchSalt), FVector2(Along / BendLength, 0.5f)) * MostTurn;
        }
        if (Steer)
        {
            const FVector Want = Steer(Location);
            if (!Want.IsNearlyZero())
            {
                const FVector WantDirection = Want.GetSafeNormal();
                const float MostSteer = Settings.Steering * Move / 100.0f;
                const float WantYaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(WantDirection.Y, WantDirection.X));
                Yaw += LMathLibrary::Clamp(Unwind(WantYaw - Yaw), -MostSteer, MostSteer);
                const float WantPitch = LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(WantDirection.Z, -1.0f, 1.0f)));
                Pitch += LMathLibrary::Clamp(WantPitch - Pitch, -MostSteer, MostSteer);
            }
        }
        Yaw = Unwind(Yaw);
        Pitch = LMathLibrary::Clamp(Pitch, -Settings.MaxPitch, Settings.MaxPitch);
        Location += GetDirection(Yaw, Pitch) * Move;
        Along = Move < Step ? Length : Along + Move;
    }
    return Tube;
}

float LTubesLibrary::GetDistance(TArrayView<const FTubePoint> Tube, const FVector& Point)
{
    return Find(Tube, Point, false).Distance;
}

FTubeNearest LTubesLibrary::FindNearest(TArrayView<const FTubePoint> Tube, const FVector& Point)
{
    return Find(Tube, Point, false);
}

FTubeNearest LTubesLibrary::FindNearestFlat(TArrayView<const FTubePoint> Tube, FVector2 Point)
{
    return Find(Tube, FVector(Point.X, Point.Y, 0.0f), true);
}

void LTubesLibrary::GetBounds(TArrayView<const FTubePoint> Tube, FVector& OutMin, FVector& OutMax)
{
    OutMin = FVector::Zero();
    OutMax = FVector::Zero();
    for (int32 Index = 0; Index < Tube.Num(); ++Index)
    {
        const FVector Reach = FVector::One() * Tube[Index].Radius;
        const FVector Low = Tube[Index].Location - Reach;
        const FVector High = Tube[Index].Location + Reach;
        OutMin = Index == 0 ? Low : FVector::Min(OutMin, Low);
        OutMax = Index == 0 ? High : FVector::Max(OutMax, High);
    }
}

FTubeNearest LTubesLibrary::Find(TArrayView<const FTubePoint> Tube, const FVector& Point, bool bFlat)
{
    FTubeNearest Nearest;
    Nearest.Distance = FarAway;
    if (Tube.IsEmpty())
    {
        return Nearest;
    }
    const auto Flatten = [bFlat](const FVector& Location) { return bFlat ? FVector(Location.X, Location.Y, 0.0f) : Location; };
    const FVector Target = Flatten(Point);
    float Walked = 0.0f;
    for (int32 Index = 0; Index < Tube.Num(); ++Index)
    {
        // The segment from this point to the next; the last point alone is a sphere
        const FTubePoint& From = Tube[Index];
        const FTubePoint& To = Tube[LMathLibrary::Min(Index + 1, Tube.Num() - 1)];
        const FVector Start = Flatten(From.Location);
        const FVector Segment = Flatten(To.Location) - Start;
        const float SegmentSquared = FVector::DotProduct(Segment, Segment);
        const float Share = SegmentSquared > 0.0f ? LMathLibrary::Clamp(FVector::DotProduct(Target - Start, Segment) / SegmentSquared, 0.0f, 1.0f) : 0.0f;
        const FVector Middle = Start + Segment * Share;
        const float Radius = LMathLibrary::Lerp(From.Radius, To.Radius, Share);
        const float Distance = (Target - Middle).Length() - Radius;
        const float SegmentLength = LMathLibrary::Sqrt(SegmentSquared);
        if (Distance < Nearest.Distance)
        {
            Nearest.Distance = Distance;
            Nearest.Along = Walked + SegmentLength * Share;
            Nearest.Radius = Radius;
            Nearest.Middle = From.Location + (To.Location - From.Location) * Share;
        }
        Walked += SegmentLength;
    }
    return Nearest;
}
