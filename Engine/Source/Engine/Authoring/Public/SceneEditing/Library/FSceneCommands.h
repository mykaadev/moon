#pragma once

#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"

// The document commands: scene.new, scene.open (Ctrl O), scene.saveAs, prefab.edit and
// file.saveAll (Ctrl S). Leaving a document with unsaved changes fails unless --discard is given
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands, working on what Context gives */
    static void Register(MCommands& Commands, const FSceneCommandContext& Context);

    /** Removes them */
    static void Unregister(MCommands& Commands);
};
