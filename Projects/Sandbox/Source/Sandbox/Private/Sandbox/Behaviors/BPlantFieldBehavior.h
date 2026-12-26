#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "ProceduralContent/Noise/Types/NoiseTypes.h"
#include "ProceduralContent/Points/Types/PointsTypes.h"
#include "World/Behaviors/BBehavior.h"

// Covers a square of the ground with plants at scene start, in woods and clearings: a landscape as large as a game's
class BPlantFieldBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnStart() override;
    //~ End BBehavior

private: // Variables
    /** The mesh of each plant */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** The material of each plant; none keeps those of the mesh */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material))
    FAssetId Material;

    /** The side of the square, with the entity in the middle */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Size = 40000.0f;

    /** How far apart the plants stand */
    MPROPERTY(EditAnywhere, ClampMin(10.0f), Units("cm"))
    float Spacing = 150.0f;

    /** How far the plants are turned and sized at random */
    MPROPERTY(EditAnywhere)
    FPointJitter Jitter;

    /** Where the woods and the clearings lie */
    MPROPERTY(EditAnywhere)
    FNoiseSettings Woods;

    /** How much of the ground has plants, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Cover = 1.0f;

    /** How far around the entity no plant stands */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Clearing = 0.0f;

    /** Another number grows other plants */
    MPROPERTY(EditAnywhere)
    int32 Seed = 1;
};
