#pragma once

#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// The base: inside its ring the ship's oxygen refills and its ore is banked. It turns slowly
class MBase final : public MBehavior
{
public: // Functions
    /** Runs after the physics has moved the ship */
    MBase();

    /** Finds the run and the world's sounds */
    void OnSetup() override;

    /** Refills and banks while the ship is inside the ring */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** Turns the base */
    void OnUpdate(float DeltaTime) override;

public: // Variables
    /** Turning speed, in degrees per second */
    MPROPERTY(EditAnywhere)
    float TurnRate = 5.73f;

    /** Ore banked */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue BankSound{.Volume = 0.7f};

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;

    /** The world's sounds, or null in a world without them */
    class MSoundPlayer* Sounds = nullptr;
};
