#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"

// What happens to a particle that another emitter can wait for
enum class EParticleEvent : uint8
{
    Appears, // It appears
    Hits,    // It bounces off something, as with the module Collide
    Goes,    // Its life is over
    Lives,   // It lives, in every moment: for a trail behind it
};

// Something that happened to a particle
struct FParticleEvent final
{
    /** What */
    EParticleEvent What = EParticleEvent::Appears;

    /** Where it was, in the world, and how fast it goes after it, in centimeters per second */
    FVector Place;
    FVector Speed;

    /** The way that is up for it, of length 1: when it hits something, the way that this faces */
    FVector Up;

    /** The color that it has at first, as FColor::GetPacked gives it */
    uint32 Color = 0xFFFFFFFF;

    /** The number that it has for its life, counted from 1 */
    uint32 Id = 0;

    /** How long it has lived, in seconds, and the number from 0 to 1 that it keeps */
    float Seconds = 0.0f;
    float Random = 0.0f;
};
