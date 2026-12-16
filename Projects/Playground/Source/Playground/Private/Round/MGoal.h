#pragma once

#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// The pad that finishes the round when the player steps on it with all coins. Put it on an entity with a
// Static Mesh and a Collider 3D that is a sensor. It changes its color when the last coin is found
class MGoal final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private: // Functions
    /** Finishes the round when the player has all coins */
    void OnTouchBegin(const struct FTouch3D& Touch);

private: // Variables
    /** The color of the pad when all coins are found */
    MPROPERTY(EditAnywhere, Tooltip("The color of the pad when all coins are found"))
    FColor ReadyTint = FColor::FromHex(0x58D68D);

    /** Plays when the round is finished */
    MPROPERTY(EditAnywhere)
    FSoundCue Sound{};

    /** The round of the world */
    class MRound* Round = nullptr;

    /** True after the pad changed its color */
    bool bReady = false;
};
