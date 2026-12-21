#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Terrain/Data/FTerrainGround.h"
#include "Terrain/TerrainTypes.h"
#include "World/MEntity.h"

// A place on a terrain that a sight line meets
struct FTerrainSpot final
{
    /** The terrain */
    MEntity Terrain;

    /** The place in the terrain's space, and the way the ground faces there */
    FVector Point;
    FVector Normal = FVector::Up();
};

// A stroke of the brush, from the press of the button to its release
struct FTerrainStroke final
{
    /** The terrain; invalid between strokes */
    MEntity Terrain;

    /** The sculpt it changes, and what it was before */
    FAssetId Sculpt;
    TSharedPtr<const FTerrainSculpt> Before;

    /** The ground as the stroke has it now */
    FTerrainGround Ground;

    /** Where the brush was in the last frame */
    FVector Last;

    /** Where the stroke began, whose plane Flatten keeps to */
    FTerrainSpot Start;

    /** Sets its noise apart from that of other strokes */
    uint64 Seed = 0;
};

// What the Terrain panel remembers
struct FTerrainPanelData final
{
    /** True while the left button sculpts in the viewport instead of selecting */
    bool bSculpting = false;

    /** The brush, as the panel sets it */
    FTerrainBrush Brush;

    /** Where the brush is now; unset away from any ground */
    TOptional<FTerrainSpot> Hover;

    /** The stroke going on */
    FTerrainStroke Stroke;

    /** How many strokes were made, so each has other bumps */
    uint64 Strokes = 0;

    /** True while the left button was down in the last frame */
    bool bWasHeld = false;
};
