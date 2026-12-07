#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// What waits for the answer to "Save changes before closing?"
enum class ESceneDialogsPending : uint8
{
    None,
    New,
    Open,
    Quit,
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
    /** True when the name can be used */
    bool bValid = false;

    /** The line under the field */
    FString Hint{};

    /** The tone of the line under the field */
    EUITone Tone = EUITone::Faint;
};
