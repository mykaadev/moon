#pragma once

#include "Core/CoreMinimal.h"

// Where a particle hits something
struct FParticleHit final
{
    /** Where the surface is that it hits, and the way that this faces, of length 1 */
    FVector Point;
    FVector Normal;

    /** How much of its way it goes before, from 0 to 1 */
    float Share = 1.0f;
};

// How far the way of a particle was looked at for something to hit
struct FParticleWay final
{
    /** Where it was then, in the world. The next look starts there, so that nothing in between is ever missed */
    FVector Place;

    /** Until when nothing is in its way, in seconds of its life */
    float Until = 0.0f;

    /** True while it lies still */
    bool bRests = false;
};

// What particles can hit: what is solid in their scene. Several threads can ask it at once
struct FParticleScene final
{
public: // Functions
    /** What is solid in World */
    [[nodiscard]] static FParticleScene Of(const class MWorld& World);

    /** True when the way From to To meets something, with the first of it in OutHit. What From is inside does not count */
    [[nodiscard]] bool Cast(const FVector& From, const FVector& To, FParticleHit& OutHit) const;

    /** True when nothing is close to the box from Min to Max. Quick, so ask this first for many particles together */
    [[nodiscard]] bool IsClear(const FVector& Min, const FVector& Max) const;

public: // Variables
    /** How high a floor without end is, for a window that shows an effect without a scene; none otherwise */
    TOptional<float> Floor;

private:
    /** What is solid in the scene; null without a scene */
    const class MWorldSolids* Solids = nullptr;
};
