#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "Particles/Types/FParticleRange.h"
#include "Particles/Types/FParticleSource.h"

// What a module of an emitter is about, in the order in which the modules do their work
enum class EParticleGroup : uint8
{
    Appear,   // When particles appear and how many
    Shape,    // Where they appear
    Start,    // What they are like at first
    Forces,   // What moves them
    OverLife, // How they change until they go
    Hits,     // What they meet on their way. These move particles after all others, so that nothing pushes one into a wall later
};

// How many particles a module lets appear in a step
struct FParticleBirths final
{
    /** How many. A part of one is kept for the next step */
    float Count = 0.0f;

    /** True when they appear in one moment, such as those of a blast; false when they spread over the step */
    bool bAtOnce = false;
};

// A part of an emitter that does one thing, such as let its particles fall. Derive your own modules from it.
// A module is the same for every emitter that uses it, so it keeps nothing itself
struct MSTRUCT(Kind, DisplayName("Module")) FParticleModule
{
public: // Functions
    /** Virtual, as an emitter holds modules of any type */
    virtual ~FParticleModule() = default;

    /** What it is about */
    [[nodiscard]] virtual EParticleGroup GetGroup() const { return EParticleGroup::Forces; }

    /** How many particles it lets appear in the step Moment */
    [[nodiscard]] virtual FParticleBirths Appear([[maybe_unused]] const FParticleMoment& Moment) const { return FParticleBirths(); }

    /** Another emitter of the effect whose particles it lets some appear at, such as the splash of a drop; none for most */
    [[nodiscard]] virtual FParticleSource GetSource() const { return FParticleSource(); }

    /** Says what particles that appear are like: where they are, how fast they go, how large they are */
    virtual void Start([[maybe_unused]] FParticleRange& New) const {}

    /** Changes the speed of particles for one step. Runs on several threads at once, for other particles in each */
    virtual void Move([[maybe_unused]] FParticleRange& Range) const {}

    /** Says what particles look like now. Runs on several threads at once, for other particles in each */
    virtual void Show([[maybe_unused]] FParticleRange& Range) const {}

public: // Variables
    /** False to leave it out */
    MPROPERTY()
    bool bOn = true;
};
