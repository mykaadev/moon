#pragma once

#include "Core/CoreMinimal.h"

// Marks an entity of a piece's prefab as a socket: it stands where the socket is and faces out of the piece along its
// forward. A piece made of the prefab, with no sockets of its own, takes them from these entities
struct MSTRUCT(DisplayName("Assembly Socket")) CAssemblySocketComponent final
{
    /** What the socket is, for others to name as their target, such as "street" or "door" */
    MPROPERTY(EditAnywhere)
    FString Name;

    /** The name of the sockets that may join this one */
    MPROPERTY(EditAnywhere)
    FString Target;

    /** The pool that the joining piece comes from; empty for a socket that only receives */
    MPROPERTY(EditAnywhere)
    FString Pool;
};
