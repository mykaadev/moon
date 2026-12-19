#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// A reflected type that holds an asset
struct FSavedAssetUser final
{
    MPROPERTY(EditAnywhere)
    FAssetId Texture;
};
