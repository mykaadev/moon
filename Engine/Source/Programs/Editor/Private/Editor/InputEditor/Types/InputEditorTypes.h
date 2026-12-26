#pragma once

#include "Core/CoreMinimal.h"

// A list of the input editor
enum class EInputList : uint8
{
    Contexts, // The contexts of the file
    Actions,  // The actions of the chosen context
    Keys,     // The inputs of the chosen action
};

// One row of a list of the input editor
struct FInputRowView final
{
    /** The name, such as "Jump" or "Left Stick"; empty for a key that is not pressed yet */
    FString Name;

    /** What else there is to say, such as the action's value while it fires */
    FString Detail;

    /** True for the row that is chosen */
    bool bSelected = false;

    /** True while its input is down, or the action fires */
    bool bLit = false;

    /** True for a key that waits for its input to be pressed */
    bool bWaiting = false;

    /** The way the key drives its action, as a place in the directions, or IndexNone when it has none */
    int32 Direction = IndexNone;
};

// What an item of the input editor's menus does
enum class EInputEditorAction : uint8
{
    Rename, // Names the chosen context or action
    Delete, // Deletes the chosen context, action or key
    Bind,   // Gives the key the input that the item names
};
