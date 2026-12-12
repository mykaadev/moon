#include "Input/MFreeCamera.h"

#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "Math/FRotator.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogFreeCamera{"Input"};

void MFreeCamera::OnSetup()
{
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("FreeCameraMove");
        LiftAction = Input->FindAction("FreeCameraLift");
        LookAction = Input->FindAction("FreeCameraLook");
        FastAction = Input->FindAction("FreeCameraFast");
    }
    if (!HasActions())
    {
        FLog::Warning(LogFreeCamera,
            "The free camera on '{}' stays still: the game's input has no FreeCameraMove, FreeCameraLift, FreeCameraLook "
            "and FreeCameraFast actions. Add them to a FreeCamera context in the game's .input file.",
            GetEntity().GetName());
    }
}

void MFreeCamera::OnUpdate(float DeltaTime)
{
    if (!HasActions() || !IsViewed())
    {
        return;
    }
    Input->ActivateContext(ContextName);

    // Without input the camera stays exactly as it is, so other code may move it
    const FVector2 Look = Input->GetAxis2D(LookAction);
    const FVector2 Move = Input->GetAxis2D(MoveAction);
    const float Lift = Input->GetAxis(LiftAction);
    if (Look.IsNearlyZero() && Move.IsNearlyZero() && Lift == 0.0f)
    {
        return;
    }

    // Looking turns about up and tilts from where the camera faces now, never past straight up
    // or down
    FTransformComponent& Transform = GetEntity().EditComponent<FTransformComponent>();
    const FRotator Facing = Transform.Local.Rotation.ToRotator();
    const float Yaw = FRotator::NormalizeAxis(Facing.Yaw + Look.X * TurnRate * DeltaTime);
    const float Pitch = FMath::Clamp(Facing.Pitch + Look.Y * TurnRate * DeltaTime, -89.0f, 89.0f);
    FRotator Turned;
    Turned.Pitch = Pitch;
    Turned.Yaw = Yaw;
    Turned.Roll = 0.0f;
    const FQuat Rotation = Turned.ToQuat();

    // Flying goes where the camera looks and lifting goes straight up or down, never faster than
    // full speed when they mix. The move shows at once, without blending from the last step
    const FVector Direction = Rotation.RotateVector(FVector::Forward()) * Move.Y
        + Rotation.RotateVector(FVector::Right()) * Move.X + FVector::Up() * Lift;
    const float Length = Direction.Length();
    const float Speed = FlySpeed * (Input->IsActionActive(FastAction) ? FastMultiplier : 1.0f) / FMath::Max(Length, 1.0f);
    Transform.Local.Location += Direction * (Speed * DeltaTime);
    Transform.Local.Rotation = Rotation;
    Transform.bTeleport = true;
}

void MFreeCamera::OnDisable()
{
    if (HasActions() && IsViewed())
    {
        Input->DeactivateContext(ContextName);
    }
}

bool MFreeCamera::HasActions() const
{
    return Input != nullptr && MoveAction.IsValid() && LiftAction.IsValid() && LookAction.IsValid() && FastAction.IsValid();
}

bool MFreeCamera::IsViewed() const
{
    return GetWorld().FindViewCamera() == GetEntity();
}
