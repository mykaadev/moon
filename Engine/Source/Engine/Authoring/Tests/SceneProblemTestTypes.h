#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "World/FEntityRef.h"

// A place with a picture, inside the test component
struct FProblemTestPlace final
{
    MPROPERTY(EditAnywhere)
    float Distance = 1.0f;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Picture;

    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A component with references in every form that holds them
struct FProblemTestComponent final
{
    MPROPERTY(EditAnywhere)
    int32 Count = 0;

    MPROPERTY(EditAnywhere)
    TArray<float> Numbers;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Picture;

    MPROPERTY(EditAnywhere)
    FProblemTestPlace Home;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    TArray<FAssetId> Pictures;

    MPROPERTY(EditAnywhere)
    TArray<FProblemTestPlace> Places;
};
