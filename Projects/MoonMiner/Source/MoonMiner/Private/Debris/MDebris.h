#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A piece of debris that crosses the field: it wraps around the world edge, and hits the ship it touches
class MDebris final : public MBehavior
{
public: // Functions
    /** Finds the run, and listens for touches */
    void OnSetup() override;

    /** Wraps the piece around the world edge, and hits the ship while it still touches it */
    void OnFixedUpdate(float FixedDeltaTime) override;

private:
    /** Hits the ship when the piece begins to touch it */
    void OnTouchBegin(const struct FTouch2D& Touch);

    /** Notes that the piece left what it touched */
    void OnTouchEnd(MEntity Other);

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;

    /** True while the piece touches the ship */
    bool bTouchingShip = false;
};
