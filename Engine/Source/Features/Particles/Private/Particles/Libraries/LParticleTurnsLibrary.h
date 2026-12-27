#pragma once

#include "Particles/Types/FParticleRange.h"

// The ways in which particles are turned that do not face the camera. Each writes how the particles of a range face and how far they are
// turned around that
class LParticleTurnsLibrary final
{
public: // Functions
    LParticleTurnsLibrary() = delete;

    /** They lie on what is up for each, turned by their own turn, or along their way when they are stretched */
    static void LieDown(FParticleRange& Range);

    /** They turn over and over around an edge of their own, which stays level */
    static void Tumble(FParticleRange& Range);

    /** Their top points the way they go, and they stand as upright as they then can */
    static void PointAhead(FParticleRange& Range);

private: // Functions
    /** What is in front of the effect that Range is of, of length 1 */
    [[nodiscard]] static FVector GetForward(const FParticleRange& Range);

    /** Lets the particle at Index face Facing with its top at Top */
    static void Set(FParticleRange& Range, int32 Index, const FVector& Facing, const FVector& Top);
};
