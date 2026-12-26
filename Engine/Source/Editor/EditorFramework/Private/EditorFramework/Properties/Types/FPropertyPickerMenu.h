#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// The picker menu that is open, and only one is at a time: what it lists, made once as it opened, and what its search shows
struct FPropertyPickerMenu final
{
    /** The id of the menu */
    FString Id;

    /** What it lists */
    FPropertyPickerView Picker;

    /** The words that Shown was found for */
    FString Search;

    /** The places in the picker of the entries with all of these words */
    TArray<int32> Shown;
};
