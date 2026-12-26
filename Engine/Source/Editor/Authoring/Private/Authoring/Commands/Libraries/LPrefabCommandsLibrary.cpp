#include "Authoring/Commands/Libraries/LPrefabCommandsLibrary.h"

#include "Authoring/Commands/Libraries/LPrefabOverridesLibrary.h"
#include "Authoring/Commands/Objects/MPrefabCommandRunner.h"

void LPrefabCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    MPrefabCommandRunner::RegisterCommands(Commands, MakeShared<MPrefabCommandRunner>(Commands, Context));
}

TResult<int32> LPrefabCommandsLibrary::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    SPrefabLibrarySubsystem& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs)
{
    int32 Followers = 0;
    return LPrefabOverridesLibrary::FollowPrefabs(Worlds, Types, Prefabs, FEntityId(), ChangePrefabs, Followers);
}

TArray<FPrefabOverride> LPrefabCommandsLibrary::ListOverrides(
    FEntity Root, const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs)
{
    return LPrefabOverridesLibrary::ListOverrides(Root, Types, Prefabs);
}
