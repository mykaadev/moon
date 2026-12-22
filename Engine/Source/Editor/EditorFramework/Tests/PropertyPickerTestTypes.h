#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "World/FEntityRef.h"

// A reflected type with fields that pick from the whole project
struct FPickerTestSettings final
{
    /** A mesh of the project */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** An entity of the world */
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};
