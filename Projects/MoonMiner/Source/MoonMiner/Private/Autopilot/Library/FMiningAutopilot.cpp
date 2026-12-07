#include "Autopilot/Library/FMiningAutopilot.h"

FShipControls FMiningAutopilot::Decide(const MMiningRun& Run)
{
    const FShip Ship = Run.GetShip();
    const float MetersFromBase = Ship.Position.Length() / 100.0f;
    const float OxygenHome = OxygenReserve + MetersFromBase * OxygenPerMeter;
    const bool bGoHome = Run.GetCarriedOre() >= FullHold || Run.GetOxygen() < OxygenHome;

    if (bGoHome || Run.GetRocks().IsEmpty())
    {
        FShipControls Controls = FlyTo(Ship, FVector2::Zero(), Run.GetSettings().BaseRadius * 0.5f);
        Controls.bMine = false;
        return Controls;
    }

    // Mine when a rock is in range: stop and hold the laser
    if (Run.GetRockInRange().IsSet())
    {
        FShipControls Controls;
        Controls.bBrake = true;
        Controls.bMine = true;
        return Controls;
    }

    // The rocks are a copy, kept here so Closest stays valid
    const TArray<FOreRock> Rocks = Run.GetRocks();
    const FOreRock* Closest = nullptr;
    for (const FOreRock& Rock : Rocks)
    {
        if (Closest == nullptr || FVector2::DistanceSquared(Rock.Position, Ship.Position) < FVector2::DistanceSquared(Closest->Position, Ship.Position))
        {
            Closest = &Rock;
        }
    }
    return FlyTo(Ship, Closest->Position, Closest->Radius + Run.GetSettings().MiningRange * 0.5f);
}

FShipControls FMiningAutopilot::FlyTo(const FShip& Ship, FVector2 Target, float StopDistance)
{
    FShipControls Controls;
    const FVector2 ToTarget = Target - Ship.Position;
    const float Distance = ToTarget.Length();

    // Shortest turn toward the target, from -Pi to Pi
    float AngleError = ToTarget.GetAngle() - Ship.Angle;
    AngleError -= 2.0f * FMath::Pi * FMath::Floor((AngleError + FMath::Pi) / (2.0f * FMath::Pi));
    Controls.Turn = FMath::Clamp(AngleError * 3.0f, -1.0f, 1.0f);

    // Speed that still lets the ship stop at the target, with a margin
    const float Remaining = FMath::Max(0.0f, Distance - StopDistance);
    const float SafeSpeed = FMath::Sqrt(2.0f * 600.0f * Remaining);
    const float Speed = Ship.Velocity.Length();
    Controls.bThrust = FMath::Abs(AngleError) < 0.4f && Speed < SafeSpeed && Remaining > 0.0f;
    Controls.bBrake = Speed > SafeSpeed + 50.0f || (FMath::Abs(AngleError) > 1.5f && Speed > 150.0f);
    return Controls;
}
