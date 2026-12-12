#include "Camera/MChaseCamera.h"

#include "Components/Data/Components.h"
#include "Physics3D/MPhysics3D.h"

MChaseCamera::MChaseCamera()
{
    // After the physics and the world transforms, so it sees where the target ended up
    SetTickGroup(ETickGroup::Late);
}

void MChaseCamera::OnEnable()
{
    bJump = true;
}

void MChaseCamera::Follow(MEntity InTarget)
{
    Target = InTarget;
    bJump = true;
}

void MChaseCamera::OnFixedUpdate(float FixedDeltaTime)
{
    if (!Target.IsValid())
    {
        return;
    }

    // The eye swings round behind the target's heading, so a quick turn of the rover shows its side for a moment
    const FTransform TargetTransform = Target.ComputeWorldTransform();
    const bool bJumped = bJump;
    const float Heading = TargetTransform.Rotation.ToRotator().Yaw;
    const float Swing = bJump ? 1.0f : 1.0f - FMath::Exp(-SwingRate * FixedDeltaTime);
    Yaw = FRotator::NormalizeAxis(Yaw + FRotator::NormalizeAxis(Heading - Yaw) * Swing);
    const FVector Behind = FRotator{.Pitch = 0.0f, .Yaw = Yaw, .Roll = 0.0f}.GetForward() * -Distance;
    const FVector WantedEye = TargetTransform.Location + Behind + FVector::Up() * Height;
    const float Follow = bJump ? 1.0f : 1.0f - FMath::Exp(-FollowRate * FixedDeltaTime);
    FreeEye = FreeEye + (WantedEye - FreeEye) * Follow;
    bJump = false;

    // A ball cast from above the target toward the eye stops it in front of the ground and walls
    FVector Eye = FreeEye;
    const FVector CastStart = TargetTransform.Location + FVector::Up() * CastStartHeight;
    const FVector ToEye = FreeEye - CastStart;
    // Looked up each frame: the world makes the physics with its first body, which may come after this camera
    const MPhysics3D* const Physics = GetWorld().FindSubsystem<MPhysics3D>();
    if (Physics != nullptr && ToEye.Length() > 1.0f)
    {
        const uint64 Solid = MPhysics3D::AllLayers & ~Physics->GetLayerMask(PassedLayer);
        if (const TOptional<FHit3D> Hit = Physics->CastSphere(CastStart, FreeEye, CollisionRadius, Target, Solid); Hit.IsSet())
        {
            Eye = CastStart + ToEye.GetSafeNormal() * Hit->Distance;
        }
    }
    Place(Eye, GetLookPoint(TargetTransform));

    // A jump shows the new place at once, without blending from the old one
    GetEntity().EditComponent<FTransformComponent>().bTeleport = bJumped;
}

FVector MChaseCamera::GetLookPoint(const FTransform& TargetTransform) const
{
    return TargetTransform.Location + FVector::Up() * LookHeight;
}

void MChaseCamera::Place(const FVector& Eye, const FVector& LookPoint)
{
    const FVector Direction = (LookPoint - Eye).GetSafeNormal();
    const float Flat = FMath::Sqrt(Direction.X * Direction.X + Direction.Y * Direction.Y);
    const FRotator Look{
        .Pitch = FMath::RadiansToDegrees(FVector2{Flat, Direction.Z}.GetAngle()),
        .Yaw = FMath::RadiansToDegrees(FVector2{Direction.X, Direction.Y}.GetAngle()),
        .Roll = 0.0f,
    };
    FTransformComponent& Transform = GetEntity().EditComponent<FTransformComponent>();
    Transform.Local.Location = Eye;
    Transform.Local.Rotation = Look.ToQuat();
}
