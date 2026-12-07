#include "Commands/Library/FPrefabCommands.h"

#include "Commands/Library/MPrefabCommandRunner.h"
#include "Prefabs/MPrefabLibrary.h"

/** The id of every command the prefabs register */
static constexpr FStringView CommandIds[] = {
    "prefab.create", "prefab.place", "prefab.apply", "prefab.revert", "prefab.unpack"};

void FPrefabCommands::Register(MCommands& Commands, const FPrefabCommandContext& Context)
{
    MPrefabCommandRunner::RegisterCommands(Commands, MakeShared<MPrefabCommandRunner>(&Commands, Context));
}

void FPrefabCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : CommandIds)
    {
        Commands.Unregister(Id);
    }
}

TResult<int32> FPrefabCommands::FollowPrefabs(MWorld& World, const MComponentRegistry& Types, MPrefabLibrary& Prefabs,
    const TFunction<TResult<int32>()>& ChangePrefabs)
{
    const MPrefabCommandRunner Runner(nullptr, {.Prefabs = &Prefabs, .Types = &Types});
    const TArray<MPrefabCommandRunner::FFollower> Followers = Runner.CaptureFollowers(World, FEntityId());
    const TResult<int32> Changed = ChangePrefabs();
    Prefabs.Forget();
    Runner.RestoreFollowers(World, Followers);
    return Changed;
}

TArray<FPrefabOverride> FPrefabCommands::ListOverrides(
    MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    return MPrefabCommandRunner(nullptr, {.Prefabs = &Prefabs, .Types = &Types}).ListOverrides(Root);
}
