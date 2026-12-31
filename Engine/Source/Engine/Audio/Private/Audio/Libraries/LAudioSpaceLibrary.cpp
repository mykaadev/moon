#include "Audio/Libraries/LAudioSpaceLibrary.h"

// How close a sound is still on one side, in centimeters: one in the middle of the head is on none
static constexpr float HeadSize = 40.0f;

// How much later the far ear hears what comes straight from the side, in seconds
static constexpr float LongestEarDelay = 0.00066f;

// What is left of the high tones at the far ear, and of what comes from behind, in Hz
static constexpr float FarEarCutoff = 2500.0f;
static constexpr float BehindCutoff = 8000.0f;

// How much softer the far ear hears
static constexpr float FarEarLoss = 0.55f;

/** The tone that is Share of the way from none lost to Cutoff. The ear hears steps of tones, not amounts */
static float GetCutoff(float Cutoff, float Share)
{
    static constexpr float Highest = 20000.0f;
    return Highest * LMathLibrary::Pow(Cutoff / Highest, LMathLibrary::Clamp(Share, 0.0f, 1.0f));
}

float LAudioSpaceLibrary::GetDistance(const FSoundListener& Listener, const FVector& From)
{
    const FVector Way = From - Listener.Place;
    return Listener.Plane.bFlat ? Listener.Plane.ToPlane(Way).Length() : Way.Length();
}

FVector LAudioSpaceLibrary::GetWay(const FSoundListener& Listener, const FVector& From)
{
    const FVector World = From - Listener.Place;
    if (Listener.Plane.bFlat)
    {
        const FVector2 Aside = Listener.Plane.ToPlane(World);
        return FVector(EarsBefore, Aside.X, Aside.Y).GetSafeNormal();
    }

    // The closer it is to the middle of the head, the more it is ahead, so it does not jump from one side to the other
    const FVector Way = Listener.Rotation.Inverse().RotateVector(World);
    const float Close = LMathLibrary::Max(HeadSize - Way.Length(), 0.0f);
    return FVector(Way.X + Close, Way.Y, Way.Z).GetSafeNormal();
}

float LAudioSpaceLibrary::GetAttenuation(float Distance, const FSoundReach& Reach)
{
    const float Span = LMathLibrary::Max(Reach.Far - Reach.Near, 1.0f);
    const float Fade = LMathLibrary::Clamp((Distance - Reach.Near) / Span, 0.0f, 1.0f);
    return (1.0f - Fade) * (1.0f - Fade);
}

void LAudioSpaceLibrary::GetEars(const FVector& Way, bool bHeadphones, FEarHearing& OutLeft, FEarHearing& OutRight)
{
    const float Side = LMathLibrary::Clamp(Way.Y, -1.0f, 1.0f);
    const float Behind = LMathLibrary::Max(-Way.X, 0.0f);
    if (!bHeadphones)
    {
        // Equal power: the squares of the two volumes add up to 1, so it is as loud on each side as in the middle
        const float Angle = (Side + 1.0f) * LMathLibrary::Pi * 0.25f;
        OutLeft = FEarHearing(LMathLibrary::Cos(Angle), 0.0f, GetCutoff(BehindCutoff, Behind));
        OutRight = FEarHearing(LMathLibrary::Sin(Angle), 0.0f, OutLeft.Cutoff);
        return;
    }
    const auto GetEar = [Behind](float Away)
    {
        // The head is between the sound and the ear on the other side
        const float Far = LMathLibrary::Max(Away, 0.0f);
        return FEarHearing(0.8f * (1.0f - FarEarLoss * Far), LongestEarDelay * Far,
            LMathLibrary::Min(GetCutoff(FarEarCutoff, Far), GetCutoff(BehindCutoff, Behind)));
    };
    OutLeft = GetEar(Side);
    OutRight = GetEar(-Side);
}
