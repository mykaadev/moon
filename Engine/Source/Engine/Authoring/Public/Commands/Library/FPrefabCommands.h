#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The prefab commands: create, place, apply, revert and unpack
class FPrefabCommands final
{
public: // Functions
    FPrefabCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** Runs ChangePrefabs so instances in Worlds follow the prefabs' new values */
    static TResult<int32> FollowPrefabs(TArrayView<class MWorld* const> Worlds, const class MComponentRegistry& Types,
        class MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs);

    /** What the instance at Root holds differently from its prefab */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        MEntity Root, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs);
};
