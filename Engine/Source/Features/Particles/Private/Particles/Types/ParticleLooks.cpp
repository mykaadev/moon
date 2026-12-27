#include "Particles/Types/ParticleLooks.h"

#include "Rendering/Types/FRenderParticles.h"

void FParticleSpriteLook::Describe(FRenderParticles& Out) const
{
    Out.Texture = Texture;
    Out.Columns = LMathLibrary::Clamp(Columns, 1, 16);
    Out.Rows = LMathLibrary::Clamp(Rows, 1, 16);
    Out.Aspect = Aspect;
    Out.bBlendsFrames = bBlendPictures && Pictures != EParticlePictures::Random;
    Out.bAdds = Blend == EParticleBlend::Add;
    Out.bLit = Light == EParticleLight::Scene;
    Out.Brightness = Brightness;
    Out.Softness = Softness;
}

void FParticleSpriteLook::Show(FParticleRange& Range) const
{
    const float Count = static_cast<float>(LMathLibrary::Clamp(Columns, 1, 16) * LMathLibrary::Clamp(Rows, 1, 16));
    if (Count > 1.0f)
    {
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            switch (Pictures)
            {
            case EParticlePictures::OverLife:
                Range.Picture[Index] = LMathLibrary::Min(Range.Age[Index] * (bBlendPictures ? Count - 1.0f : Count), Count - 1.0f);
                break;
            case EParticlePictures::Random:
                Range.Picture[Index] = LMathLibrary::Floor(Range.Random[Index] * Count);
                break;
            case EParticlePictures::PerSecond:
                Range.Picture[Index] = LMathLibrary::Remainder(Range.Age[Index] * Range.Life[Index] * PicturesPerSecond, Count);
                break;
            }
        }
    }
    if (Stretch > 0.0f)
    {
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            const float Fast = FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]).Length();
            Range.Stretch[Index] = Fast * Stretch / LMathLibrary::Max(Range.ShownSize[Index], 0.01f);
        }
    }
}
