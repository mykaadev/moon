#include "AnimationSets/AnimationNotifies.h"

#include "Animators/Components/AnimatorComponents.h"
#include "Audio/MSoundPlayer.h"
#include "Prefabs/MPrefabLibrary.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

void FNameNotify::OnBegin(const FAnimationNotifyRun& Run) const
{
    if (const FAnimatorEvents* const Events = Run.Entity.FindComponent<FAnimatorEvents>())
    {
        Events->OnNotify.Broadcast(*Run.Entity.GetWorld(), Name);
    }
}

void FNameNotify::OnEnd(const FAnimationNotifyRun& Run) const
{
    if (const FAnimatorEvents* const Events = Run.Entity.FindComponent<FAnimatorEvents>())
    {
        Events->OnNotifyEnd.Broadcast(*Run.Entity.GetWorld(), Name);
    }
}

FString FNameNotify::FindProblem() const
{
    return Name.IsEmpty() ? "has no name to tell" : FString();
}

void FSoundNotify::OnBegin(const FAnimationNotifyRun& Run) const
{
    MWorld& World = *Run.Entity.GetWorld();
    if (MSoundPlayer* const Player = World.FindSubsystem<MSoundPlayer>())
    {
        (void)Player->Play(Sound, FScenePlane::Of(World).ToPlane(Run.Entity.ComputeWorldTransform().Location));
    }
}

FString FSoundNotify::FindProblem() const
{
    return Sound.Sound.IsSet() ? FString() : "has no sound to play";
}

void FSpawnNotify::OnBegin(const FAnimationNotifyRun& Run) const
{
    MWorld& World = *Run.Entity.GetWorld();
    MPrefabLibrary* const Prefabs = World.FindSubsystem<MPrefabLibrary>();
    if (Prefabs == nullptr || !Prefab.IsValid())
    {
        return;
    }
    const TResult<MEntity> Made = Prefabs->Instantiate(World, Prefab, bAttached ? Run.Entity : MEntity());
    if (Made.IsError())
    {
        FLog::Warning(LogAnimation, "'{}' of '{}' cannot spawn its prefab: {}", Run.Sequence, Run.Entity.GetName(), Made.GetError().Message);
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    const FTransform Place = Run.Entity.ComputeWorldTransform();
    const FVector Away = Plane.FromPlane(FVector2(Run.bMirror ? -Offset.X : Offset.X, Offset.Y).Rotated(Plane.ToPlaneAngle(Place.Rotation)));
    Made->SetWorldPlace(Place.Location + Away, Place.Rotation);
}

FString FSpawnNotify::FindProblem() const
{
    return Prefab.IsValid() ? FString() : "has no prefab to spawn";
}

FString FBoxNotify::FindProblem() const
{
    return Name.IsEmpty() ? "is a box without a name" : FString();
}
