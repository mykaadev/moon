#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of editor parts for each asset type; editor modules fill it in Register
class MAssetEditors final : public TKeyedRegistry<FAssetEditorDesc, &FAssetEditorDesc::Type>
{
};
