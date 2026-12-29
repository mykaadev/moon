#include "Particles/Types/FParticleScene.h"

#include "World/Objects/MWorld.h"

FParticleScene FParticleScene::Of(const MWorld& World)
{
    FParticleScene Scene;
    Scene.Solids = &World.GetSolids();
    return Scene;
}

bool FParticleScene::Cast(const FVector& From, const FVector& To, FParticleHit& OutHit) const
{
    const FVector Path = To - From;
    const float Length = Path.Length();
    if (Length <= 0.0f)
    {
        return false;
    }
    if (const TOptional<FSolidHit> Hit = Solids != nullptr ? Solids->FindSolid(From, To) : TOptional<FSolidHit>(); Hit.IsSet())
    {
        OutHit.Point = Hit->Point;
        OutHit.Normal = Hit->Normal;
        OutHit.Share = LMathLibrary::Min(Hit->Distance / Length, 1.0f);
        return true;
    }
    if (Floor.IsSet() && From.Z > Floor.GetValue() && To.Z <= Floor.GetValue())
    {
        OutHit.Share = (From.Z - Floor.GetValue()) / (From.Z - To.Z);
        OutHit.Point = From + Path * OutHit.Share;
        OutHit.Normal = FVector::Up();
        return true;
    }
    return false;
}

bool FParticleScene::IsClear(const FVector& Min, const FVector& Max) const
{
    return (Solids == nullptr || !Solids->MayHaveSolid(Min, Max)) && (!Floor.IsSet() || Min.Z > Floor.GetValue());
}
