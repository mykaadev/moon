#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// What the sight line under the mouse meets first
struct FToolViewHit final
{
    /** What it meets; invalid for the plane at height 0, which stands in for ground where there is none */
    MEntity Entity;

    /** Where it meets it, in the world */
    FVector Location;
};
