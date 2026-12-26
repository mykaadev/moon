#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Types/FEntityRef.h"

// A component that points at another entity of its prefab
struct CAimTestComponent final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};

// Three behaviors that a prefab gains, loses or puts in another order
class BFollowTestHumBehavior final : public BBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class BFollowTestGlowBehavior final : public BBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class BFollowTestSwayBehavior final : public BBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};
