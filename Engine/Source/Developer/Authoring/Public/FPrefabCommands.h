#pragma once

#include "MCommands.h"
#include "CoreMinimal.h"

// What the prefab commands need from the tool that runs them
struct FPrefabCommandContext final
{
    /** The project's prefabs */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The project's assets, where new prefabs go */
    const class MAssetRegistry* Assets = nullptr;

    /** The registered components */
    const class MComponentRegistry* Types = nullptr;

    /** False while the world must not change, such as while a game plays. Null: it always can */
    TFunction<bool()> CanEdit{};

    /** Runs after files changed, so the registry can scan the content folder again */
    TFunction<void()> OnChanged{};

    /** Told about the entity that a command placed */
    TFunction<void(MEntity)> Select{};

    /** Where prefab.place puts an instance when --location is left out */
    TFunction<FVector()> GetNewLocation{};
};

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
