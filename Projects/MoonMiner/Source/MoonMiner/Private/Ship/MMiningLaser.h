#pragma once

#include "Audio/AudioTypes.h"
#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Takes ore from the rock in range while the ship's laser is on, and removes rocks that run out.
// It hums while it mines, and each ore clinks at its rock
class MMiningLaser final : public MBehavior
{
public: // Functions
    /** Runs after the physics has moved the ship */
    MMiningLaser();

    /** Finds the run, the ship's controller and the world's sounds */
    void OnSetup() override;

    /** Stops the hum */
    void OnDisable() override;

    /** Mines the rock in range */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** The rock being mined, or an invalid entity */
    [[nodiscard]] MEntity GetTarget() const { return Target; }

public: // Variables
    /** Seconds to mine one ore */
    MPROPERTY(EditAnywhere, ClampMin(0.05f))
    float Interval = 0.35f;

    /** The laser's hum, a loop while it mines */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue HumSound{.Volume = 0.35f};

    /** One ore mined */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue OreSound{.Volume = 0.6f};

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;

    /** The ship's controller, whose controls switch the laser */
    class MShipController* Controller = nullptr;

    /** The rock being mined, or an invalid entity */
    MEntity Target{};

    /** Time spent on the current ore, in seconds */
    float Timer = 0.0f;

    /** The world's sounds, or null in a world without them */
    class MSoundPlayer* Sounds = nullptr;

    /** The hum while it plays */
    FSoundHandle HumLoop{};
};
