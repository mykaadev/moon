#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// A place on a terrain that a sight line meets
struct FTerrainSpot final
{
    /** The terrain */
    FEntity Terrain;

    /** The place in the terrain's space, and the way the ground faces there */
    FVector Point;
    FVector Normal = FVector::Up();

    /** True when it is the wall of a cave or an arch, which brushes do not reach */
    bool bOnWall = false;
};
