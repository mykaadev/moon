#include "Rendering/Library/FLightCulling.h"

void FLightCulling::Select(TArray<FDrawLight>& Lights, const float (&Planes)[6][4], int32& OutDropped)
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
        float Sphere[4];
        GetBounds(Lights[Index], Sphere);
        bool bInside = true;
        for (const float (&Plane)[4] : Planes)
        {
            if (Plane[0] * Sphere[0] + Plane[1] * Sphere[1] + Plane[2] * Sphere[2] + Plane[3] < -Sphere[3])
            {
                bInside = false;
                break;
            }
        }
        if (bInside)
        {
            const float* const Position = Lights[Index].Position;
            Candidates.Add(
                {.Distance = Position[0] * Position[0] + Position[1] * Position[1] + Position[2] * Position[2],
                    .Index = Index});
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

void FLightCulling::GetBounds(const FDrawLight& Light, float (&OutSphere)[4])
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
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        OutSphere[Axis] = Light.Position[Axis] + Light.Direction[Axis] * Offset;
    }
    OutSphere[3] = Radius;
}
