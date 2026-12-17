#pragma once

#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A coin to find; needs a sensor Collider 3D, and its picture is a child that can turn
class MCoin final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    //~ End MBehavior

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
