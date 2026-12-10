#pragma once

#include "CoreMinimal.h"
#include "SceneDialogs/SceneDialogsTypes.h"
#include "UI/Data/FUIStyle.h"

// The scene dialogs' state, kept by the editor as every tool may ask for a dialog
struct FSceneDialogsData final
{
    /** What waits for the answer */
    ESceneDialogsPending Pending = ESceneDialogsPending::None;

    /** The scene that Open waits to open */
    FString PendingReference{};

    /** The dialog to open in the next frame, or empty */
    FString OpenNext{};

    /** The name typed in Save Scene as */
    FString Name{};

    /** The scene chosen in Open Scene */
    FAssetId Chosen{};
};
