#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the editor parts of each asset kind, which editor modules register for the kinds their runtime modules own. EditorFramework makes it; editor modules fill it in their Register
class MAssetEditors final : public TKeyedRegistry<FAssetEditorDesc, &FAssetEditorDesc::Kind>
{
};
