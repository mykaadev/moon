#pragma once

#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A coin to find. Put it on an entity with a Collider 3D that is a sensor. Its picture is a child, so that the
// picture can turn while the sensor stays still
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
    FString CollectedBy{"Player"};

    /** Plays when it is found */
    MPROPERTY(EditAnywhere)
    FSoundCue Sound{};
};
