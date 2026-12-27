#pragma once

#include "Core/CoreMinimal.h"
#include "Particles/Types/FParticleMoment.h"

// Some of the particles of an emitter, which a module works on. Each array holds one number of every particle, from 0 to Count - 1.
// Loops over them that do the same for each are fast, as the processor then takes several at once
struct FParticleRange final
{
    /** The step they are in */
    const FParticleMoment& Moment;

    /** How many there are */
    int32 Count = 0;

    /** How much of its life each has had, from 0 to 1, and how long the life is, in seconds */
    float* Age = nullptr;
    float* Life = nullptr;

    /** Where each is, in the world, in centimeters. While it appears, how far from the middle of the effect, as the effect sees it */
    float* X = nullptr;
    float* Y = nullptr;
    float* Z = nullptr;

    /** How fast each moves, in the world, in centimeters per second. While it appears, as the effect sees it */
    float* SpeedX = nullptr;
    float* SpeedY = nullptr;
    float* SpeedZ = nullptr;

    /** How tall each is at first, in centimeters */
    float* Size = nullptr;

    /** How far each is turned, and how fast it turns, in whole turns */
    float* Turn = nullptr;
    float* Spin = nullptr;

    /** A number from 0 to 1 that each keeps for its life */
    float* Random = nullptr;

    /** The color that each has at first, as FColor::GetPacked gives it */
    uint32* StartColor = nullptr;

    /** The way that is up for each, of length 1: at first that of the effect, and after it hit something the way that this faces */
    FVector* Up = nullptr;

    /** How far the way of each was looked at, for modules that let it hit something */
    struct FParticleWay* Way = nullptr;

    /** While they move: how much of its speed each uses, usually 1 */
    float* Pace = nullptr;

    /** While they are shown: how tall each is now, in centimeters, and its color now, from 0 to 1 */
    float* ShownSize = nullptr;
    float* Red = nullptr;
    float* Green = nullptr;
    float* Blue = nullptr;
    float* Alpha = nullptr;

    /** While they are shown: the picture of its sheet, and how much longer than its size it is along its way */
    float* Picture = nullptr;
    float* Stretch = nullptr;

    /** While they are shown: how far each is turned now, in whole turns. When the look sets FRenderParticles::bFaces, also the way each
     * faces, of length 1, which is its Up until a module or the look changes it */
    float* ShownTurn = nullptr;
    FVector* Facing = nullptr;
};
