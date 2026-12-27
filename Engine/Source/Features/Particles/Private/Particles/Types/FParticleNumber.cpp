#include "Particles/Types/FParticleNumber.h"

#include "Particles/Types/FParticleMoment.h"

float FParticleNumber::Get(const FParticleMoment& Moment, float Random) const
{
    switch (Kind)
    {
    case EParticleNumber::Fixed:   return From;
    case EParticleNumber::Between: return LMathLibrary::Lerp(From, To, Random);
    case EParticleNumber::Curve:   return Curve.Evaluate(Moment.GetShare());
    case EParticleNumber::Value:   return Moment.GetValue(Name, From);
    }
    return From;
}

void FParticleNumber::Fill(const FParticleMoment& Moment, float* Out, int32 Count) const
{
    const bool bEach = Kind == EParticleNumber::Between;
    const float Same = bEach ? 0.0f : Get(Moment, 0.0f);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Out[Index] = bEach ? Get(Moment, Moment.Random->Fraction()) : Same;
    }
}
