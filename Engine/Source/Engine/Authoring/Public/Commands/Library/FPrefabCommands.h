#pragma once

#include "Commands/CommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands of prefabs: prefab.create makes a prefab from an entity and the entities under it, which become its
// first instance, and the instances among them nest in it; prefab.place makes an instance of a prefab or of a scene;
// prefab.apply writes an instance's values into its prefab, all of it or one property, which every other instance then
// follows where it did not change the value itself; prefab.revert takes an instance back to the prefab's values, all
// of them or one property; prefab.unpack makes an instance's entities plain entities, one level deep. An instance's
// root keeps its own place, so its Transform is never applied nor reverted. Creating and applying write files, which
// undo does not take back; the changes to the world can be undone
//
//     FPrefabCommands::Register(Commands, {.Prefabs = &Prefabs, .Assets = &Registry, .Types = &Types});
//     Commands.RunLine("prefab.create --entity=Rock --name=Rock", EChangeSource::Console);
class FPrefabCommands final
{
public: // Functions
    FPrefabCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FPrefabCommandContext& Context);

    /** Removes them */
    static void Unregister(MCommands& Commands);

    /** Runs ChangePrefabs, which writes prefab files, so that World's instances take the prefabs' new values and keep
     *  their own changes. Returns what ChangePrefabs returns */
    static TResult<int32> FollowPrefabs(class MWorld& World, const class MComponentRegistry& Types,
        class MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs);

    /** What the instance whose root is Root holds differently from its prefab, entity by entity; the root's place is
     *  its own and never listed */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        MEntity Root, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs);
};
