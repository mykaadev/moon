#pragma once

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Misc/Library/FSystem.h"
#include "Reflection/Library/FPropertyText.h"

// A reflected type that holds an asset
struct FSavedAssetUser final
{
    MPROPERTY(EditAnywhere)
    FAssetId Texture;
};
