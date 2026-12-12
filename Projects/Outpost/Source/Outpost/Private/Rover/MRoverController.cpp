#include "Rover/MRoverController.h"

#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "Physics3D/Components/Physics3DComponents.h"

void MRoverController::OnSetup()
{
    // The wheels are the children with a Wheel 3D; a wheel in front of the middle steers one way, one behind it the
    // other
    Wheels.Clear();
    SteeringReach = 0.0f;
    for (const MEntity Child : GetEntity().GetChildren())
    {
        const FWheel3DComponent* const Wheel = Child.FindComponent<FWheel3DComponent>();
        const FCollider3DComponent* const Collider = Child.FindComponent<FCollider3DComponent>();
        if (Wheel == nullptr || Collider == nullptr || !Child.HasComponent<FTransformComponent>())
        {
            continue;
        }
        const FTransform& Rest = Child.GetComponent<FTransformComponent>().Local;
        const float SteeringSign = !Wheel->bSteering ? 0.0f : (Rest.Location.X >= 0.0f ? 1.0f : -1.0f);
        const float Circumference = 2.0f * FMath::Pi * FMath::Max(Collider->Radius, 1.0f);
        Wheels.Add({
            .Entity = Child,
            .Rest = Rest,
            .DegreesPerCentimeter = 360.0f / Circumference,
            .SteeringSign = SteeringSign,
        });
        SteeringReach = Wheel->bSteering ? FMath::Max(SteeringReach, FMath::Abs(Rest.Location.X)) : SteeringReach;
    }

    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        ThrottleAction = Input->FindAction("Throttle");
        SteerAction = Input->FindAction("Steer");
        HandbrakeAction = Input->FindAction("Handbrake");
    }
}

void MRoverController::OnFixedUpdate(float FixedDeltaTime)
{
    if (bResetRequested)
    {
        bResetRequested = false;
        ResetUpright();
    }
    if (bReadsInput && Input != nullptr && ThrottleAction.IsValid() && SteerAction.IsValid() && HandbrakeAction.IsValid())
    {
        Controls = {
            .Throttle = Input->GetAxis(ThrottleAction),
            .Steer = Input->GetAxis(SteerAction),
            .bHandbrake = Input->IsActionActive(HandbrakeAction),
        };
    }
    Drive(FixedDeltaTime);
}

void MRoverController::SetControls(const FRoverControls& InControls)
{
    Controls = InControls;
    bReadsInput = false;
}

float MRoverController::GetForwardSpeed() const
{
    const FBody3DComponent* const Body = GetEntity().FindComponent<FBody3DComponent>();
    if (Body == nullptr)
    {
        return 0.0f;
    }
    const FVector Forward = GetEntity().ComputeWorldTransform().Rotation.RotateVector(FVector::Forward());
    return FVector::DotProduct(Body->Velocity, Forward);
}

void MRoverController::Drive(float FixedDeltaTime)
{
    const float Speed = GetForwardSpeed();
    UpdateSteering(Speed, FixedDeltaTime);

    // Forward pushes; backward brakes while the rover still rolls forward, then reverses
    const float Throttle = FMath::Clamp(Controls.Throttle, -1.0f, 1.0f);
    float WheelSpeed = 0.0f;
    float Torque = RollingTorque;
    if (Controls.bHandbrake)
    {
        Torque = HandbrakeTorque;
    }
    else if (Throttle > 0.0f && Speed < -ReverseBelowSpeed)
    {
        Torque = BrakeTorque * Throttle;
    }
    else if (Throttle > 0.0f)
    {
        WheelSpeed = TopSpeed * Throttle;
        Torque = DriveTorque;
    }
    else if (Throttle < 0.0f && Speed > ReverseBelowSpeed)
    {
        Torque = BrakeTorque * -Throttle;
    }
    else if (Throttle < 0.0f)
    {
        WheelSpeed = ReverseSpeed * Throttle;
        Torque = DriveTorque;
    }
    SetWheels(WheelSpeed, Torque);
}

void MRoverController::UpdateSteering(float Speed, float FixedDeltaTime)
{
    // Steering narrows as the rover speeds up, so a full turn at speed does not roll it over
    const float SpeedShare = FMath::Clamp(FMath::Abs(Speed) / TopSpeed, 0.0f, 1.0f);
    const float AngleLimit = MaxSteeringAngle * FMath::Lerp(1.0f, SteeringAtTopSpeed, SpeedShare);
    const float WantedAngle = FMath::Clamp(Controls.Steer, -1.0f, 1.0f) * AngleLimit;
    const float MaxTurn = SteeringRate * FixedDeltaTime;
    SteeringAngle += FMath::Clamp(WantedAngle - SteeringAngle, -MaxTurn, MaxTurn);
}

void MRoverController::SetWheels(float WheelSpeed, float Torque)
{
    // With one speed for all, the wheels would fight the turn and the rover would plough wide on the Moon's grip
    const float Steered = FMath::DegreesToRadians(FMath::Abs(SteeringAngle));
    const bool bTurning = Steered > 1.0e-3f && SteeringReach > 0.0f;
    const float TurnRadius = bTurning ? SteeringReach * FMath::Cos(Steered) / FMath::Sin(Steered) : 0.0f;
    const float TurnSide = SteeringAngle >= 0.0f ? 1.0f : -1.0f;
    for (const FWheel& Wheel : Wheels)
    {
        FWheel3DComponent* const Settings = Wheel.Entity.FindComponentToEdit<FWheel3DComponent>();
        if (Settings == nullptr)
        {
            continue;
        }
        const float Along = Wheel.Rest.Location.X;
        const float Across = TurnRadius - TurnSide * Wheel.Rest.Location.Y;
        const float ArcShare = TurnRadius > 0.0f ? FMath::Sqrt(Along * Along + Across * Across) / TurnRadius : 1.0f;
        Settings->MotorSpeed = WheelSpeed * Wheel.DegreesPerCentimeter * ArcShare;
        Settings->MaxMotorTorque = FMath::Max(Torque, RollingTorque);
        Settings->SteeringAngle = SteeringAngle * Wheel.SteeringSign;
    }
}

void MRoverController::ResetUpright()
{
    // Only the heading is kept: the rover stands level, a little above where it was, and stops
    FTransformComponent& Transform = GetEntity().EditComponent<FTransformComponent>();
    Transform.Local.Rotation = Transform.Local.Rotation.GetYawOnly();
    Transform.Local.Location += FVector::Up() * ResetLift;
    Transform.bTeleport = true;
    StopBody(GetEntity());
    for (const FWheel& Wheel : Wheels)
    {
        FTransformComponent& WheelTransform = Wheel.Entity.EditComponent<FTransformComponent>();
        WheelTransform.Local = Wheel.Rest;
        WheelTransform.bTeleport = true;
        StopBody(Wheel.Entity);
    }
    SteeringAngle = 0.0f;
}

void MRoverController::StopBody(MEntity Entity)
{
    if (FBody3DComponent* const Body = Entity.FindComponentToEdit<FBody3DComponent>())
    {
        Body->Velocity = FVector::Zero();
        Body->AngularVelocity = FVector::Zero();
    }
}
