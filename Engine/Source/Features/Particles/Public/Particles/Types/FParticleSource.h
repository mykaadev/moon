#pragma once

#include "Particles/Types/FParticleEvent.h"

// The particles of another emitter that a module waits for, to let its own appear there
struct FParticleSource final
{
    /** The name of the other emitter; empty for a module that waits for none */
    FStringView Emitter;

    /** What has to happen to its particles */
    EParticleEvent When = EParticleEvent::Goes;

    /** How many appear each time, or in each second of a life with Lives */
    const struct FParticleNumber* Count = nullptr;

    /** How much of the other particle's speed they get, from 0 to 1 */
    float Speed = 0.0f;

    /** True when they get its color too */
    bool bColor = false;
};
