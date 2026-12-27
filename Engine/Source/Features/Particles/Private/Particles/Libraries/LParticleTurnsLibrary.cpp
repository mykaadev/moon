#include "Particles/Libraries/LParticleTurnsLibrary.h"

#include "Rendering/Types/FRenderParticles.h"

FVector LParticleTurnsLibrary::GetForward(const FParticleRange& Range)
{
    const FParticlePlace& Place = Range.Moment.Place;
    return (Place.bFlat ? Place.Up : Place.Forward).GetSafeNormal();
}

void LParticleTurnsLibrary::Set(FParticleRange& Range, int32 Index, const FVector& Facing, const FVector& Top)
{
    FRenderParticle Turned;
    Turned.SetAlong(Facing);
    Range.Facing[Index] = Facing;
    Range.ShownTurn[Index] = Turned.FindTurn(Top);
}

void LParticleTurnsLibrary::LieDown(FParticleRange& Range)
{
    const FVector Up = Range.Moment.Place.GetFlatFacing();
    const FVector Forward = GetForward(Range);
    FRenderParticle Lying;
    Lying.SetAlong(Up);
    const float Start = Lying.FindTurn(Forward);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        // Most lie as the effect does, and then the turn is found only once
        if (Range.Stretch[Index] > 0.0f)
        {
            Set(Range, Index, Range.Facing[Index], FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]));
            continue;
        }
        if (Range.Facing[Index] == Up)
        {
            Range.ShownTurn[Index] = Start;
        }
        else
        {
            Set(Range, Index, Range.Facing[Index], Forward);
        }
        Range.ShownTurn[Index] += Range.Turn[Index];
    }
}

void LParticleTurnsLibrary::Tumble(FParticleRange& Range)
{
    const FVector Up = Range.Moment.Place.GetFlatFacing();
    const FVector Forward = GetForward(Range);
    const FVector Aside = FVector::CrossProduct(Up, Forward);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const float Side = Range.Random[Index] * 2.0f * LMathLibrary::Pi;
        const float Over = Range.Turn[Index] * 2.0f * LMathLibrary::Pi;
        const FVector Edge = Forward * LMathLibrary::Cos(Side) + Aside * LMathLibrary::Sin(Side);
        Set(Range, Index, Up * LMathLibrary::Cos(Over) + FVector::CrossProduct(Edge, Up) * LMathLibrary::Sin(Over), Edge);
    }
}

void LParticleTurnsLibrary::PointAhead(FParticleRange& Range)
{
    const FVector Up = Range.Moment.Place.GetFlatFacing();
    const FVector Forward = GetForward(Range);
    for (int32 Index = 0; Index < Range.Count; ++Index)
    {
        const FVector Way = FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]).GetSafeNormal();
        const FVector Ahead = Way == FVector() ? Forward : Way;
        const FVector Above = Up - Ahead * FVector::DotProduct(Up, Ahead);
        const FVector Beside = Forward - Ahead * FVector::DotProduct(Forward, Ahead);
        Set(Range, Index, (Above.Length() > 0.01f ? Above : Beside).GetSafeNormal(), Ahead);
        Range.ShownTurn[Index] += Range.Turn[Index];
    }
}
