#pragma once

#include "Core/CoreMinimal.h"

// What happened to a file
enum class EFileChange : uint8
{
    Added,    // It appeared, made or moved in
    Modified, // Its contents changed, or a new file took its place
    Removed,  // It was deleted or moved away
};

// One change to one file, as a file watcher reports it
struct FFileChange final
{
    /** The file's full path */
    FString Path;

    /** What happened to it */
    EFileChange Change = EFileChange::Modified;
};
