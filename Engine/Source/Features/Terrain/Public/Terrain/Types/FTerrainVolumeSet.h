#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"

// One volume of a terrain, ready for workers
struct FTerrainVolumePlace final
{
    /** What it is */
    CTerrainVolumeComponent Values;

    /** Where it is */
    FTerrainAreaSource Source;

    /** The box in which it can change the ground, with some room around it */
    FVector Min;
    FVector Max;

    /** A hash of all of that */
    uint64 Key = 0;
};

// The caves, tunnels and arches of a terrain, in the order they work. It is only read, so workers can share it
struct FTerrainVolumeSet final
{
    /** The volumes */
    TArray<FTerrainVolumePlace> Places;

    /** The numbers of the surfaces their walls show, in order; the material of each follows that of the ground */
    TArray<int32> Surfaces;

    /** How many times finer the ground is made around them than its samples lie, along each side */
    int32 Finer = 1;

    /** How far apart the points are that they are made from, in centimeters */
    float Cell = 100.0f;

    /** A hash of all of that */
    uint64 Key = 0;
};
