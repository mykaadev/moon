#pragma once

#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportViews.h"
#include "World/FEntityRef.h"

// What the editor was showing, written before it restarts and read when it starts again with
// -RestoreSession: the open documents, the selection and the viewport's views
struct FEditorSession final
{
    /** The scene, such as "Scenes/Moon"; empty for an untitled scene */
    MPROPERTY()
    FString Scene{};

    /** The prefabs open in tabs, such as "Prefabs/Ship" */
    MPROPERTY()
    TArray<FString> Prefabs{};

    /** The index of the active tab: 0 for the scene, then the prefabs in order */
    MPROPERTY()
    int32 ActiveDocument = 0;

    /** The selected entities of the active tab, the primary last */
    MPROPERTY()
    TArray<FEntityRef> Selection{};

    /** The viewport's panes and their cameras */
    MPROPERTY()
    FViewportViews Views{};
};
