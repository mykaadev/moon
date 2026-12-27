#pragma once

#include "Core/CoreMinimal.h"
#include "Particles/Types/FEffectRun.h"
#include "Particles/Types/FParticleRange.h"

// Takes the steps of emitters. Listen runs once for an effect and Begin for each of its emitters; Move and Show may then run for parts of its particles at the same time
class LParticleStepsLibrary final
{
public: // Functions
    LParticleStepsLibrary() = delete;

    /** How many particles are worked on at once, at most */
    static constexpr int32 MostAtOnce = 512;

    /** The step of DeltaTime seconds that Emitter of Effect takes now */
    [[nodiscard]] static FParticleMoment MakeMoment(const FEffectRun& Effect, const FParticleEmitter& Emitter, FEmitterRun& Run, float DeltaTime);

    /** Before a step of DeltaTime seconds: finds what happened to the particles that emitters of Effect wait for */
    static void Listen(const FEffect& Effect, FEffectRun& Run, float DeltaTime);

    /** Lets go of the particles of emitter Index whose life is over, takes the others along with the effect, and lets new ones appear */
    static void Begin(const FEffect& Effect, FEffectRun& Effects, int32 Index, FParticleMoment& Moment);

    /** Moves the particles from First on, Count of them, that were there before the step. Adds to OutHits those that hit something, when
     * somebody waits for it */
    static void Move(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count, TArray<FParticleEvent>& OutHits);

    /** Makes room for what is drawn of Run, once all its particles have moved */
    static void PrepareShown(const FParticleEmitter& Emitter, FEmitterRun& Run);

    /** Writes what is drawn of the particles from First on, Count of them, and adds the box around them to OutMin and OutMax */
    static void Show(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, FColor Tint, int32 First, int32 Count,
        FVector& OutMin, FVector& OutMax);

    /** Takes a step of DeltaTime seconds with every emitter, without showing it */
    static void Step(const FEffect& Effect, FEffectRun& Run, float DeltaTime);

    /** The place in Effect of the emitter whose living particles leave those of Emitter behind, or -1 */
    [[nodiscard]] static int32 FindFollowed(const FEffect& Effect, const FParticleEmitter& Emitter);

private:
    /** Where a particle appears that comes from one of another emitter */
    struct FSeed
    {
        /** What happened to the other one, and what waits for it */
        const FParticleEvent* Event = nullptr;
        FParticleSource Source;

        /** How long before the end of the step it appears, in seconds */
        float Passed = 0.0f;
    };

    /** The emitter of Effect with the name Name, or IndexNone */
    [[nodiscard]] static int32 FindEmitter(const FEffect& Effect, FStringView Name);

    /** The particles of Run from First on, Count of them */
    [[nodiscard]] static FParticleRange MakeRange(FEmitterRun& Run, const FParticleMoment& Moment, int32 First, int32 Count);

    /** Makes room for Count particles */
    static void Reserve(FEmitterRun& Run, int32 Count);

    /** Lets go of the particles whose life is over, and takes the others along with the effect */
    static void LetGo(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment);

    /** The same where a band goes along the particles: they stay in the order in which they appeared */
    static void LetGoInOrder(FEmitterRun& Run);

    /** Adds the particles that the emitter lets appear by itself, in the last Left seconds of the step */
    static void AddOwn(const FParticleEmitter& Emitter, FEmitterRun& Run, FParticleMoment& Moment, float Left);

    /** Copies Count particles from From on to To on, which comes before it */
    static void Copy(FEmitterRun& Run, int32 From, int32 To, int32 Count);

    /** Makes Count particles as the modules want them, as the effect sees them */
    static FParticleRange Make(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 Count);

    /** Puts the new particle at Index, which appears Passed seconds before the end of the step, into the world at Place */
    static void Place(FParticleRange& New, int32 Index, const FParticlePlace& Place, const FVector& Speed, float Passed);

    /** Adds the particles that Source lets appear at those of the emitter From */
    static void AddAfter(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, const FParticleSource& Source, const FEmitterRun& From);

    /** Place turned so that its up is Up */
    [[nodiscard]] static FParticlePlace TurnUp(const FParticlePlace& Place, const FVector& Up);

    /** Tells those who wait for it that the particles of New appeared */
    static void TellNew(FEmitterRun& Run, const FParticleRange& New);

    /** Adds Count particles that appear in the step Moment, all at its start with bAtOnce */
    static void Add(const FParticleEmitter& Emitter, FEmitterRun& Run, const FParticleMoment& Moment, int32 Count, bool bAtOnce);
};
