#pragma once

#include "World/Behaviors/BBehavior.h"

// Two behaviors whose order a test changes
class BGroupTestFirstBehavior final : public BBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class BGroupTestSecondBehavior final : public BBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};
