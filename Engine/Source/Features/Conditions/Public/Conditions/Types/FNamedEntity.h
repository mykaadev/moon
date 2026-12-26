#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// An entity by the name of the part that it plays for a graph, such as Guard
struct FNamedEntity final
{
    /** The name that the graph uses */
    FString Name;

    /** The entity */
    FEntity Entity;
};
