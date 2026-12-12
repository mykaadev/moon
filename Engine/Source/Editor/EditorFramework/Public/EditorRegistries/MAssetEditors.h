#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the editor parts of each asset type, which editor modules register for the types their runtime modules own. EditorFramework makes it; editor modules fill it in their Register
class MAssetEditors final : public TKeyedRegistry<FAssetEditorDesc, &FAssetEditorDesc::Type>
{
};
