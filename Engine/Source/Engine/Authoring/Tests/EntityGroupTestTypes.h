#pragma once

#include "MAuthoringTestProject.h"
#include "World/MBehavior.h"

// Two behaviors whose order a test changes
class MGroupTestFirst final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class MGroupTestSecond final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};
