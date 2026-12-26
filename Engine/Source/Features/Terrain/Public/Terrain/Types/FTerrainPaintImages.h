#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainSculpt.h"

// What the images of a terrain's paint are drawn from
struct FTerrainPaintSource final
{
    /** What sets its terrain apart from others */
    uint64 Owner = 0;

    /** The painted sculpt, null for none, and a hash of its paint */
    const FTerrainSculpt* Sculpt = nullptr;
    uint64 Key = 0;

    /** The samples of the terrain, and how many surfaces it has */
    int32 Columns = 0;
    int32 Rows = 0;
    int32 Surfaces = 0;
};

// The images that show the paint of terrains whose paint is the same, such as one terrain while you edit and play it
struct FTerrainPaintImages final
{
    /** What sets its terrain apart from others */
    uint64 Owner = 0;

    /** A hash of the paint they show */
    uint64 Key = 0;

    /** The images made in code, one for each four surfaces */
    TArray<FAssetId> Images;

    /** The size of the paint, and its tiles as they were last drawn into the images */
    int32 Columns = 0;
    int32 Rows = 0;
    TArray<TSharedPtr<const FTerrainPaintTile>> Tiles;

    /** False while nothing is painted, and each image is one pixel */
    bool bFull = false;

    /** How many terrains show them */
    int32 Users = 0;
};
