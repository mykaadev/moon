#include "Particles/Types/FParticleScene.h"

#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "World/Objects/MWorld.h"

FParticleScene FParticleScene::Of(MWorld& World)
{
    FParticleScene Scene;
    if (LRenderFramesLibrary::IsFlat(World))
    {
        Scene.Flat = World.FindSubsystem<SPhysics2DSubsystem>();
        Scene.Plane = FScenePlane::Of(World);
    }
    else
    {
        Scene.Solid = World.FindSubsystem<SPhysics3DSubsystem>();
    }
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
    if (Solid != nullptr)
    {
        // A shape around the start gives no way that its surface faces
        const TOptional<FHit3D> Hit = Solid->CastRay(From, To);
        if (Hit.IsSet() && Hit->Distance > 0.0f)
        {
            OutHit.Point = Hit->Point;
            OutHit.Normal = Hit->Normal;
            OutHit.Share = LMathLibrary::Min(Hit->Distance / Length, 1.0f);
            return true;
        }
    }
    if (Flat != nullptr)
    {
        if (const TOptional<FHit2D> Hit = Flat->CastRay(Plane.ToPlane(From), Plane.ToPlane(To)); Hit.IsSet())
        {
            OutHit.Share = LMathLibrary::Min(Hit->Distance / Length, 1.0f);
            OutHit.Point = Plane.FromPlane(Hit->Point, Plane.GetDepth(From));
            OutHit.Normal = Plane.FromPlane(Hit->Normal);
            return true;
        }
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
    const FVector2 A = Plane.ToPlane(Min);
    const FVector2 B = Plane.ToPlane(Max);
    return (Solid == nullptr || Solid->IsClear(Min, Max)) && (Flat == nullptr || Flat->IsClear(A, B)) && (!Floor.IsSet() || Min.Z > Floor.GetValue());
}
