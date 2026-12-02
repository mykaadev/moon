#pragma once

#include "CoreMinimal.h"

// What the editor was showing, written before it restarts and read when it starts again with
// -RestoreSession: the open documents, the selection and the viewport's views
struct FEditorSession final
{
    /** The scene, such as "Scenes/Moon"; empty for an untitled scene */
    MPROPERTY()
    FString Scene{};

    /** The prefabs open in tabs, such as "Prefabs/Ship", separated by ";" */
    MPROPERTY()
    FString Prefabs{};

    /** The index of the active tab: 0 for the scene, then the prefabs in order */
    MPROPERTY()
    int32 ActiveDocument = 0;

    /** The ids of the selected entities of the active tab, separated by ";", the primary last */
    MPROPERTY()
    FString Selection{};

    /** The viewport's panes and their cameras, as the viewport writes them */
    MPROPERTY()
    FString Views{};
};
