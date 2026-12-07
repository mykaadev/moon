#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Drives the rover along a route of waypoints without a player, for automated runs, screenshots
// and benchmarks: it steers toward the next waypoint, brakes for sharp turns, and backs out
// when something holds it. It drives well enough to show the rover moving, not to win
//
//     RoverEntity.AddBehavior<MRoverAutopilot>().FollowRoute(Waypoints, true);
class MRoverAutopilot final : public MBehavior
{
public: // Functions
    /** Finds the rover's controller */
    void OnSetup() override;

    /** Gives the controller the controls that lead to the next waypoint */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** Drives along Waypoints, in centimeters, from the first; with bInLoop, starts again after the last */
    void FollowRoute(TArrayView<const FVector> InWaypoints, bool bInLoop);

    /** Times the last waypoint was reached */
    [[nodiscard]] int32 GetLapCount() const { return LapCount; }

    /** The waypoint the rover drives to now */
    [[nodiscard]] int32 GetNextWaypoint() const { return NextWaypoint; }

    /** The route's waypoints, in centimeters */
    [[nodiscard]] TArrayView<const FVector> GetWaypoints() const { return Waypoints; }

    /** Times something held the rover and it backed out, since the route was given */
    [[nodiscard]] int32 GetBackOutCount() const { return BackOutCount; }

private:
    /** How sharp the turn ahead is, from 0 to 1: the angle to the waypoint, or of the corner at it once ToTarget says
     *  it is near */
    [[nodiscard]] float GetSharpness(const FVector& ToTarget, float Angle) const;

    /** Counts the time the rover is held at Speed, and starts backing out once it was held too long */
    void CheckHeld(float Speed, float FixedDeltaTime);

private: // Variables
    /** How near a waypoint counts as reached, in centimeters, on the ground */
    MPROPERTY(EditAnywhere, ClampMin(50.0f))
    float ArriveRadius = 450.0f;

    /** The angle to the waypoint that asks for full steering, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FullSteeringAngle = 30.0f;

    /** The throttle on a straight, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float CruiseThrottle = 0.85f;

    /** The throttle in a sharp turn, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float TurnThrottle = 0.4f;

    /** The fastest the rover goes into a sharp turn, in centimeters per second; faster, it brakes, since the Moon's
     *  grip cannot turn it */
    MPROPERTY(EditAnywhere, ClampMin(10.0f))
    float TurnSpeed = 150.0f;

    /** The angle to the waypoint, or of the corner at it, that counts as a sharp turn, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float SharpTurnAngle = 60.0f;

    /** How near the waypoint the rover begins to slow for the corner at it, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float CornerDistance = 1200.0f;

    /** How hard the rover brakes for a turn, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float TurnBrake = 0.7f;

    /** Below this speed, with the throttle on, the rover counts as held, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float StuckSpeed = 30.0f;

    /** Seconds held before the rover backs out */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float StuckTime = 2.0f;

    /** Seconds the rover backs out for */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float BackOutTime = 1.5f;

    /** The rover's controller, on the same entity; null without one */
    class MRoverController* Controller = nullptr;

    /** The route, in centimeters */
    TArray<FVector> Waypoints;

    /** The waypoint the rover drives to now */
    int32 NextWaypoint = 0;

    /** Times the last waypoint was reached */
    int32 LapCount = 0;

    /** Seconds the rover has been held */
    float StuckSeconds = 0.0f;

    /** Seconds of backing out left */
    float BackOutSeconds = 0.0f;

    /** Times the rover backed out */
    int32 BackOutCount = 0;

    /** True to start the route again after its last waypoint */
    bool bLoop = false;
};
