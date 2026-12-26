#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A reflected type that holds an asset
struct FSavedAssetUser final
{
    MPROPERTY(EditAnywhere)
    FAssetId Texture;
};
