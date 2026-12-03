#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// The base: inside its ring the ship's oxygen refills and its ore is banked
class MBase final : public MBehavior
{
public: // Functions
    /** Runs after the physics has moved the ship */
    MBase();

    /** Finds the run */
    void OnSetup() override;

    /** Refills and banks while the ship is inside the ring */
    void OnFixedUpdate(float FixedDeltaTime) override;

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;
};
