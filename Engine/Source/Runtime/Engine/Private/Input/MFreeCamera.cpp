#include "Input/MFreeCamera.h"

#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "Math/FRotator.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogFreeCamera{"Input"};

MFreeCamera::MFreeCamera()
{
    SetTickGroup(ETickGroup::PrePhysics);
}

void MFreeCamera::OnSetup()
{
    Input = GetWorld().GetSubsystem<MInput>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("FreeCameraMove");
        LiftAction = Input->FindAction("FreeCameraLift");
        LookAction = Input->FindAction("FreeCameraLook");
        FastAction = Input->FindAction("FreeCameraFast");
    }
    if (!HasActions())
    {
        FLog::Warning(LogFreeCamera, "The free camera on '{}' stays still: the game's input has no FreeCameraMove, FreeCameraLift, FreeCameraLook and FreeCameraFast actions. Add them to a FreeCamera context in the game's .input file.", GetEntity().GetName());
    }
}

void MFreeCamera::OnEnable()
{
    const FRotator Facing = GetEntity().Get<FTransformComponent>().Local.Rotation.ToRotator();
    Pitch = Facing.Pitch;
    Yaw = Facing.Yaw;
    if (HasActions())
    {
        (void)Input->ActivateContext(ContextName);
    }
}

void MFreeCamera::OnUpdate(float DeltaTime)
{
    if (!HasActions())
    {
        return;
    }

    // Without input the camera stays exactly as it is, so other code may move it
    const FVector2 Look = Input->GetAxis2D(LookAction);
    const FVector2 Move = Input->GetAxis2D(MoveAction);
    const float Lift = Input->GetAxis(LiftAction);
    if (Look.IsNearlyZero() && Move.IsNearlyZero() && Lift == 0.0f)
    {
        return;
    }

    // Looking turns about up and tilts, never past straight up or down
    Yaw = FRotator::NormalizeAxis(Yaw + Look.X * TurnRate * DeltaTime);
    Pitch = FMath::Clamp(Pitch + Look.Y * TurnRate * DeltaTime, -89.0f, 89.0f);
    const FQuat Rotation = FRotator{.Pitch = Pitch, .Yaw = Yaw, .Roll = 0.0f}.ToQuat();

    // Flying goes where the camera looks; lifting goes straight up or down. The move shows at
    // once, without blending from the last step
    const FVector Direction = Rotation.RotateVector(FVector::Forward()) * Move.Y + Rotation.RotateVector(FVector::Right()) * Move.X + FVector::Up() * Lift;
    const float Speed = FlySpeed * (Input->IsActionActive(FastAction) ? FastMultiplier : 1.0f);
    FTransformComponent& Transform = GetEntity().Get<FTransformComponent>();
    Transform.Local.Location += Direction * (Speed * DeltaTime);
    Transform.Local.Rotation = Rotation;
    Transform.bTeleport = true;
}

void MFreeCamera::OnDisable()
{
    if (HasActions())
    {
        Input->DeactivateContext(ContextName);
    }
}

bool MFreeCamera::HasActions() const
{
    return Input != nullptr && MoveAction.IsValid() && LiftAction.IsValid() && LookAction.IsValid() && FastAction.IsValid();
}
