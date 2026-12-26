#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SceneDialogs/Types/SceneDialogsTypes.h"
#include "UI/Types/FUIStyle.h"

// The scene dialogs' state, read and written only by their library
struct FSceneDialogsData final
{
    /** What waits for the answer */
    ESceneDialogsPending Pending = ESceneDialogsPending::None;

    /** The scene that Open waits to open */
    FString PendingReference;

    /** The document that CloseTab waits to close */
    int32 PendingTab = -1;

    /** The dialog to open in the next frame, or empty */
    FString OpenNext;

    /** What both this editor and another program changed, which the "Changed on disk" dialog shows */
    FUnsavedSummary Conflicts;

    /** The name typed in Save Scene As */
    FString Name;

    /** True when Save All asked for the name, so the other documents are saved too */
    bool bSaveAll = false;

    /** The scene chosen in Open Scene */
    FAssetId Chosen;
};
