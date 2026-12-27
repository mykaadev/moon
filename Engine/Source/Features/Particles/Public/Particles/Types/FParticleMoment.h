#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Particles/Types/FEffectValue.h"
#include "Particles/Types/FParticlePlace.h"

// The step that an emitter takes now, as its modules see it
struct FParticleMoment final
{
public: // Functions
    /** True when the emitter passes Seconds after its start in this step, also in a later round of one that loops */
    [[nodiscard]] bool Passes(float Seconds) const;

    /** The value Name of the effect, or Otherwise when it has none */
    [[nodiscard]] float GetValue(FStringView Name, float Otherwise) const;

    /** A random way of length 1, as the effect sees it: all around, or on the plane of a 2D scene */
    [[nodiscard]] FVector PickWay() const;

    /** A random way of length 1, at most Degrees from Way, as the effect sees it */
    [[nodiscard]] FVector PickWay(const FVector& Way, float Degrees) const;

    /** How much of its time the emitter has run, from 0 to 1 */
    [[nodiscard]] float GetShare() const { return Duration > 0.0f ? LMathLibrary::Min(Time / Duration, 1.0f) : 0.0f; }

public: // Variables
    /** How long the step is, in seconds */
    float DeltaTime = 0.0f;

    /** When the step starts, in seconds after the start of the emitter or of its round */
    float Time = 0.0f;

    /** How long the emitter has run in all its rounds, in seconds */
    float Total = 0.0f;

    /** How long the emitter, or a round of it, runs, in seconds */
    float Duration = 1.0f;

    /** True when it starts again after that */
    bool bLoops = false;

    /** Where the effect is, and where it was before the step */
    FParticlePlace Place;
    FParticlePlace Before;

    /** How things fall, in centimeters per second squared, and how the air moves, in centimeters per second */
    FVector Fall;
    FVector Wind;

    /** What particles can hit; null where nothing can be asked, as while they appear */
    const struct FParticleScene* Scene = nullptr;

    /** The values of the effect */
    TArrayView<const FEffectValue> Values;

    /** Where random numbers come from while particles appear */
    class FRandomStream* Random = nullptr;
};
