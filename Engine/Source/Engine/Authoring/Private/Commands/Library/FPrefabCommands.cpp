#include "Commands/Library/FPrefabCommands.h"

#include "Commands/Library/FPrefabInstances.h"
#include "Commands/MPrefabCommandRunner.h"

void FPrefabCommands::Register(MCommands& Commands, const FPrefabCommandContext& Context)
{
    MPrefabCommandRunner::RegisterCommands(Commands, MakeShared<MPrefabCommandRunner>(Commands, Context));
}

TResult<int32> FPrefabCommands::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs)
{
    int32 Followers = 0;
    return FPrefabInstances::FollowPrefabs(Worlds, Types, Prefabs, FEntityId(), ChangePrefabs, Followers);
}

TArray<FPrefabOverride> FPrefabCommands::ListOverrides(
    MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    return FPrefabInstances::ListOverrides(Root, Types, Prefabs);
}
