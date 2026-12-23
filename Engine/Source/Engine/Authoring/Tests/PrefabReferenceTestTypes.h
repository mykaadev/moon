#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"
#include "World/MBehavior.h"

// A component that points at another entity of its prefab
struct FAimTestComponent final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};

// Three behaviors that a prefab gains, loses or puts in another order
class MFollowTestHum final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class MFollowTestGlow final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class MFollowTestSway final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};
