#pragma once

#include "Core/CoreMinimal.h"
#include "Particles/Types/FEffectRun.h"
#include "Particles/Types/FParticleRange.h"

// Takes the steps of emitters. Begin runs once for an emitter; Move and Show may then run for parts of its particles at the same time
class LParticleStepsLibrary final
{
public: // Functions
    LParticleStepsLibrary() = delete;

    /** How many particles are worked on at once, at most */
    static constexpr int32 MostAtOnce = 512;

    /** The step of DeltaTime seconds that Emitter of Effect takes now */
    [[nodiscard]] static FParticleMoment MakeMoment(const FEffectRun& Effect, const FParticleEmitter& Emitter, FEmitterRun& Run, float DeltaTime);

    /** Lets go of the particles whose life is over, takes the others along with the effect, and lets new ones appear */
    static void Begin(const FParticleEmitter& Emitter, FEmitterRun& Run, FParticleMoment& Moment, bool bStopped);

    /** Moves the particles from First on, Count of them, that were there before the step */
    static void Move(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count);

    /** Makes room for what is drawn of Run, once all its particles have moved */
    static void PrepareShown(const FParticleEmitter& Emitter, FEmitterRun& Run);

    /** Writes what is drawn of the particles from First on, Count of them, and adds the box around them to OutMin and OutMax */
    static void Show(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, FColor Tint, int32 First, int32 Count,
        FVector& OutMin, FVector& OutMax);

    /** Takes a step of DeltaTime seconds with every emitter, without showing it */
    static void Step(const FEffect& Effect, FEffectRun& Run, float DeltaTime);

private:
    /** The particles of Run from First on, Count of them */
    [[nodiscard]] static FParticleRange MakeRange(FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count);

    /** Makes room for Count particles */
    static void Reserve(FEmitterRun& Run, int32 Count);

    /** Puts the last particle in the place of the one at Index */
    static void Remove(FEmitterRun& Run, int32 Index);

    /** Adds Count particles that appear in the step Moment, all at its start with bAtOnce */
    static void Add(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 Count, bool bAtOnce);
};
