#include "Particles/Types/FParticleGradient.h"

FColor FParticleGradient::Get(float Time) const
{
    if (Keys.IsEmpty())
    {
        return FColor::White();
    }
    int32 Next = 0;
    while (Next < Keys.Num() && Keys[Next].Time <= Time)
    {
        ++Next;
    }
    if (Next == 0 || Next == Keys.Num())
    {
        return Keys[LMathLibrary::Min(Next, Keys.Num() - 1)].Color;
    }
    const FParticleGradientKey& From = Keys[Next - 1];
    const FParticleGradientKey& To = Keys[Next];
    return FColor::Lerp(From.Color, To.Color, (Time - From.Time) / LMathLibrary::Max(To.Time - From.Time, 1.0e-6f));
}
