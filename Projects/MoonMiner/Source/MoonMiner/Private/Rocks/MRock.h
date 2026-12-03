#pragma once

#include "CoreMinimal.h"
#include "Run/RunTypes.h"
#include "World/MBehavior.h"

// A rock that holds ore: it turns back before it reaches the base, and back from the world edge
class MRock final : public MBehavior
{
public: // Functions
    /** Finds the run */
    void OnSetup() override;

    /** Turns the rock back from the base and the edge; the physics drifts and spins it */
    void OnFixedUpdate(float FixedDeltaTime) override;

public: // Variables
    /** How big the rock is, which picks its sprite */
    MPROPERTY(VisibleAnywhere, Category("Ore"))
    ERockSize Size = ERockSize::Small;

    /** Collision radius, in centimeters */
    MPROPERTY(VisibleAnywhere, Category("Ore"))
    float Radius = 0.0f;

    /** Ore left in the rock */
    MPROPERTY(EditAnywhere, Category("Ore"), ClampMin(0.0f))
    int32 Ore = 0;

    /** Ore the rock started with */
    MPROPERTY(VisibleAnywhere, Category("Ore"))
    int32 StartOre = 0;

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;
};
