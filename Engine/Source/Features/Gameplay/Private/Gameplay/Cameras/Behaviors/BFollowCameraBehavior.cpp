#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"

#include "Core/Math/Types/FRotator.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Gameplay/Types/FGameplayActions.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

/** The log category of follow cameras */
static constexpr FLogCategory LogFollowCamera = FLogCategory("FollowCamera");

/** How fast it goes back to its distance once nothing is in the way, per second */
static constexpr float ReturnRate = 6.0f;

/** How long it waits for something to follow before it says so, in seconds */
static constexpr float PatienceTime = 2.0f;

BFollowCameraBehavior::BFollowCameraBehavior()
{
    // After everything that moves, so it sees where the target ended up
    SetTickGroup(ETickGroup::Late);
}

void BFollowCameraBehavior::OnSetup()
{
    const FRotator Facing = GetEntity().ComputeWorldTransform().Rotation.ToRotator();
    Look(Facing.Yaw, Facing.Pitch);
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        LookAction = Input->FindAction(LookName);
    }
}

void BFollowCameraBehavior::OnEnable()
{
    bJump = true;
}

void BFollowCameraBehavior::OnOriginShifted(const FVector& Offset)
{
    Pivot -= Offset;
    LastPivot -= Offset;
}

void BFollowCameraBehavior::Look(float InYaw, float InPitch)
{
    Yaw = FRotator::NormalizeAxis(InYaw);
    Pitch = LMathLibrary::Clamp(InPitch, PitchRange.X, PitchRange.Y);
}

void BFollowCameraBehavior::OnUpdate(float DeltaTime)
{
    UpdateTarget(DeltaTime);
    const FScenePlane Plane = FScenePlane::Of(GetWorld());
    if (!Plane.bFlat)
    {
        TurnByPlayer();
    }
    if (!Followed.IsValid())
    {
        return;
    }

    // Farther than it stays away in one frame is a teleport, which it does not trail behind
    const bool bAbove = Plane.bFlat && Plane.Plane == EScenePlane::TopDown;
    const FVector Wanted = Followed.ComputeDrawnTransform().Location + FVector::Up() * (bAbove ? 0.0f : Height);
    bJump = bJump || (Wanted - LastPivot).Length() > Distance;
    LastPivot = Wanted;
    const float Caught = bJump || FollowRate <= 0.0f ? 1.0f : 1.0f - LMathLibrary::Exp(-FollowRate * DeltaTime);
    Pivot += (Wanted - Pivot) * Caught;

    if (Plane.bFlat)
    {
        bJump = false;
        const FTransform Own = GetEntity().ComputeWorldTransform();
        Show(Plane.FromPlane(Plane.ToPlane(Pivot), Plane.GetDepth(Own.Location)), Own.Rotation);
        return;
    }

    // Neither the lag nor the distance takes it through a wall. Out of one at once, and slowly back
    FRotator Facing;
    Facing.Yaw = Yaw;
    Facing.Pitch = Pitch;
    const FQuat Rotation = Facing.ToQuat();
    const FVector Behind = Rotation.RotateVector(FVector::Forward()) * -1.0f;
    const FVector Start = Sweep(Wanted, Pivot);
    const float Room = (Sweep(Start, Start + Behind * Distance) - Start).Length();
    const float Returned = Reach + (Distance - Reach) * (1.0f - LMathLibrary::Exp(-ReturnRate * DeltaTime));
    Reach = LMathLibrary::Min(bJump ? Distance : Returned, Room);
    bJump = false;

    Show(Start + Behind * Reach, Rotation);
}

void BFollowCameraBehavior::Show(const FVector& Place, const FQuat& Rotation)
{
    // Where it is put, without blending from the last step
    GetEntity().SetWorldPlace(Place, Rotation);
    GetEntity().EditComponent<CTransformComponent>().bTeleport = true;
}

void BFollowCameraBehavior::UpdateTarget(float DeltaTime)
{
    const FEntity Found = FindTarget();
    bJump = bJump || Found != Followed;
    Followed = Found;
    LostTime = Followed.IsValid() ? 0.0f : LostTime + DeltaTime;
    if (LostTime > PatienceTime && !bWarned)
    {
        bWarned = true;
        LLogLibrary::Warning(LogFollowCamera,
            "The Follow Camera on '{}' has nothing to follow. Add a Player Control to the player, or set its Target.",
            GetEntity().GetName());
    }
}

FEntity BFollowCameraBehavior::FindTarget() const
{
    if (Chosen.IsValid())
    {
        return Chosen;
    }
    if (Target.IsSet())
    {
        return Target.Resolve(GetWorld());
    }

    // The same player while it has control, then the next one; the last one when there is no other
    const BPlayerControlBehavior* const Control = Followed.IsValid() ? Followed.FindBehavior<BPlayerControlBehavior>() : nullptr;
    if (Control != nullptr && Control->IsEnabled() && Followed.IsActive())
    {
        return Followed;
    }
    const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(GetWorld());
    return Player != nullptr ? Player->GetEntity() : Followed;
}

void BFollowCameraBehavior::TurnByPlayer()
{
    if (Input == nullptr || !LookAction.IsValid() || Input->AreActionsMuted()
        || !Input->IsContextActive(ContextName) || GetWorld().FindViewCamera() != GetEntity())
    {
        return;
    }
    Input->CaptureMouse();
    const FVector2 Turn = Input->GetAxis2D(LookAction);
    Look(Yaw + Turn.X, Pitch + Turn.Y);
}

FVector BFollowCameraBehavior::Sweep(const FVector& From, const FVector& To) const
{
    const SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
    if (Physics == nullptr || From == To)
    {
        return To;
    }
    const uint64 Layers = SPhysics3DSubsystem::AllLayers & ~Physics->GetLayerMask(PassedLayer);
    const TOptional<FHit3D> Hit = Physics->CastSphere(From, To, CollisionRadius, Followed, Layers);
    return Hit.IsSet() ? From + (To - From).GetSafeNormal() * Hit->Distance : To;
}