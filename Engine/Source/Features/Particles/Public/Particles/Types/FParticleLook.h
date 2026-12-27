#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "Particles/Types/FParticleRange.h"

// What the particles of an emitter are drawn as
struct MSTRUCT(Kind, DisplayName("Look")) FParticleLook
{
    /** Virtual, as an emitter holds a look of any type */
    virtual ~FParticleLook() = default;

    /** Says in Out how the particles are drawn */
    virtual void Describe([[maybe_unused]] struct FRenderParticles& Out) const {}

    /** Says what particles look like now, after the modules. Runs on several threads at once, for other particles in each */
    virtual void Show([[maybe_unused]] FParticleRange& Range) const {}
};
