#include "Rendering/Library/FLightCulling.h"

void FLightCulling::Select(TArray<FDrawLight>& Lights, const TStaticArray<FPlane, 6>& Planes, int32& OutDropped)
{
    // A light and its squared distance from the eye
    struct FCandidate final
    {
        /** Its squared distance from the eye */
        float Distance = 0.0f;

        /** Its place among the lights added */
        int32 Index = 0;
    };
    TArray<FCandidate> Candidates;
    for (int32 Index = 0; Index < Lights.Num(); ++Index)
    {
        const TStaticArray<float, 4> Sphere = GetBounds(Lights[Index]);
        const FVector Center = FVector(Sphere[0], Sphere[1], Sphere[2]);
        bool bInside = true;
        for (const FPlane& Plane : Planes)
        {
            if (Plane.GetDistance(Center) < -Sphere[3])
            {
                bInside = false;
                break;
            }
        }
        if (bInside)
        {
            FCandidate Candidate;
            Candidate.Distance = Lights[Index].Position.LengthSquared();
            Candidate.Index = Index;
            Candidates.Add(Candidate);
        }
    }

    // Nearest first; the order lights were added breaks ties, so the same lights win every frame
    Candidates.Sort([](const FCandidate& Left, const FCandidate& Right)
        { return Left.Distance != Right.Distance ? Left.Distance < Right.Distance : Left.Index < Right.Index; });
    const int32 Kept = FMath::Min(Candidates.Num(), MaxLights);
    OutDropped = Candidates.Num() - Kept;
    TArray<FDrawLight> Selected;
    Selected.Reserve(Kept);
    for (int32 Rank = 0; Rank < Kept; ++Rank)
    {
        Selected.Add(Lights[Candidates[Rank].Index]);
    }
    Lights = MoveTemp(Selected);
}

TStaticArray<float, 4> FLightCulling::GetBounds(const FDrawLight& Light)
{
    // A point light reaches its whole ball
    const float Range = Light.Range;
    float Offset = 0.0f;
    float Radius = Range;
    if (Light.CosOuter >= -1.0f)
    {
        // A spot light's cone is at most a half ball, whose fade may dip its cosine just below 0. A
        // wide cone's ball is centered on the rim's circle; a narrow one's passes through the tip and the rim
        const float Cosine = FMath::Max(Light.CosOuter, 0.0f);
        static constexpr float CosineOf45Degrees = 0.70710678f;
        if (Cosine <= CosineOf45Degrees)
        {
            Offset = Range * Cosine;
            Radius = Range * FMath::Sqrt(1.0f - Cosine * Cosine);
        }
        else
        {
            Offset = Range / (2.0f * Cosine);
            Radius = Offset;
        }
    }
    const FVector Center = Light.Position + Light.Direction * Offset;
    return {Center.X, Center.Y, Center.Z, Radius};
}
