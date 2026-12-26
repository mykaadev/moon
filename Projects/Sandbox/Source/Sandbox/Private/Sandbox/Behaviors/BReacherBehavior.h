#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Says where a hand can go: to an entity while it is near and not behind. Values of the character's animation graph follow this
class BReacherBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnUpdate(float DeltaTime) override;
    //~ End BBehavior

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
