#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"
#include "World/MBehavior.h"

// Opens a door while something stands on it: the player, or a crate. Put it on an entity with a Collider 3D that
// is a sensor. The door is an entity with a Mover that does not loop
class MPressurePlate final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

private: // Functions
    /** Remembers what came on it, when it can move */
    void OnTouchBegin(const struct FTouch3D& Touch);

    /** Forgets what left it */
    void OnTouchEnd(MEntity Other);

private: // Variables
    /** The door that it opens */
    MPROPERTY(EditAnywhere, Tooltip("An entity with a Mover that does not loop"))
    FEntityRef Door{};

    /** What is on it now */
    TArray<MEntity> Pressing;

    /** True while the door is open, or opens */
    bool bOpen = false;
};
