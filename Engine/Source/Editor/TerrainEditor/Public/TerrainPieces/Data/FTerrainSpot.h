#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// A place on a terrain that a sight line meets
struct FTerrainSpot final
{
    /** The terrain */
    MEntity Terrain;

    /** The place in the terrain's space, and the way the ground faces there */
    FVector Point;
    FVector Normal = FVector::Up();

    /** True when it is the wall of a cave or an arch, which brushes do not reach */
    bool bOnWall = false;
};
