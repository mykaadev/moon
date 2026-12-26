#pragma once

#include "Core/CoreMinimal.h"

// The name in an object file's [Object] table
struct FSceneDocumentObjectName final
{
    /** The entity's name */
    MPROPERTY()
    FString Name;
};
