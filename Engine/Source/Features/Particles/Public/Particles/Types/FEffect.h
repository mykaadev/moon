#pragma once

#include "Particles/Types/FEffectValue.h"
#include "Particles/Types/FParticleLook.h"
#include "Particles/Types/FParticleModule.h"

// One stream of particles of an effect, such as its smoke
struct MSTRUCT(DisplayName("Emitter")) FParticleEmitter final
{
public: // Functions
    /** True when its particles only appear at those of other emitters, so that it has no time of its own */
    [[nodiscard]] bool WaitsForOthers() const;

public: // Variables
    /** What people call it */
    MPROPERTY(EditAnywhere)
    FString Name = "Emitter";

    /** False to leave it out */
    MPROPERTY(EditAnywhere, DisplayName("On"))
    bool bOn = true;

    /** How long after the effect it starts, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"), Tooltip("How long after the effect it starts"))
    float Delay = 0.0f;

    /** How long it lets particles appear, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.01f), Units("s"), Tooltip("How long it lets particles appear, or how long a round of it is"))
    float Duration = 2.0f;

    /** True to start again after that, for as long as the effect plays */
    MPROPERTY(EditAnywhere, DisplayName("Loops"), Tooltip("Starts again after its Duration, for as long as the effect plays"))
    bool bLoops = true;

    /** True when its particles go along with the effect, such as an aura; false when they stay behind, such as smoke */
    MPROPERTY(EditAnywhere, DisplayName("Follows"),
        Tooltip("Its particles go along when the effect moves, as an aura does. Else they stay behind, as smoke does"))
    bool bFollows = false;

    /** The most particles that it has at once */
    MPROPERTY(EditAnywhere, DisplayName("Most at Once"), ClampMin(1), ClampMax(500000), Tooltip("It lets no more particles appear while it has this many"))
    int32 Most = 1000;

    /** What its particles do */
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FParticleModule>> Modules;

    /** What they are drawn as */
    MPROPERTY(EditAnywhere)
    TAnyOf<FParticleLook> Look;
};

// Particles that play together, such as the flames, the smoke and the sparks of a fire
struct MSTRUCT(DisplayName("Effect"), Tooltip("particles that play together, such as the flames, the smoke and the sparks of a fire")) FEffect final
{
public: // Functions
    /** A small fountain of dots, for a new file */
    [[nodiscard]] static FEffect MakeNew();

public: // Variables
    /** How long it has played already when it starts, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(30.0f), Units("s"),
        Tooltip("Starts as if it had played this long, so that smoke is in the air at once"))
    float WarmUp = 0.0f;

    /** Numbers that a game can set while it plays */
    MPROPERTY(EditAnywhere, Tooltip("Numbers that the game can set while the effect plays"))
    TArray<FEffectValue> Values;

    /** Its emitters, from the back to the front */
    MPROPERTY(EditAnywhere, Tooltip("From the back to the front: the last one is drawn over the others"))
    TArray<FParticleEmitter> Emitters;
};
