#include "Rover/MRoverAutopilot.h"

#include "Game/GameTypes.h"
#include "Rover/MRoverController.h"
#include "World/MWorld.h"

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
    BackOutCount = 0;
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
        if (NextWaypoint == 0)
        {
            ++LapCount;
            FLog::Info(LogOutpost, "The autopilot finished lap {}, having backed out {} times.", LapCount, BackOutCount);
        }
        return;
    }
    const FVector Local = Rover.Rotation.Inverse().RotateVector(ToTarget);
    const float Angle = FMath::RadiansToDegrees(FVector2{Local.X, Local.Y}.GetAngle());
    const float Steer = FMath::Clamp(Angle / FullSteeringAngle, -1.0f, 1.0f);

    // Held against something: back out with the wheels turned the other way, then try again
    if (BackOutSeconds > 0.0f)
    {
        BackOutSeconds -= FixedDeltaTime;
        Controller->SetControls({.Throttle = -1.0f, .Steer = -Steer});
        return;
    }
    // Slower into sharper turns, as the Moon's grip brakes slowly: a fast rover slides wide and circles a waypoint it
    // cannot reach
    const float Sharpness = GetSharpness(ToTarget, Angle);
    const float Speed = Controller->GetForwardSpeed();
    const float WantedSpeed = FMath::Lerp(Controller->GetTopSpeed() * CruiseThrottle, TurnSpeed, Sharpness);
    const float Throttle = Speed > WantedSpeed ? -TurnBrake : FMath::Lerp(CruiseThrottle, TurnThrottle, Sharpness);
    CheckHeld(Speed, FixedDeltaTime);
    Controller->SetControls({.Throttle = Throttle, .Steer = Steer});
}

float MRoverAutopilot::GetSharpness(const FVector& ToTarget, float Angle) const
{
    float Turn = FMath::Abs(Angle);
    const bool bHasCorner = bLoop || NextWaypoint + 1 < Waypoints.Num();
    if (bHasCorner && ToTarget.Length() < CornerDistance)
    {
        const FVector Leg = Waypoints[(NextWaypoint + 1) % Waypoints.Num()] - Waypoints[NextWaypoint];
        const float Corner = FMath::Atan2(ToTarget.X * Leg.Y - ToTarget.Y * Leg.X, ToTarget.X * Leg.X + ToTarget.Y * Leg.Y);
        Turn = FMath::Max(Turn, FMath::Abs(FMath::RadiansToDegrees(Corner)));
    }
    return FMath::Clamp(Turn / SharpTurnAngle, 0.0f, 1.0f);
}

void MRoverAutopilot::CheckHeld(float Speed, float FixedDeltaTime)
{
    StuckSeconds = Speed < StuckSpeed ? StuckSeconds + FixedDeltaTime : 0.0f;
    if (StuckSeconds > StuckTime)
    {
        StuckSeconds = 0.0f;
        BackOutSeconds = BackOutTime;
        ++BackOutCount;
    }
}
