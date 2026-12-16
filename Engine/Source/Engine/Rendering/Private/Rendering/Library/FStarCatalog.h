#pragma once

#include "CoreMinimal.h"

// The stars of the night sky: the bright ones that make the constellations, in their real places, and thousands of
// dim ones made from a fixed seed, as many of each brightness as the real sky has
//
//     const TArray<FStarCatalog::FStar> Stars = FStarCatalog::MakeStars();
class FStarCatalog final
{
public: // Types
    // One star, as the stars' shader reads it
    struct FStar final
    {
        /** Where it is, in the axes of the galaxy, and its magnitude: less is brighter */
        FVector Direction;
        float Magnitude = 0.0f;

        /** Its color, as bright as white */
        FVector Color;
        float Unused = 0.0f;
    };

    // Three directions at right angles, each of length 1
    struct FAxes final
    {
        /** The directions */
        FVector X;
        FVector Y;
        FVector Z;
    };

public: // Functions
    FStarCatalog() = delete;

    /** Every star, the bright ones first; the same on every run */
    [[nodiscard]] static TArray<FStar> MakeStars();

    /** The axes of the galaxy in a sky whose pole star is up: X toward its middle, Z toward its north pole */
    [[nodiscard]] static FAxes GetGalaxy();
};
