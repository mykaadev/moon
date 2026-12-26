#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"

#include "Core/Math/Types/FRotator.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

/** The log category of characters */
static constexpr FLogCategory LogCharacter = FLogCategory("Character");

/** The least upward part of the direction of what it stands on rather than walks into */
static constexpr float FloorUp = 0.5f;

BCharacterBehavior::BCharacterBehavior()
{
    // After the physics, so it stands where platforms and crates ended up
    SetTickGroup(ETickGroup::PostPhysics);
}

void BCharacterBehavior::OnSetup()
{
    if (!HasBody())
    {
        LLogLibrary::Warning(LogCharacter,
            "The Character '{}' cannot move. Give it a Collider 3D with the Capsule shape and a Kinematic Body 3D.",
            GetEntity().GetName());
    }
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
}

void BCharacterBehavior::Move(const FVector& Direction)
{
    const FVector Level = FVector(Direction.X, Direction.Y, 0.0f);
    WantedDirection = Level.LengthSquared() > 1.0f ? Level.GetSafeNormal() : Level;
}

void BCharacterBehavior::Jump()
{
    bJumpAsked = true;
    JumpAge = 0.0f;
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
}

void BCharacterBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    // The world makes the physics with its first body, which is this one at the latest
    SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
    if (Physics == nullptr || !HasBody())
    {
        return;
    }

    // The physics wrote the local transforms of this step
    const FTransform Placed = GetEntity().ComputeWorldTransform();
    const CCollider3DComponent Capsule =
        SPhysics3DSubsystem::GetScaledCollider(GetEntity().GetComponent<CCollider3DComponent>(), Placed.Scale);
    float GroundTurn = 0.0f;
    FCharacterMove3D Wanted;
    Wanted.Carried = TakeGround(Placed.Location, FixedDeltaTime, GroundTurn);
    Steer(FixedDeltaTime);
    const bool bJumped = JumpOrFall(FixedDeltaTime);

    const FQuat Rotation = Turn(Placed.Rotation, GroundTurn, FixedDeltaTime);
    const FVector Middle = Rotation.RotateVector(Capsule.Offset);
    Wanted.Character = GetEntity();
    Wanted.Location = Placed.Location + Middle;
    Wanted.Radius = Capsule.Radius;
    Wanted.Height = Capsule.Height;
    Wanted.StepHeight = StepHeight;
    Wanted.MaxSlope = MaxSlope;
    Wanted.Velocity = Velocity;
    Wanted.bOnGround = bOnGround;
    const FCharacterMoved3D Moved = Physics->MoveCharacter(Wanted, FixedDeltaTime);

    GetEntity().SetWorldPlace(Moved.Location - Middle, Rotation);
    Velocity = Moved.Velocity;
    PushBodies(*Physics, Moved.Touches, FixedDeltaTime);

    // The events come last, so what they ask for, such as a teleport, stays
    if (bJumped)
    {
        OnJumped.Broadcast(GetWorld());
    }
    Land(Moved.Ground, -Wanted.Velocity.Z);
}

bool BCharacterBehavior::HasBody() const
{
    const CCollider3DComponent* const Collider = GetEntity().FindComponent<CCollider3DComponent>();
    const CBody3DComponent* const Body = GetEntity().FindComponent<CBody3DComponent>();
    return GetEntity().HasComponent<CTransformComponent>() && Collider != nullptr
        && Collider->Shape == ECollider3DShape::Capsule && Body != nullptr && Body->Type == EBody3DType::Kinematic;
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

bool BCharacterBehavior::JumpOrFall(float FixedDeltaTime)
{
    // Half a step more, so a rounded sum of steps does not miss the last one
    const float Forgiveness = JumpForgiveness + FixedDeltaTime * 0.5f;
    const float SceneGravity = LSceneLibrary::GetSettings<FPhysics3DSettings>(GetWorld()).Gravity.Z;
    const float Gravity = -SceneGravity * GetEntity().GetComponent<CBody3DComponent>().GravityScale;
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

void BCharacterBehavior::PushBodies(SPhysics3DSubsystem& Physics, TArrayView<const FHit3D> Touches, float FixedDeltaTime)
{
    for (const FHit3D& Touch : Touches)
    {
        const CBody3DComponent* const Body = Touch.Entity.FindComponent<CBody3DComponent>();
        if (Body == nullptr || Body->Type != EBody3DType::Dynamic || Touch.Normal.Z > FloorUp)
        {
            continue;
        }

        // Up to the speed that it wants, with as much force as it has
        const FVector Away = FVector(-Touch.Normal.X, -Touch.Normal.Y, 0.0f).GetSafeNormal();
        const float Wanted = FVector::DotProduct(GetWantedVelocity(), Away);
        const float Pushed = FVector::DotProduct(Body->Velocity, Away);
        if (Wanted > Pushed)
        {
            const float Needed = (Wanted - Pushed) * Physics.GetMass(Touch.Entity);
            Physics.AddImpulse(Touch.Entity, Away * LMathLibrary::Min(Needed, PushForce * FixedDeltaTime));
        }

        // What it pushes along does not stop it, so it keeps up with it
        const float KeptUp = LMathLibrary::Min(Wanted, Pushed) - FVector::DotProduct(Velocity, Away);
        Velocity += Away * LMathLibrary::Max(KeptUp, 0.0f);
    }
}

void BCharacterBehavior::Land(FEntity NewGround, float FallSpeed)
{
    const bool bWasOnGround = bOnGround;
    bOnGround = NewGround.IsValid();
    Ground = NewGround;
    if (!bOnGround)
    {
        // Off something that moves, it keeps that speed
        Velocity += GroundVelocity;
        GroundVelocity = FVector::Zero();
        return;
    }
    bMayJump = true;
    GroundPlace = Ground.ComputeWorldTransform();
    GroundTeleports = Ground.GetComponent<CTransformComponent>().Teleports;
    if (!bWasOnGround)
    {
        OnLanded.Broadcast(GetWorld(), LMathLibrary::Max(FallSpeed, 0.0f));
    }
}
