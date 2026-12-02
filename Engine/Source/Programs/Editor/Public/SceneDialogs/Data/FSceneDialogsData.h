#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"
#include "SceneDialogs/SceneDialogsTypes.h"

// The scene dialogs' state: the one source of truth for the tool, which only its library reads
// and writes. The editor keeps it, as every tool may ask for a dialog
struct FSceneDialogsData final
{
    /** What waits, and the scene that Open waits to open */
    ESceneDialogsPending Pending = ESceneDialogsPending::None;
    FString PendingReference{};

    /** The dialog to open in the next frame, or empty */
    FString OpenNext{};

    /** The name typed in Save Scene as */
    FString Name{};

    /** The scene chosen in Open Scene */
    FString Chosen{};
};

