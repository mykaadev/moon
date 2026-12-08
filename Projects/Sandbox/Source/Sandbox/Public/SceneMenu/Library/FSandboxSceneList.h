#pragma once

#include "CoreMinimal.h"
#include "SceneMenu/SceneMenuTypes.h"

// The test bench's scenes: each scene sits in its own folder inside the folder of the feature it
// shows, as Shadows/CutoutShadow/CutoutShadow.scene, and is found by that path
//
//     const TArray<FSandboxScene> Scenes = FSandboxSceneList::Find(Application.GetAssetRegistry());
//     const int32 Index = FSandboxSceneList::FindByPath(Scenes, "Shadows/CutoutShadow");
class FSandboxSceneList final
{
public: // Functions
    FSandboxSceneList() = delete;

    /** Every scene asset of Assets, sorted by feature, then by name */
    [[nodiscard]] static TArray<FSandboxScene> Find(const class MAssetRegistry& Assets);

    /** The index in Scenes of the scene at Path, written Feature/Name or Name alone, in any case; IndexNone when none matches */
    [[nodiscard]] static int32 FindByPath(TArrayView<const FSandboxScene> Scenes, FStringView Path);

    /** The scene's path, written Feature/Name */
    [[nodiscard]] static FString GetPath(const FSandboxScene& Scene);
};
