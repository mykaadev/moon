#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "Particles/Types/FParticleRange.h"

// How a band goes along the particles of an emitter, from the oldest to the newest
struct FParticleBand final
{
    /** How many centimeters of it one texture covers; 0 for all of the band, however long it is */
    float TextureLength = 0.0f;
};

// What the particles of an emitter are drawn as
struct MSTRUCT(Kind, DisplayName("Look")) FParticleLook
{
    /** Virtual, as an emitter holds a look of any type */
    virtual ~FParticleLook() = default;

    /** Says in Out how the particles are drawn */
    virtual void Describe([[maybe_unused]] struct FRenderParticles& Out) const {}

    /** How a band goes along the particles; unset when each is drawn on its own */
    [[nodiscard]] virtual TOptional<FParticleBand> GetBand() const { return {}; }

    /** Says what particles look like now, after the modules. Runs on several threads at once, for other particles in each */
    virtual void Show([[maybe_unused]] FParticleRange& Range) const {}
};
