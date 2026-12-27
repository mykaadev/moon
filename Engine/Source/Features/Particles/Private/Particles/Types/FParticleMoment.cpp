#include "Particles/Types/FParticleMoment.h"

bool FParticleMoment::Passes(float Seconds) const
{
    const float End = Time + DeltaTime;
    return (Seconds >= Time && Seconds < End) || (bLoops && Seconds + Duration >= Time && Seconds + Duration < End);
}

float FParticleMoment::GetValue(FStringView Name, float Otherwise) const
{
    for (const FEffectValue& Value : Values)
    {
        if (Value.Name == Name)
        {
            return Value.Number;
        }
    }
    return Otherwise;
}

FVector FParticleMoment::PickWay() const
{
    const float Angle = Random->FloatInRange(0.0f, 2.0f * LMathLibrary::Pi);
    if (Place.bFlat)
    {
        return FVector(0.0f, LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle));
    }
    const float Height = Random->FloatInRange(-1.0f, 1.0f);
    const float Around = LMathLibrary::Sqrt(LMathLibrary::Max(1.0f - Height * Height, 0.0f));
    return FVector(Around * LMathLibrary::Cos(Angle), Around * LMathLibrary::Sin(Angle), Height);
}

FVector FParticleMoment::PickWay(const FVector& Way, float Degrees) const
{
    const float Most = LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(Degrees, 0.0f, 180.0f));
    if (Place.bFlat)
    {
        const float Angle = LMathLibrary::Atan2(Way.Z, Way.Y) + Random->FloatInRange(-1.0f, 1.0f) * Most;
        return FVector(0.0f, LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle));
    }

    // Each part of the round cap around Way is as likely as any other
    const FVector Along = Way.GetSafeNormal();
    const float Height = LMathLibrary::Lerp(LMathLibrary::Cos(Most), 1.0f, Random->Fraction());
    const float Around = LMathLibrary::Sqrt(LMathLibrary::Max(1.0f - Height * Height, 0.0f));
    const float Angle = Random->FloatInRange(0.0f, 2.0f * LMathLibrary::Pi);
    const FVector Side = FVector::CrossProduct(Along, LMathLibrary::Abs(Along.Z) < 0.9f ? FVector::Up() : FVector::Forward()).GetSafeNormal();
    return Along * Height + (Side * LMathLibrary::Cos(Angle) + FVector::CrossProduct(Along, Side) * LMathLibrary::Sin(Angle)) * Around;
}
