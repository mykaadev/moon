#pragma once

#include "CoreMinimal.h"
#include "Noise/NoiseTypes.h"

// Seeded noise on the CPU. The plain fields change about once per unit, and Sample draws a field as its settings say,
// at a point in centimeters. The same seed and point give the same value on every computer
class FNoise final
{
public: // Functions
    FNoise() = delete;

    /** The field that Settings describes at Point, from -1 to 1 */
    [[nodiscard]] static float Sample(const FNoiseSettings& Settings, uint64 Seed, FVector2 Point);

    /** The field that Settings describes at Point in space, from -1 to 1: for caves and other shapes with overhangs */
    [[nodiscard]] static float Sample(const FNoiseSettings& Settings, uint64 Seed, const FVector& Point);

    /** Gradient noise, from -1 to 1, 0 at each whole point */
    [[nodiscard]] static float Gradient(uint64 Seed, FVector2 Point);

    /** Gradient noise in space, from -1 to 1, 0 at each whole point */
    [[nodiscard]] static float Gradient(uint64 Seed, const FVector& Point);

    /** The two nearest of points scattered one in each unit square */
    [[nodiscard]] static FCellularSample Cellular(uint64 Seed, FVector2 Point);

    /** The two nearest of points scattered one in each unit cube */
    [[nodiscard]] static FCellularSample Cellular(uint64 Seed, const FVector& Point);

    /** Where Settings' warp moves Point to before the field is drawn; Point itself without a warp */
    [[nodiscard]] static FVector2 Warp(const FNoiseSettings& Settings, uint64 Seed, FVector2 Point);

    /** Where Settings' warp moves Point in space to */
    [[nodiscard]] static FVector Warp(const FNoiseSettings& Settings, uint64 Seed, const FVector& Point);

private: // Functions
    /** One octave of Type at Point, in units of its lumps, from -1 to 1 */
    [[nodiscard]] static float DrawOctave(ENoiseType Type, uint64 Seed, FVector2 Point);

    /** One octave of Type at Point in space, from -1 to 1 */
    [[nodiscard]] static float DrawOctave(ENoiseType Type, uint64 Seed, const FVector& Point);

    /** The octaves of Settings added up, PointType being FVector2 or FVector in units of the lumps */
    template <typename PointType>
    [[nodiscard]] static float AddOctaves(const FNoiseSettings& Settings, uint64 Seed, const PointType& Point);
};
