#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// The lasting id of an authored entity. Set it through FEntity::SetId
struct CEntityIdComponent final
{
    /** The id */
    FEntityId Id;
};
