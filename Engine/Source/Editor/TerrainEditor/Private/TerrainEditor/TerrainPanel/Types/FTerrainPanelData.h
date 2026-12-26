#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/TerrainTypes.h"
#include "TerrainEditor/TerrainPieces/Types/FTerrainSpot.h"
#include "World/Types/FEntity.h"

// The parts of the Terrain panel
enum class ETerrainSection : uint8
{
    Sculpt, // Brushes that shape the ground
    Paint,  // Brushes that paint its surfaces
    Pieces, // What is put on it, such as hills, roads and rivers, and their order
};

// A stroke of the brush, from the press of the button to its release
struct FTerrainStroke final
{
    /** The terrain; invalid between strokes */
    FEntity Terrain;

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
    /** The part that shows */
    ETerrainSection Section = ETerrainSection::Sculpt;

    /** The piece that the next click in the viewport places; empty while the button works the brush */
    FName Piece;

    /** What the button of a new terrain makes: how long it is on each side in meters, and its points along a side */
    float NewSize = 500.0f;
    int32 NewResolution = 513;

    /** The terrain that the button made, which the view turns to once its ground is there; invalid for none */
    FEntity New;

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
