#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportViews.h"
#include "World/Types/FEntityRef.h"

// What the editor was showing, written before a restart and read back with -RestoreSession
struct FEditorSession final
{
    /** The scene's asset; invalid for an untitled scene */
    MPROPERTY()
    FAssetId Scene;

    /** The assets of the prefabs open in tabs */
    MPROPERTY()
    TArray<FAssetId> Prefabs;

    /** The other assets open in tabs */
    MPROPERTY()
    TArray<FAssetId> Assets;

    /** The index of the active tab: 0 for the scene, then the prefabs in order */
    MPROPERTY()
    int32 ActiveDocument = 0;

    /** The selected entities of the active tab, the primary last */
    MPROPERTY()
    TArray<FEntityRef> Selection;

    /** The viewport's panes and their cameras */
    MPROPERTY()
    FViewportViews Views;
};
