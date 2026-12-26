#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of how each asset type's values are read and written; editor modules fill it in Register
class MAssetValuesRegistry final : public TKeyedRegistry<FAssetValuesDesc, &FAssetValuesDesc::Type>
{
};
