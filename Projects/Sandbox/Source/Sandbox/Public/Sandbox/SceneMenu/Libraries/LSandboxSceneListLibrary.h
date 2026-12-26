#pragma once

#include "Core/CoreMinimal.h"
#include "Sandbox/SceneMenu/Types/SceneMenuTypes.h"

// The test bench's scenes, each in its own folder inside its feature's folder
class LSandboxSceneListLibrary final
{
public: // Functions
    LSandboxSceneListLibrary() = delete;

    /** Every scene asset of Assets, sorted by feature, then by name */
    [[nodiscard]] static TArray<FSandboxScene> Find(const class MAssetRegistry& Assets);

    /** The index in Scenes of the scene at Path, written Feature/Name; IndexNone when none */
    [[nodiscard]] static int32 FindByPath(TArrayView<const FSandboxScene> Scenes, FStringView Path);

    /** The scene's path, written Feature/Name */
    [[nodiscard]] static FString GetPath(const FSandboxScene& Scene);
};
