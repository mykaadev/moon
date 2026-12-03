#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Takes ore from the rock in range while the ship's laser is on, and removes rocks that run out
class MMiningLaser final : public MBehavior
{
public: // Functions
    /** Runs after the physics has moved the ship */
    MMiningLaser();

    /** Finds the run and the ship's controller */
    void OnSetup() override;

    /** Mines the rock in range */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** The rock being mined, or an invalid entity */
    [[nodiscard]] MEntity GetTarget() const { return Target; }

public: // Variables
    /** Seconds to mine one ore */
    MPROPERTY(EditAnywhere, ClampMin(0.05f))
    float Interval = 0.35f;

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;

    /** The ship's controller, whose controls switch the laser */
    class MShipController* Controller = nullptr;

    /** The rock being mined, or an invalid entity */
    MEntity Target{};

    /** Time spent on the current ore, in seconds */
    float Timer = 0.0f;
};
