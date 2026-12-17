#include "Cameras/MFollowCamera.h"

#include "Characters/MPlayerControl.h"
#include "Components/Data/Components.h"
#include "FGameplayActions.h"
#include "Input/MInput.h"
#include "Math/FRotator.h"
#include "Physics3D/MPhysics3D.h"
#include "World/MWorld.h"

/** The log category of follow cameras */
static constexpr FLogCategory LogFollowCamera = FLogCategory("FollowCamera");

/** How fast it goes back to its distance once nothing is in the way, per second */
static constexpr float ReturnRate = 6.0f;

/** How long it waits for something to follow before it says so, in seconds */
static constexpr float PatienceTime = 2.0f;

MFollowCamera::MFollowCamera()
{
    // After everything that moves, so it sees where the target ended up
    SetTickGroup(ETickGroup::Late);
}

void MFollowCamera::OnSetup()
{
    const FRotator Facing = GetEntity().ComputeWorldTransform().Rotation.ToRotator();
    Look(Facing.Yaw, Facing.Pitch);
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        LookAction = Input->FindAction(FGameplayActions::Look);
    }
}

void MFollowCamera::OnEnable()
{
    bJump = true;
}

void MFollowCamera::OnOriginShifted(const FVector& Offset)
{
    Pivot -= Offset;
    LastPivot -= Offset;
}

void MFollowCamera::Look(float InYaw, float InPitch)
{
    Yaw = FRotator::NormalizeAxis(InYaw);
    Pitch = FMath::Clamp(InPitch, PitchRange.X, PitchRange.Y);
}

void MFollowCamera::OnUpdate(float DeltaTime)
{
    UpdateTarget(DeltaTime);
    TurnByPlayer();
    if (!Followed.IsValid())
    {
        return;
    }

    // Farther than it stays away in one frame is a teleport, which it does not trail behind
    const FVector Wanted = Followed.ComputeDrawnTransform().Location + FVector::Up() * Height;
    bJump = bJump || (Wanted - LastPivot).Length() > Distance;
    LastPivot = Wanted;
    const float Caught = bJump || FollowRate <= 0.0f ? 1.0f : 1.0f - FMath::Exp(-FollowRate * DeltaTime);
    Pivot += (Wanted - Pivot) * Caught;

    // Neither the lag nor the distance takes it through a wall. Out of one at once, and slowly back
    FRotator Facing;
    Facing.Yaw = Yaw;
    Facing.Pitch = Pitch;
    const FQuat Rotation = Facing.ToQuat();
    const FVector Behind = Rotation.RotateVector(FVector::Forward()) * -1.0f;
    const FVector Start = Sweep(Wanted, Pivot);
    const float Room = (Sweep(Start, Start + Behind * Distance) - Start).Length();
    const float Returned = Reach + (Distance - Reach) * (1.0f - FMath::Exp(-ReturnRate * DeltaTime));
    Reach = FMath::Min(bJump ? Distance : Returned, Room);
    bJump = false;

    // Shown where it is put, without blending from the last step
    GetEntity().SetWorldPlace(Start + Behind * Reach, Rotation);
    GetEntity().EditComponent<FTransformComponent>().bTeleport = true;
}

void MFollowCamera::UpdateTarget(float DeltaTime)
{
    const MEntity Found = FindTarget();
    bJump = bJump || Found != Followed;
    Followed = Found;
    LostTime = Followed.IsValid() ? 0.0f : LostTime + DeltaTime;
    if (LostTime > PatienceTime && !bWarned)
    {
        bWarned = true;
        FLog::Warning(LogFollowCamera,
            "The Follow Camera on '{}' has nothing to follow. Add a Player Control to the player, or set its Target.",
            GetEntity().GetName());
    }
}

MEntity MFollowCamera::FindTarget() const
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
    const MPlayerControl* const Control = Followed.IsValid() ? Followed.FindBehavior<MPlayerControl>() : nullptr;
    if (Control != nullptr && Control->IsEnabled() && Followed.IsActive())
    {
        return Followed;
    }
    const MPlayerControl* const Player = MPlayerControl::FindPlayer(GetWorld());
    return Player != nullptr ? Player->GetEntity() : Followed;
}

void MFollowCamera::TurnByPlayer()
{
    if (Input == nullptr || !LookAction.IsValid() || Input->AreActionsMuted()
        || !Input->IsContextActive(FGameplayActions::Play) || GetWorld().FindViewCamera() != GetEntity())
    {
        return;
    }
    Input->CaptureMouse();
    const FVector2 Turn = Input->GetAxis2D(LookAction);
    Look(Yaw + Turn.X, Pitch + Turn.Y);
}

FVector MFollowCamera::Sweep(const FVector& From, const FVector& To) const
{
    const MPhysics3D* const Physics = GetWorld().FindSubsystem<MPhysics3D>();
    if (Physics == nullptr || From == To)
    {
        return To;
    }
    const uint64 Layers = MPhysics3D::AllLayers & ~Physics->GetLayerMask(PassedLayer);
    const TOptional<FHit3D> Hit = Physics->CastSphere(From, To, CollisionRadius, Followed, Layers);
    return Hit.IsSet() ? From + (To - From).GetSafeNormal() * Hit->Distance : To;
}