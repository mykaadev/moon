#include "Commands/Library/FPrefabCommands.h"

#include "Commands/Library/FPrefabOverrides.h"
#include "Commands/MPrefabCommandRunner.h"

void FPrefabCommands::Register(MCommands& Commands, const FAuthoringCommandContext& Context)
{
    MPrefabCommandRunner::RegisterCommands(Commands, MakeShared<MPrefabCommandRunner>(Commands, Context));
}

TResult<int32> FPrefabCommands::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs)
{
    int32 Followers = 0;
    return FPrefabOverrides::FollowPrefabs(Worlds, Types, Prefabs, FEntityId(), ChangePrefabs, Followers);
}

TArray<FPrefabOverride> FPrefabCommands::ListOverrides(
    MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    return FPrefabOverrides::ListOverrides(Root, Types, Prefabs);
}
