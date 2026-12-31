#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"

#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "Core/Math/Types/FRotator.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

/** The log category of characters */
static constexpr FLogCategory LogCharacter = FLogCategory("Character");

/** The least upward part of the direction of what it stands on rather than walks into */
static constexpr float FloorUp = 0.5f;

/** How far below a platform its feet are when that no longer catches it, in centimeters */
static constexpr float DropDepth = 15.0f;

BCharacterBehavior::BCharacterBehavior()
{
    // After the physics, so it stands where platforms and crates ended up
    SetTickGroup(ETickGroup::PostPhysics);
}

void BCharacterBehavior::WarnOfNoBody()
{
    if (bWarned)
    {
        return;
    }
    bWarned = true;
    const FStringView Needs = !Plane.bFlat ? "a Collider 3D with the Capsule shape and a Kinematic Body 3D"
        : Plane.Plane == EScenePlane::Side ? "a Collider 2D with the Capsule shape and a Kinematic Body 2D"
                                           : "a Collider 2D with the Circle shape and a Kinematic Body 2D";
    LLogLibrary::Warning(LogCharacter, "The Character '{}' cannot move. Give it {}.", GetEntity().GetName(), Needs);
}

void BCharacterBehavior::OnDisable()
{
    // What moves under it while it is off does not take it along later
    Ground = FEntity();
    GroundVelocity = FVector::Zero();
}

void BCharacterBehavior::OnOriginShifted(const FVector& Offset)
{
    GroundPlace.Location -= Offset;
    DropHeight -= Offset.Z;
}

void BCharacterBehavior::Move(const FVector& Direction)
{
    const FScenePlane Scene = FScenePlane::Of(GetWorld());
    const FVector Level = FVector(Scene.bFlat && Scene.Plane == EScenePlane::Side ? 0.0f : Direction.X, Direction.Y, 0.0f);
    WantedDirection = Level.LengthSquared() > 1.0f ? Level.GetSafeNormal() : Level;
}

void BCharacterBehavior::Jump()
{
    bJumpAsked = true;
    JumpAge = 0.0f;
}

void BCharacterBehavior::DropDown()
{
    if (bOnGround)
    {
        bDropsThrough = true;
        DropHeight = GetEntity().ComputeWorldTransform().Location.Z;
    }
}

void BCharacterBehavior::Launch(const FVector& InVelocity)
{
    Velocity = InVelocity;
    if (Velocity.Z > 0.0f)
    {
        bOnGround = false;
        bMayJump = false;
        Ground = FEntity();
        GroundVelocity = FVector::Zero();
    }
}

void BCharacterBehavior::Teleport(const FVector& Location)
{
    GetEntity().SetWorldPlace(Location, GetEntity().ComputeWorldTransform().Rotation);
    GetEntity().EditComponent<CTransformComponent>().bTeleport = true;
    Velocity = FVector::Zero();
    GroundVelocity = FVector::Zero();
    Ground = FEntity();
    bOnGround = false;
    bMayJump = false;
    bJumpAsked = false;
    bDropsThrough = false;
}

void BCharacterBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    // The world makes a physics with its first body, which is this one at the latest
    Plane = FScenePlane::Of(GetWorld());
    const TOptional<FCharacterBody> Capsule = GetWorld().GetSolids().FindCharacterBody(GetEntity());
    if (!Capsule.IsSet())
    {
        WarnOfNoBody();
        return;
    }

    // The physics wrote the local transforms of this step
    const FTransform Placed = GetEntity().ComputeWorldTransform();
    float GroundTurn = 0.0f;
    FCharacterMove Wanted;
    Wanted.Carried = TakeGround(Placed.Location, FixedDeltaTime, GroundTurn);
    Steer(FixedDeltaTime);
    const bool bJumped = JumpOrFall(Capsule->GravityScale, FixedDeltaTime);

    const FQuat Rotation = Turn(Placed.Rotation, GroundTurn, FixedDeltaTime);
    const FVector Middle = Rotation.RotateVector(Capsule->Offset);
    Wanted.Character = GetEntity();
    Wanted.Location = Placed.Location + Middle;
    Wanted.Radius = Capsule->Radius;
    Wanted.Height = Capsule->Height;
    Wanted.StepHeight = StepHeight;
    Wanted.MaxSlope = MaxSlope;
    Wanted.Velocity = Velocity;
    Wanted.bOnGround = bOnGround;
    bDropsThrough = bDropsThrough && !bJumped && Placed.Location.Z > DropHeight - DropDepth;
    Wanted.bDropsThrough = bDropsThrough;
    const FCharacterMoved Moved = GetWorld().GetSolids().MoveCharacter(Wanted, FixedDeltaTime);

    GetEntity().SetWorldPlace(Moved.Location - Middle, Rotation);
    Velocity = Moved.Velocity;
    TurnPicture();
    PushBodies(Moved.Touches, FixedDeltaTime);

    // The events come last, so what they ask for, such as a teleport, stays
    if (bJumped)
    {
        OnJumped.Broadcast(GetWorld());
    }
    Land(Moved, -Wanted.Velocity.Z);
}

FVector BCharacterBehavior::TakeGround(const FVector& Feet, float FixedDeltaTime, float& OutTurn)
{
    if (!bOnGround || !Ground.IsValid())
    {
        return FVector::Zero();
    }

    // Its feet stay at the same point of the ground, unless that jumped away
    if (Ground.GetComponent<CTransformComponent>().Teleports != GroundTeleports)
    {
        GroundVelocity = FVector::Zero();
        return FVector::Zero();
    }
    const FTransform Now = Ground.ComputeWorldTransform();
    const FVector Carried = Now.TransformPosition(GroundPlace.InverseTransformPosition(Feet)) - Feet;
    OutTurn = Now.Rotation.ToRotator().Yaw - GroundPlace.Rotation.ToRotator().Yaw;
    GroundVelocity = Carried / FixedDeltaTime;
    return Carried;
}

