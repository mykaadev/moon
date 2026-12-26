#include "Playground/Cart/Behaviors/BCartBehavior.h"

#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "Playground/Seats/Behaviors/BSeatBehavior.h"
#include "World/Objects/MWorld.h"

void BCartBehavior::OnSetup()
{
    Seat = FindBehavior<BSeatBehavior>();
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("Move");
    }
}

void BCartBehavior::OnUpdate(float /*DeltaTime*/)
{
    if (Input != nullptr && MoveAction.IsValid())
    {
        const FVector2 Asked = Input->GetAxis2D(MoveAction);
        Drive(Asked.Y, Asked.X);
    }
}

void BCartBehavior::OnFixedUpdate(float /*FixedDeltaTime*/)
{
    // Without a driver the wheels are left alone once they brake, so a cart at rest can sleep
    const bool bHasDriver = Seat != nullptr && Seat->HasDriver();
    const bool bDriven = bHasDriver && Throttle != 0.0f;
    for (const FEntity Child : GetEntity().GetChildren())
    {
        const CWheel3DComponent* const Wheel = Child.FindComponent<CWheel3DComponent>();
        if (Wheel == nullptr)
        {
            continue;
        }
        const float Speed = bDriven ? Throttle * WheelSpeed : 0.0f;
        const float Torque = bDriven ? DriveTorque : BrakeTorque;
        const float Angle = bHasDriver && Wheel->bSteering ? Steer * SteeringAngle : 0.0f;
        if (Wheel->MotorSpeed != Speed || Wheel->MaxMotorTorque != Torque || Wheel->SteeringAngle != Angle)
        {
            CWheel3DComponent& Changed = Child.EditComponent<CWheel3DComponent>();
            Changed.MotorSpeed = Speed;
            Changed.MaxMotorTorque = Torque;
            Changed.SteeringAngle = Angle;
        }
    }
}

void BCartBehavior::Drive(float InThrottle, float InSteer)
{
    Throttle = LMathLibrary::Clamp(InThrottle, -1.0f, 1.0f);
    Steer = LMathLibrary::Clamp(InSteer, -1.0f, 1.0f);
}
