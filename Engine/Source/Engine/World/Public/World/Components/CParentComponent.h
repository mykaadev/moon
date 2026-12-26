#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Places an entity under another so it moves with its parent
struct CParentComponent final
{
    /** The parent */
    FEntity Parent;
};
