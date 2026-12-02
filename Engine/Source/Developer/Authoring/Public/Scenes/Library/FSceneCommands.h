#pragma once

#include "CoreMinimal.h"

// The scene commands: scene.new, scene.open (Ctrl O), scene.saveAs and file.saveAll (Ctrl S).
// Opening or starting a scene with unsaved changes fails unless --discard is given
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands for Scene. CanEdit is false while the scene must not change, such as while a game plays; OnSceneAdded runs after scene.saveAs made a new scene asset. Either may be null */
    static void Register(MCommands& Commands, MSceneDocument& Scene, const TFunction<bool()>& CanEdit, const TFunction<void()>& OnSceneAdded = {});

    /** Removes them */
    static void Unregister(MCommands& Commands);
};
