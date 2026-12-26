#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The prefab commands: create, place, apply, revert and unpack
class LPrefabCommandsLibrary final
{
public: // Functions
    LPrefabCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Runs ChangePrefabs so instances in Worlds follow the prefabs' new values */
    static TResult<int32> FollowPrefabs(TArrayView<class MWorld* const> Worlds, const class MComponentRegistry& Types,
        class SPrefabLibrarySubsystem& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs);

    /** What the instance at Root holds differently from its prefab */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        FEntity Root, const class MComponentRegistry& Types, class SPrefabLibrarySubsystem& Prefabs);
};
