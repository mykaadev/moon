#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "Commands/CommandsTypes.h"

// The commands of prefabs: prefab.create makes a prefab from an entity and the entities under
// it, which become its first instance, and the instances among them nest in it; prefab.place
// makes an instance of a prefab or of a scene; prefab.apply writes an instance's values into
// its prefab, which every other instance then follows where it did not change the value
// itself; prefab.revert takes an instance back to the prefab's values, all of them or one
// property; prefab.unpack makes an instance's entities plain entities, one level deep. An
// instance's root keeps its own place, so its Transform is never applied nor reverted.
// Creating and applying write files, which undo does not take back; the changes to the world
// can be undone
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
};
