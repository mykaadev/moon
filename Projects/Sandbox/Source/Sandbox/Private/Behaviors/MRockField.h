#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Fills a field with turned copies of one very detailed rock made at scene start, as a load for clusters with levels
class MRockField final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    //~ End MBehavior

private: // Variables
    /** How many squares each of the rock's six sides has along its edge: 289 makes a million triangles */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(1000))
    int32 Side = 289;

    /** How many copies to place */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Count = 4000;

    /** The side of the square the copies fill */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Size = 100000.0f;
};