FVector BCharacterBehavior::GetWantedVelocity() const
{
    return WantedDirection * (bRunning ? RunSpeed : WalkSpeed);
}

void BCharacterBehavior::Steer(float FixedDeltaTime)
{
    // In the air it keeps its way until it is asked for another
    if (!bOnGround && WantedDirection == FVector::Zero())
    {
        return;
    }
    const FVector Change = GetWantedVelocity() - FVector(Velocity.X, Velocity.Y, 0.0f);
    const float Most = (bOnGround ? Acceleration : AirAcceleration) * FixedDeltaTime;
    const float Length = Change.Length();
    Velocity += Length > Most ? Change * (Most / Length) : Change;
}

bool BCharacterBehavior::JumpOrFall(float GravityScale, float FixedDeltaTime)
{
    // Half a step more, so a rounded sum of steps does not miss the last one
    const float Forgiveness = JumpForgiveness + FixedDeltaTime * 0.5f;
    const float Gravity = -LSceneLibrary::GetGravity(GetWorld()).Z * GravityScale;
    AirTime = bOnGround ? 0.0f : AirTime + FixedDeltaTime;
    if (bJumpAsked && bMayJump && AirTime < Forgiveness)
    {
        // Less by what gravity takes in half a step, so any step length reaches the same height
        const float UpSpeed = LMathLibrary::Sqrt(LMathLibrary::Max(2.0f * Gravity * JumpHeight, 0.0f)) - Gravity * FixedDeltaTime * 0.5f;
        Velocity += GroundVelocity;
        Velocity.Z = UpSpeed + LMathLibrary::Max(GroundVelocity.Z, 0.0f);
        GroundVelocity = FVector::Zero();
        Ground = FEntity();
        bOnGround = false;
        bMayJump = false;
        bJumpAsked = false;
        return true;
    }
    JumpAge += FixedDeltaTime;
    bJumpAsked = bJumpAsked && JumpAge < Forgiveness;
    if (!bOnGround)
    {
        Velocity.Z -= Gravity * FixedDeltaTime;
    }
    return false;
}

FQuat BCharacterBehavior::Turn(const FQuat& Rotation, float GroundTurn, float FixedDeltaTime) const
{
    if (Plane.bFlat && Plane.Plane == EScenePlane::Side)
    {
        return Rotation;
    }
    FRotator Turned;
    Turned.Yaw = Rotation.ToRotator().Yaw + GroundTurn;
    if (WantedDirection != FVector::Zero())
    {
        const float Wanted = LMathLibrary::RadiansToDegrees(FVector2(WantedDirection.X, WantedDirection.Y).GetAngle());
        const float Most = TurnRate * FixedDeltaTime;
        Turned.Yaw += LMathLibrary::Clamp(FRotator::NormalizeAxis(Wanted - Turned.Yaw), -Most, Most);
    }
    Turned.Yaw = FRotator::NormalizeAxis(Turned.Yaw);

    // The same bits while it stands still, so nothing hears of a change
    const FQuat Result = Turned.ToQuat();
    return Result.Equals(Rotation) ? Rotation : Result;
}

void BCharacterBehavior::TurnPicture() const
{
    const FVector2 Facing = Plane.ToPlane(WantedDirection);
    if (!Plane.bFlat || Facing == FVector2())
    {
        return;
    }
    if (GetEntity().HasComponent<CAnimatorComponent>())
    {
        LAnimatorsLibrary::Face(GetEntity(), Facing);
    }
    else if (Plane.Plane == EScenePlane::Side && TurnRate > 0.0f && GetEntity().HasComponent<CSpriteComponent>())
    {
        (void)GetEntity().SetIfChanged(&CSpriteComponent::bMirror, Facing.X < 0.0f);
    }
}

void BCharacterBehavior::PushBodies(TArrayView<const FCharacterTouch> Touches, float FixedDeltaTime)
{
    for (const FCharacterTouch& Touch : Touches)
    {
        if (Touch.Normal.Z > FloorUp)
        {
            continue;
        }

        // Up to the speed that it wants, with as much force as it has
        const FVector Away = FVector(-Touch.Normal.X, -Touch.Normal.Y, 0.0f).GetSafeNormal();
        const float Wanted = FVector::DotProduct(GetWantedVelocity(), Away);
        const TOptional<float> Pushed = GetWorld().GetSolids().Push(Touch.Entity, Away, Wanted, PushForce * FixedDeltaTime);
        if (!Pushed.IsSet())
        {
            continue;
        }

        // What it pushes along does not stop it, so it keeps up with it
        const float KeptUp = LMathLibrary::Min(Wanted, *Pushed) - FVector::DotProduct(Velocity, Away);
        Velocity += Away * LMathLibrary::Max(KeptUp, 0.0f);
    }
}

void BCharacterBehavior::Land(const FCharacterMoved& Moved, float FallSpeed)
{
    const bool bWasOnGround = bOnGround;
    bOnGround = Moved.bOnGround;
    Ground = Moved.Ground.Entity;
    if (!Ground.IsValid())
    {
        // Off something that moves, it keeps that speed. Seen from above there is no ground, so nothing to jump from
        Velocity += GroundVelocity;
        GroundVelocity = FVector::Zero();
        return;
    }
    bMayJump = true;
    bDropsThrough = false;
    GroundPlace = Ground.ComputeWorldTransform();
    GroundTeleports = Ground.GetComponent<CTransformComponent>().Teleports;
    if (!bWasOnGround)
    {
        OnLanded.Broadcast(GetWorld(), LMathLibrary::Max(FallSpeed, 0.0f));
    }
}
