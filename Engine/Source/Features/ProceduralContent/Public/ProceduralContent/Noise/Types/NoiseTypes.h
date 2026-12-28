#pragma once

#include "Core/CoreMinimal.h"

// The kind of smooth random field that a noise draws
enum class ENoiseType : uint8
{
    Gradient,  // Smooth hills and hollows: ground, wetness, clouds
    Cellular,  // The distance to the nearest of scattered points: cells, pebbles, scales
    CellEdges, // The gap between the two nearest points: cracks, and walls between cells
};

// How a noise adds its octaves, each finer and fainter than the last
enum class ENoiseFractal : uint8
{
    Plain,  // The octaves summed: rolling ground
    Ridged, // Folded into sharp crests where the noise crosses zero: mountain ridges, or rivers upside down
    Billow, // Folded into soft lumps at zero: clouds, dunes and boulders
};

// What one field of noise draws: the kind, the size of its lumps, the finer octaves on top and how far it bends space
// first. Its values run from -1 to 1. Two fields of one seed with different salts share nothing
struct MSTRUCT(DisplayName("Noise")) FNoiseSettings final
{
    /** The kind of field */
    MPROPERTY(EditAnywhere)
    ENoiseType Type = ENoiseType::Gradient;

    /** How the octaves add up */
    MPROPERTY(EditAnywhere)
    ENoiseFractal Fractal = ENoiseFractal::Plain;

    /** The size of the largest lumps */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Scale = 10000.0f;

    /** How many layers of ever finer lumps it adds. More is rougher and slower */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(12))
    int32 Octaves = 4;

    /** How much finer each octave is than the last, usually 2 */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(1.0f), ClampMax(4.0f))
    float Lacunarity = 2.0f;

    /** How much fainter each octave is than the last, usually 0.5 */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f))
    float Gain = 0.5f;

    /** How far a second noise pushes each point before this one draws; 0 draws it straight */
    MPROPERTY(EditAnywhere, Advanced, Category("Warp"), ClampMin(0.0f), Units("cm"))
    float WarpStrength = 0.0f;

    /** The size of the lumps of the pushing noise */
    MPROPERTY(EditAnywhere, Advanced, Category("Warp"), ClampMin(1.0f), Units("cm"))
    float WarpScale = 20000.0f;

    /** Sets the field apart from the others of one seed: two fields with the same salt and settings are the same */
    MPROPERTY(EditAnywhere, Advanced)
    int32 Salt = 0;
};

// What cellular noise finds at a point: its two nearest scattered points
struct FCellularSample final
{
    /** The distance to the nearest point, in units of the cells */
    float Nearest = 0.0f;

    /** The distance to the second nearest point */
    float Second = 0.0f;

    /** A number for the nearest point's cell, the same at every point of the cell: a region's id */
    uint64 Cell = 0;

    /** Where the nearest point is, in the units of the noise; Z is 0 in 2D */
    FVector Point;
};
