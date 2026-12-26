#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Fills a field with turned copies of one very detailed rock made at scene start, as a load for clusters with levels
class BRockFieldBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnStart() override;
    //~ End BBehavior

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

    /** How many times as large as the rock each copy is, on average */
    MPROPERTY(EditAnywhere, ClampMin(0.01f), ClampMax(1000.0f))
    float Scale = 1.0f;
};
