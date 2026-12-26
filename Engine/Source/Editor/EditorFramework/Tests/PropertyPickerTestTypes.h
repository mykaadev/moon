#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntityRef.h"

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
