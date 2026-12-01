#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// What waits for the answer to "Save changes before closing?"
enum class ESceneDialogsPending : uint8
{
    None,
    New,
    Open,
    Quit,
};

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

// What "Save changes before closing?" says about the work that would be lost
struct FUnsavedSummary final
{
    /** How many objects have changes, in which scene */
    FString Summary{};

    /** The scene and the first objects' names */
    FString List{};
};

// What a name typed in Save Scene as gives: whether it can be used, and the line under the field
struct FSceneNameCheck final
{
    bool bValid = false;
    FString Hint{};
    EUITone Tone = EUITone::Faint;
};
