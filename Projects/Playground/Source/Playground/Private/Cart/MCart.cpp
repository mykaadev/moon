#include "Cart/MCart.h"

#include "Input/MInput.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Seats/MSeat.h"

void MCart::OnSetup()
{
    Seat = FindBehavior<MSeat>();
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("Move");
    }
}

void MCart::OnUpdate(float /*DeltaTime*/)
{
    if (Input != nullptr && MoveAction.IsValid())
    {
        const FVector2 Asked = Input->GetAxis2D(MoveAction);
        Drive(Asked.Y, Asked.X);
    }
}

void MCart::OnFixedUpdate(float /*FixedDeltaTime*/)
{
    // Without a driver the wheels are left alone once they brake, so a cart at rest can sleep
    const bool bHasDriver = Seat != nullptr && Seat->HasDriver();
    const bool bDriven = bHasDriver && Throttle != 0.0f;
    for (const MEntity Child : GetEntity().GetChildren())
    {
        const FWheel3DComponent* const Wheel = Child.FindComponent<FWheel3DComponent>();
        if (Wheel == nullptr)
        {
            continue;
        }
        const float Speed = bDriven ? Throttle * WheelSpeed : 0.0f;
        const float Torque = bDriven ? DriveTorque : BrakeTorque;
        const float Angle = bHasDriver && Wheel->bSteering ? Steer * SteeringAngle : 0.0f;
        if (Wheel->MotorSpeed != Speed || Wheel->MaxMotorTorque != Torque || Wheel->SteeringAngle != Angle)
        {
            FWheel3DComponent& Changed = Child.EditComponent<FWheel3DComponent>();
            Changed.MotorSpeed = Speed;
            Changed.MaxMotorTorque = Torque;
            Changed.SteeringAngle = Angle;
        }
    }
}

void MCart::Drive(float InThrottle, float InSteer)
{
    Throttle = FMath::Clamp(InThrottle, -1.0f, 1.0f);
    Steer = FMath::Clamp(InSteer, -1.0f, 1.0f);
}
