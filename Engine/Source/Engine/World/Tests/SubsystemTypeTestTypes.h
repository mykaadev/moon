#pragma once

#include "World/Behaviors/BBehavior.h"

// A component that a registered test subsystem is used with
struct CUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A second component, with a subsystem registered before the first's
struct COtherUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A component whose entity gets Count generated children
struct CGeneratorTestComponent final
{
    /** How many children it gets */
    MPROPERTY(EditAnywhere)
    int32 Count = 2;
};

// A behavior that counts its steps and frames
class BCountingTestBehavior final : public BBehavior
{
public: // Functions
    void OnFixedUpdate(float) override { ++Calls; }
    void OnUpdate(float) override { ++Calls; }

public: // Variables
    /** How many times it ran */
    int32 Calls = 0;
};
