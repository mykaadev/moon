#pragma once

#include "Core/CoreMinimal.h"

// What solid things change of a wind around an eye, at one moment. Its cells stay where they are in the world, and lie in floors
// over the ground, so they follow hills. Nobody changes a grid that is made, so the renderer and the workers share it
struct FWindGrid final
{
public: // Types
    /** How much faster the air moves in a cell than the open wind, as shares of Most from -32767 to 32767 */
    struct FChange
    {
        /** Along each axis of the world */
        int16 X = 0;
        int16 Y = 0;
        int16 Z = 0;

        /** Keeps each cell at 8 bytes, as the shaders read them */
        int16 Unused = 0;
    };

public: // Variables
    /** How many cells there are along each side, how many floors at the most, and how large a cell is, in centimeters */
    static constexpr int32 Across = 64;
    static constexpr int32 Floors = 16;
    static constexpr float CellSize = 100.0f;

    /** How many columns there are, and how many cells at the most */
    static constexpr int32 Columns = Across * Across;
    static constexpr int32 Cells = Columns * Floors;

    /** Over how many cells the changes fade at the sides and at the top, so nothing jumps where the grid ends */
    static constexpr float Fade = 4.0f;

    /** The first cell along X and Y, counted from the world's first origin */
    int32 First[2] = {};

    /** The most that a cell changes of the wind along an axis, in centimeters per second */
    float Most = 0.0f;

    /** How many floors it has: only as many as what is solid reaches, and some more */
    int32 UsedFloors = Floors;

    /** How high the ground is in each column, in centimeters above the world's first origin, row by row */
    TArray<float> Ground;

    /** The cells, floor by floor from the ground up, and row by row */
    TArray<FChange> Changes;
};
