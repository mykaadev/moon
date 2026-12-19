#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// The name in an object file's [Object] table
struct FSceneDocumentObjectName final
{
    /** The entity's name */
    MPROPERTY()
    FString Name;
};
