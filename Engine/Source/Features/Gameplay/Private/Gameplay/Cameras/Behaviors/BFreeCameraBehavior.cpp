#include "Gameplay/Cameras/Behaviors/BFreeCameraBehavior.h"

#include "Core/Math/Types/FRotator.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

/** The log category of free cameras */
static constexpr FLogCategory LogFreeCamera = FLogCategory("FreeCamera");

void BFreeCameraBehavior::OnSetup()
{
    // A world without input, such as in a test, has nobody to fly it
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input == nullptr)
    {
        return;
    }
    MoveAction = Input->FindAction("FreeCameraMove");
    LiftAction = Input->FindAction("FreeCameraLift");
    LookAction = Input->FindAction("FreeCameraLook");
    FastAction = Input->FindAction("FreeCameraFast");
    if (!HasActions())
    {
        LLogLibrary::Warning(LogFreeCamera,
            "The Free Camera on '{}' stays still: the game's input has no FreeCameraMove, FreeCameraLift, FreeCameraLook "
            "and FreeCameraFast actions. Add them to a FreeCamera context in the game's input file.",
            GetEntity().GetName());
    }
}

void BFreeCameraBehavior::OnUpdate(float DeltaTime)
{
    if (!HasActions() || !IsViewed())
    {
        LetGo();
        return;
    }
    bFlying = true;
    Input->ActivateContext(ContextName);

    // Without input the camera stays exactly as it is, so other code may move it
    const FVector2 Look = Input->GetAxis2D(LookAction);
    const FVector2 Move = Input->GetAxis2D(MoveAction);
    const float Lift = Input->GetAxis(LiftAction);
    if (Look.IsNearlyZero() && Move.IsNearlyZero() && Lift == 0.0f)
    {
        return;
    }

    // Looking turns about up and tilts, never past straight up or down
    CTransformComponent& Transform = GetEntity().EditComponent<CTransformComponent>();
    const FRotator Facing = Transform.Local.Rotation.ToRotator();
    const float Yaw = FRotator::NormalizeAxis(Facing.Yaw + Look.X * TurnRate * DeltaTime);
    const float Pitch = LMathLibrary::Clamp(Facing.Pitch + Look.Y * TurnRate * DeltaTime, -89.0f, 89.0f);
    FRotator Turned;
    Turned.Pitch = Pitch;
    Turned.Yaw = Yaw;
    Turned.Roll = 0.0f;
    const FQuat Rotation = Turned.ToQuat();

    // Flying follows the camera, lifting goes straight up or down; never faster than full speed
    const FVector Direction = Rotation.RotateVector(FVector::Forward()) * Move.Y
        + Rotation.RotateVector(FVector::Right()) * Move.X + FVector::Up() * Lift;
    const float Length = Direction.Length();
    const float Speed = FlySpeed * (Input->IsActionActive(FastAction) ? FastMultiplier : 1.0f) / LMathLibrary::Max(Length, 1.0f);
    Transform.Local.Location += Direction * (Speed * DeltaTime);
    Transform.Local.Rotation = Rotation;
    Transform.bTeleport = true;
}

void BFreeCameraBehavior::OnDisable()
{
    LetGo();
}

void BFreeCameraBehavior::LetGo()
{
    if (bFlying)
    {
        bFlying = false;
        Input->DeactivateContext(ContextName);
    }
}

bool BFreeCameraBehavior::HasActions() const
{
    return Input != nullptr && MoveAction.IsValid() && LiftAction.IsValid() && LookAction.IsValid() && FastAction.IsValid();
}

bool BFreeCameraBehavior::IsViewed() const
{
    return GetWorld().FindViewCamera() == GetEntity();
}
