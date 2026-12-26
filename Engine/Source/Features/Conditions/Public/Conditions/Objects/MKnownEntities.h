#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Whom a graph found by name in its world, so that it does not look through all entities each time
class MKnownEntities final
{
public: // Functions
    /** An entity of World named Name; not valid when there is none */
    [[nodiscard]] FEntity Find(MWorld& World, FStringView Name);

private: // Types
    /** What a name led to */
    struct FKnown final
    {
        /** The name */
        FString Name;

        /** The entity; not valid when there was none */
        FEntity Entity;

        /** What GetNameChanges of the world gave when there was none */
        uint32 Changes = 0;

        /** True when there was none */
        bool bNone = false;
    };

private: // Variables
    /** Each name that was asked for */
    TArray<FKnown> Known;
};
