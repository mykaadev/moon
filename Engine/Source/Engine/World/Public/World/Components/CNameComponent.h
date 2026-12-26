#pragma once

#include "Core/CoreMinimal.h"

// The name of an entity, for people and for MWorld::FindEntity. Every entity has one
struct CNameComponent final
{
    /** The name */
    MPROPERTY(EditAnywhere)
    FString Name;
};
