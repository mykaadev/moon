#pragma once

#include "World/Behaviors/BBehavior.h"
#include "World/Types/FEntityRef.h"

// A behavior that turns its entity, which the rock prefab has
class BPrefabTestSpinBehavior final : public BBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override { Angle += Speed * FixedDeltaTime; }

public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;

    /** What it turns around */
    MPROPERTY(EditAnywhere)
    FEntityRef Around;

    /** A note, which may hold any text */
    MPROPERTY(EditAnywhere)
    FString Note;

    /** How far it has turned */
    float Angle = 0.0f;
};
