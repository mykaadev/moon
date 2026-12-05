#include "Camera/MPhotoMode.h"

#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "World/MWorld.h"

MPhotoMode::MPhotoMode()
{
    SetTickGroup(ETickGroup::Late);
}

void MPhotoMode::OnSetup()
{
    Input = GetWorld().GetSubsystem<MInput>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("Fly");
        LiftAction = Input->FindAction("Lift");
        LookAction = Input->FindAction("Look");
        FastAction = Input->FindAction("Fast");
    }
}

void MPhotoMode::OnEnable()
{
    const FRotator Facing = GetEntity().Get<FTransformComponent>().Local.Rotation.ToRotator();
    Pitch = Facing.Pitch;
    Yaw = Facing.Yaw;
}

void MPhotoMode::OnFixedUpdate(float FixedDeltaTime)
{
    if (Input == nullptr || !MoveAction.IsValid() || !LiftAction.IsValid() || !LookAction.IsValid() || !FastAction.IsValid())
    {
        return;
    }

    // Looking turns about up and tilts, never past straight up or down
    const FVector2 Look = Input->GetAxis2D(LookAction);
    Yaw = FRotator::NormalizeAxis(Yaw + Look.X * TurnRate * FixedDeltaTime);
    Pitch = FMath::Clamp(Pitch + Look.Y * TurnRate * FixedDeltaTime, -89.0f, 89.0f);
    const FRotator Facing{.Pitch = Pitch, .Yaw = Yaw, .Roll = 0.0f};

    // Flying goes where the camera looks; lifting goes straight up or down
    const FQuat Rotation = Facing.ToQuat();
    const FVector2 Move = Input->GetAxis2D(MoveAction);
    const FVector Direction = Rotation.RotateVector(FVector::Forward()) * Move.Y + Rotation.RotateVector(FVector::Right()) * Move.X + FVector::Up() * Input->GetAxis(LiftAction);
    const float Speed = FlySpeed * (Input->IsActionActive(FastAction) ? FastMultiplier : 1.0f);
    FTransformComponent& Transform = GetEntity().Edit<FTransformComponent>();
    Transform.Local.Location += Direction * (Speed * FixedDeltaTime);
    Transform.Local.Rotation = Rotation;
}
