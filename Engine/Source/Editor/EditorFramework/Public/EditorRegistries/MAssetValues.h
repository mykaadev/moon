#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of how each asset type's values are read and written; editor modules fill it in Register
class MAssetValues final : public TKeyedRegistry<FAssetValuesDesc, &FAssetValuesDesc::Type>
{
};
