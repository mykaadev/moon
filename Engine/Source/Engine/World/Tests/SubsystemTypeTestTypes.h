#pragma once

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

// A component that a registered test subsystem is used with
struct FUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A second component, with a subsystem registered before the first's
struct FOtherUsedTestComponent final
{
    /** A number, so reflection describes the type */
    MPROPERTY(EditAnywhere)
    int32 Value = 0;
};

// A component whose entity gets Count generated children
struct FGeneratorTestComponent final
{
    /** How many children it gets */
    MPROPERTY(EditAnywhere)
    int32 Count = 2;
};

// A behavior that counts its steps and frames
class MCountingTestBehavior final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float) override { ++Calls; }
    void OnUpdate(float) override { ++Calls; }

public: // Variables
    /** How many times it ran */
    int32 Calls = 0;
};
