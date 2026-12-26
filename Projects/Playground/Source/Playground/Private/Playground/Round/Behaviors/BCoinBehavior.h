#pragma once

#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// A coin to find; needs a sensor Collider 3D, and its picture is a child that can turn
class BCoinBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    //~ End BBehavior

private: // Functions
    /** Counts the coin as found when the right one touches it, and takes it out of the world */
    void OnTouchBegin(const struct FTouch3D& Touch);

private: // Variables
    /** The collider layer that can collect it */
    MPROPERTY(EditAnywhere, Tooltip("The collider layer that can collect it, such as Player or Cart"))
    FString CollectedBy = "Player";

    /** Plays when it is found */
    MPROPERTY(EditAnywhere)
    FSoundCue Sound;
};
