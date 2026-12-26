#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Types/FEntityRef.h"

// One link of CRegistryTestLinksComponent's list
struct FRegistryTestLink final
{
    /** The entity it points at */
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A component with entity references inside a list of structs
struct CRegistryTestLinksComponent final
{
    /** The links */
    MPROPERTY(EditAnywhere)
    TArray<FRegistryTestLink> Links;
};

