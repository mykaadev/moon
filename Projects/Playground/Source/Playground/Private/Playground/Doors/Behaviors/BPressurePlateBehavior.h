#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Types/FEntityRef.h"

// Opens a door while something stands on it; needs a sensor Collider 3D and a Mover
class BPressurePlateBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

private: // Functions
    /** Remembers what came on it, when it can move */
    void OnTouchBegin(const struct FTouch3D& Touch);

    /** Forgets what left it */
    void OnTouchEnd(FEntity Other);

private: // Variables
    /** The door that it opens */
    MPROPERTY(EditAnywhere, Tooltip("An entity with a Mover that does not loop"))
    FEntityRef Door;

    /** What is on it now */
    TArray<FEntity> Pressing;

    /** True while the door is open, or opens */
    bool bOpen = false;
};
