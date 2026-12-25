#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Says where a hand can go: to an entity while it is near and not behind. Values of the character's animation graph follow this
class MReacher final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** The name of the entity that the hand goes to */
    MPROPERTY(EditAnywhere)
    FString What;

    /** How near that has to be, from the feet */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    float Distance = 60.0f;

    /** True while it is near */
    MPROPERTY(VisibleAnywhere, Transient, Category("Now"))
    bool bReaches = false;

    /** Where it is, in the world */
    MPROPERTY(VisibleAnywhere, Transient, Category("Now"))
    FVector Place;
};
