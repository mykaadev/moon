#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntityRef.h"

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
struct CProblemTestComponent final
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
