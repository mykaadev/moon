#pragma once

#include "Core/CoreMinimal.h"

// Finds the ground and the solid faces of an MAirGrid from the 3D colliders of a world. It works tile by tile, and looks only at a few
// in each step
class LAirObstaclesLibrary final
{
public: // Functions
    LAirObstaclesLibrary() = delete;

    /** Looks at the tiles of Tiles that are new or whose colliders changed, and closes the faces of Grid that a collider is in. Eye is
     * where the camera is, and Origin how far the world's origin moved, in centimeters. True when a face opened or closed. Jobs may be
     * null */
    static bool Find(const class SPhysics3DSubsystem& Physics, const FVector& Eye, const FVector& Origin, struct FAirTiles& Tiles,
        class MAirGrid& Grid, class MJobSystem* Jobs);

    /** Keeps what Tiles know when their grid moves by X and Y tiles */
    static void MoveTiles(struct FAirTiles& Tiles, int32 X, int32 Y);

private: // Variables
    /** How many tiles are compared in each step, and how many are looked at while no more than MostWaiting wait. Only more than those
     * are shared among threads: for a few, the frame would wait longer for a busy thread than the work takes */
    static constexpr int32 ComparedPerStep = 4;
    static constexpr int32 LookedPerStep = 1;
    static constexpr int32 MostWaiting = 24;

private: // Types
    /** What all the steps of one look need */
    struct FLook;

    /** Some cells side by side: the first column, row and floor, and how many along each */
    struct FBlock;

private: // Functions
    /** Runs Work with each of Tiles, on several threads when they are many and Jobs is not null */
    static void RunEach(TArrayView<const int32> Tiles, class MJobSystem* Jobs, const TFunction<void(int32)>& Work);

    /** The number of the colliders that matter to the tile Tile */
    [[nodiscard]] static uint64 GetNumber(const FLook& Look, int32 Tile, const struct FAirTiles& Tiles);

    /** Finds the ground in the columns of the tile Tile */
    static void FindGround(const FLook& Look, int32 Tile, struct FAirTiles& Tiles);

    /** Gives Grid the ground of Found. A column without ground takes that of the nearest one with it, so that no cliff stands at the edge
     * of the ground, or Without when there is none */
    static void UseGround(const TArray<float>& Found, float Without, class MAirGrid& Grid);

    /** Opens the faces of Block when no collider is close, else looks at its eighths, and at last at each face. True when one changed */
    static bool FindFaces(const FLook& Look, const FBlock& Block);

    /** True when a collider keeps the air from going from the cell before Cell along Axis to it */
    [[nodiscard]] static bool IsSolid(const FLook& Look, int32 Axis, int32 Cell);

    /** Where the middle of Cell is, in the world */
    [[nodiscard]] static FVector GetMiddle(const FLook& Look, int32 Cell);
};
