#pragma once

#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// The pad that finishes the round when the player steps on it with all coins
class BGoalBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End BBehavior

private: // Functions
    /** Finishes the round when the player has all coins */
    void OnTouchBegin(const struct FTouch3D& Touch);

private: // Variables
    /** The color of the pad when all coins are found */
    MPROPERTY(EditAnywhere, Tooltip("The color of the pad when all coins are found"))
    FColor ReadyTint = FColor::FromHex(0x58D68D);

    /** Plays when the round is finished */
    MPROPERTY(EditAnywhere)
    FSoundCue Sound;

    /** The round of the world */
    class SRoundSubsystem* Round = nullptr;

    /** True after the pad changed its color */
    bool bReady = false;
};
