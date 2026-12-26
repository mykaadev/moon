#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of editor parts for each asset type; editor modules fill it in Register
class MAssetEditorRegistry final : public TKeyedRegistry<FAssetEditorDesc, &FAssetEditorDesc::Type>
{
};
