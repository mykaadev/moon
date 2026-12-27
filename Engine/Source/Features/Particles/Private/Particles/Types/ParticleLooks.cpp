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
    const FParticlePlace& Place = Range.Moment.Place;
    const FVector Up = Place.GetFlatFacing();
    const FVector Forward = (Place.bFlat ? Place.Up : Place.Forward).GetSafeNormal();
    FRenderParticle Lying;
    Lying.SetAlong(Up);
    const float Start = Lying.FindTurn(Forward);
    switch (Faces)
    {
    case EParticleFaces::Camera:
        break;
    case EParticleFaces::Up:
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            // Most lie as the effect does, and then the turn is found only once
            const bool bAlong = Range.Stretch[Index] > 0.0f;
            const FVector Top = bAlong ? FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]) : Forward;
            float Found = Start;
            if (bAlong || !(Range.Facing[Index] == Up))
            {
                FRenderParticle Turned;
                Turned.SetAlong(Range.Facing[Index]);
                Found = Turned.FindTurn(Top);
            }
            Range.ShownTurn[Index] = bAlong ? Found : Found + Range.Turn[Index];
        }
        break;
    case EParticleFaces::Way:
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            const FVector Way = FVector(Range.SpeedX[Index], Range.SpeedY[Index], Range.SpeedZ[Index]).GetSafeNormal();
            Range.Facing[Index] = Way == FVector() ? Up : Way;
        }
        break;
    case EParticleFaces::Tumbles:
        for (int32 Index = 0; Index < Range.Count; ++Index)
        {
            // Over an edge of its own, which stays level
            const float Side = Range.Random[Index] * 2.0f * LMathLibrary::Pi;
            const float Over = Range.Turn[Index] * 2.0f * LMathLibrary::Pi;
            const FVector Edge = Forward * LMathLibrary::Cos(Side) + FVector::CrossProduct(Up, Forward) * LMathLibrary::Sin(Side);
            const FVector Facing = Up * LMathLibrary::Cos(Over) + FVector::CrossProduct(Edge, Up) * LMathLibrary::Sin(Over);
            FRenderParticle Turned;
            Turned.SetAlong(Facing);
            Range.Facing[Index] = Facing;
            Range.ShownTurn[Index] = Turned.FindTurn(Edge);
        }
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
