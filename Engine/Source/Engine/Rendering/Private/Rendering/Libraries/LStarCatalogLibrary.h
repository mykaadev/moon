#pragma once

#include "Core/CoreMinimal.h"

// The stars of the night sky: real bright ones, and dim ones made from a fixed seed
class LStarCatalogLibrary final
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
    LStarCatalogLibrary() = delete;

    /** Every star, the bright ones first; the same on every run */
    [[nodiscard]] static TArray<FStar> MakeStars();

    /** The axes of the galaxy in a sky whose pole star is up */
    [[nodiscard]] static FAxes GetGalaxy();
};
