#pragma once

#include "Core/CoreMinimal.h"

// Lets a body of physics float on water and drift with it, in 2D and in 3D. The body has to be dynamic
struct MSTRUCT(DisplayName("Floating")) CFloatingComponent final
{
    /** How much of it is under water when it lies still: 0.5 for half of it. From 1 on it sinks, the faster the larger this is */
    MPROPERTY(EditAnywhere, ClampMin(0.05f),
        Tooltip("How much of it is under water when it lies still. 0.1 for a ball, 0.5 for wood and 0.9 for ice. Above 1 it sinks"))
    float UnderWater = 0.5f;

    /** How strongly water slows it down and takes it along where it flows, per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How strongly water slows it down, and takes it along where it flows. 0 lets it bob for ever"))
    float Drag = 1.5f;

    /** How much of the waves it follows: 1 for all, 0 for a heavy ship that lies calm */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How much of the waves it follows. 1 for all, 0 for a heavy ship that lies calm"))
    float Waves = 1.0f;
};
