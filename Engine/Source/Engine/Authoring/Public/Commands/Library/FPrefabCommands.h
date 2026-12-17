#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// The commands of prefabs: prefab.create makes a prefab from an entity and the entities under it, which become its
// first instance, and the instances among them nest in it; prefab.place makes an instance of a prefab or of a scene;
// prefab.apply writes an instance's values into its prefab, all of it or one property, which every other instance then
// follows where it did not change the value itself; prefab.revert takes an instance back to the prefab's values, all
// of them or one property; prefab.unpack makes an instance's entities plain entities, one level deep. An instance's
// root keeps its own place, so its Transform is never applied nor reverted. Undoing an apply also takes back the
// prefab's files and the values of every instance that followed; the files of a prefab that was created stay
//
// Of the context it reads Prefabs, Assets, Types, GetDocuments, CanEdit, OnFilesChanged, Select and GetNewLocation;
// the first three must be set
//
//     FAuthoringCommandContext Context;
//     Context.Prefabs = &Prefabs;
//     Context.Assets = &Registry;
//     Context.Types = &Types;
//     FPrefabCommands::Register(Commands, Context);
//     Commands.RunLine("prefab.create --entity=Rock --name=Rock", EChangeSource::Console);
class FPrefabCommands final
{
public: // Functions
    FPrefabCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** Runs ChangePrefabs, which writes prefab files or finds them changed, so that the instances in Worlds take the
     *  prefabs' new values and keep their own changes. Returns what ChangePrefabs returns */
    static TResult<int32> FollowPrefabs(TArrayView<class MWorld* const> Worlds, const class MComponentRegistry& Types,
        class MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs);

    /** What the instance whose root is Root holds differently from its prefab, entity by entity; the root's place is
     *  its own and never listed */
    [[nodiscard]] static TArray<FPrefabOverride> ListOverrides(
        MEntity Root, const class MComponentRegistry& Types, class MPrefabLibrary& Prefabs);
};
