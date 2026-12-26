#pragma once

#include "Core/CoreMinimal.h"

// One field of a JSON object: its key, and its value already written as JSON
struct FJsonField final
{
    /** The key, written as a JSON string */
    FString Key;

    /** The value, as JSON text: a string, a number, true, false, null, an array or an object */
    FString Value;
};
