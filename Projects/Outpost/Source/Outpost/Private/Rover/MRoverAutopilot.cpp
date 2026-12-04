#include "Rover/MRoverAutopilot.h"

#include "Rover/MRoverController.h"

void MRoverAutopilot::OnSetup()
{
    Controller = FindBehavior<MRoverController>();
}

void MRoverAutopilot::FollowRoute(TArrayView<const FVector> InWaypoints, bool bInLoop)
{
    Waypoints.Clear();
    for (const FVector& Waypoint : InWaypoints)
    {
        Waypoints.Add(Waypoint);
    }
    bLoop = bInLoop;
    NextWaypoint = 0;
    LapCount = 0;
    StuckSeconds = 0.0f;
    BackOutSeconds = 0.0f;
}

void MRoverAutopilot::OnFixedUpdate(float FixedDeltaTime)
{
    if (Controller == nullptr)
    {
        return;
    }
    const bool bFinished = !bLoop && LapCount > 0;
    if (Waypoints.IsEmpty() || bFinished)
    {
        Controller->SetControls({.bHandbrake = true});
        return;
    }

    // The next waypoint in the rover's own frame: ahead is +X, right is +Y
    const FTransform Rover = GetEntity().ComputeWorldTransform();
    FVector ToTarget = Waypoints[NextWaypoint] - Rover.Location;
    ToTarget.Z = 0.0f;
    if (ToTarget.Length() < ArriveRadius)
    {
        NextWaypoint = (NextWaypoint + 1) % Waypoints.Num();
        LapCount += NextWaypoint == 0 ? 1 : 0;
        return;
    }
    const FVector Local = Rover.Rotation.Inverse().RotateVector(ToTarget);
    const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
    const float Steer = FMath::Clamp(Angle / FullSteeringAngle, -1.0f, 1.0f);

    // Held against something: back out with the wheels turned the other way, then try again
    if (BackOutSeconds > 0.0f)
    {
        BackOutSeconds -= FixedDeltaTime;
        Controller->SetControls({.Throttle = -1.0f, .Steer = -Steer});
        return;
    }
    // Slower into sharper turns: on the Moon's grip a fast rover slides wide and circles a waypoint it cannot reach
    const float Sharpness = FMath::Clamp(FMath::Abs(Angle) / SharpTurnAngle, 0.0f, 1.0f);
    const float Speed = Controller->GetForwardSpeed();
    const float WantedSpeed = FMath::Lerp(Controller->GetTopSpeed() * CruiseThrottle, TurnSpeed, Sharpness);
    const float Throttle = Speed > WantedSpeed + TurnSpeed * 0.5f ? -TurnBrake : FMath::Lerp(CruiseThrottle, TurnThrottle, Sharpness);
    StuckSeconds = Speed < StuckSpeed ? StuckSeconds + FixedDeltaTime : 0.0f;
    if (StuckSeconds > StuckTime)
    {
        StuckSeconds = 0.0f;
        BackOutSeconds = BackOutTime;
    }
    Controller->SetControls({.Throttle = Throttle, .Steer = Steer});
}
