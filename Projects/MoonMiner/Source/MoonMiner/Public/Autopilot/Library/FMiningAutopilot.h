#pragma once

#include "CoreMinimal.h"
#include "Run/MMiningRun.h"

#if !ENGINE_BUILD_SHIPPING

// Flies the ship without a player, for automated runs and screenshots: it mines the
// closest rock and flies home when the hold is full or the oxygen runs low. It plays
// well enough to touch every rule, not to win
//
//     Run.Step(FMiningAutopilot::Decide(Run), FixedDeltaTime);
class FMiningAutopilot final
{
public: // Functions
    FMiningAutopilot() = delete;

    /** The controls for the next step of Run */
    [[nodiscard]] static FShipControls Decide(const MMiningRun& Run);

private:
    /** Controls that turn toward Target and arrive there with almost no speed */
    [[nodiscard]] static FShipControls FlyTo(const FShip& Ship, FVector2 Target, float StopDistance);

private: // Variables
    /** Ore in the hold that sends the ship home */
    static constexpr int32 FullHold = 12;

    /** Oxygen kept in reserve for the way home, on top of what the distance needs */
    static constexpr float OxygenReserve = 15.0f;

    /** Oxygen that the way home needs for each meter of distance */
    static constexpr float OxygenPerMeter = 0.6f;
};

#endif
