#include "Particles/Types/ParticleLooks.h"

#include "Particles/Libraries/LParticleTurnsLibrary.h"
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
    Out.bFaces = Faces != EParticleFaces::Camera;
    Out.Lift = Faces == EParticleFaces::Up ? LMathLibrary::Max(Lift, 0.1f) : 0.0f;
    Out.Nearest = Nearest;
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
                Range.Picture[Index] = LMathLibrary::Wrap(Range.Age[Index] * Range.Life[Index] * PicturesPerSecond, Count);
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
    if (Faces != EParticleFaces::Camera)
    {
        Face(Range);
    }
}

void FParticleSpriteLook::Face(FParticleRange& Range) const
{
    switch (Faces)
    {
    case EParticleFaces::Camera:
        break;
    case EParticleFaces::Up:
        LParticleTurnsLibrary::LieDown(Range);
        break;
    case EParticleFaces::Way:
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            const FVector Way = FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]).GetSafeNormal();
            Range.Facing[Index] = Way == FVector() ? Range.Moment.Place.GetFlatFacing() : Way;
        }
        break;
    case EParticleFaces::Tumbles:
        LParticleTurnsLibrary::Tumble(Range);
        break;
    }
}

void FParticleRibbonLook::Describe(FRenderParticles& Out) const
{
    Out.Texture = Texture;
    Out.bAdds = Blend == EParticleBlend::Add;
    Out.bLit = Light == EParticleLight::Scene;
    Out.Brightness = Brightness;
    Out.Softness = Softness;
    Out.bFaces = Faces == EParticleRibbonFaces::Up;
    Out.Lift = Faces == EParticleRibbonFaces::Up ? LMathLibrary::Max(Lift, 0.1f) : 0.0f;
    Out.bRibbon = true;
}

TOptional<FParticleBand> FParticleRibbonLook::GetBand() const
{
    FParticleBand Band;
    Band.TextureLength = TextureLength;
    return Band;
}

void FParticleMeshLook::Describe(FRenderParticles& Out) const
{
    Out.Meshes = MakeShared<FRenderParticleMeshes>();
    Out.Meshes->Mesh = Mesh;
    Out.Meshes->Material = Material;
    Out.Meshes->EmissiveScale = Glow;
    Out.Meshes->bCastShadows = bCastShadows;
    Out.bFaces = true;
}

void FParticleMeshLook::Show(FParticleRange& Range) const
{
    switch (Turns)
    {
    case EParticleMeshTurns::Upright:
        LParticleTurnsLibrary::LieDown(Range);
        break;
    case EParticleMeshTurns::Way:
        LParticleTurnsLibrary::PointAhead(Range);
        break;
    case EParticleMeshTurns::Tumbles:
        LParticleTurnsLibrary::Tumble(Range);
        break;
    }
}
