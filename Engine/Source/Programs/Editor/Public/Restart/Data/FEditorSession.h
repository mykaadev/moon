#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportViews.h"
#include "World/FEntityRef.h"

// What the editor was showing, written before it restarts and read when it starts again with
// -RestoreSession: the open documents, the selection and the viewport's views
struct FEditorSession final
{
    /** The scene's asset; invalid for an untitled scene */
    MPROPERTY()
    FAssetId Scene{};

    /** The assets of the prefabs open in tabs */
    MPROPERTY()
    TArray<FAssetId> Prefabs{};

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
