#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// What waits for the answer to "Save changes before closing?"
enum class ESceneDialogsPending : uint8
{
    None,
    New,
    Open,
    Quit,
    CloseTab,
};

// A scene of the project, as Open Scene and the Outliner's scene list show it
struct FSceneChoice final
{
    /** The scene's asset */
    FAssetId Id;

    /** The scene's name, such as "Arena" */
    FString Name;

    /** The scene's path, such as "Content/Scenes/Arena" */
    FString Path;

    /** True for the open scene */
    bool bOpen = false;
};

// What "Save changes before closing?" says about the work that would be lost
struct FUnsavedSummary final
{
    /** How many objects have changes, in which scene */
    FString Summary;

    /** The scene and the first objects' names */
    FString List;
};

// What a name typed in Save Scene As gives: whether it can be used, and the line under the field
struct FSceneNameCheck final
{
    /** True when the name can be used */
    bool bValid = false;

    /** The line under the field */
    FString Hint;

    /** The tone of the line under the field */
    EUITone Tone = EUITone::Faint;
};
