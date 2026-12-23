#pragma once

#include "Components/Data/Components.h"
#include "CoreMinimal.h"
#include "World/MWorld.h"

// What a prefab gives its instances, to compare them with or to reset them to
class MPrefabValues final
{
public: // Functions
    /** Constructor */
    MPrefabValues(class MPrefabLibrary& InPrefabs, const class MComponentRegistry& InTypes)
        : Prefabs(InPrefabs), Types(InTypes)
    {
    }

    /** The entity at Link as its prefab gives it, with references to the instance's entities; it stays while this does; invalid without one */
    [[nodiscard]] MEntity Find(const FPrefabLinkComponent& Link);

private: // Variables
    /** The prefabs */
    class MPrefabLibrary& Prefabs;

    /** The registered components */
    const class MComponentRegistry& Types;

    /** The prefab of the instance that Ids are for */
    FAssetId Prefab;

    /** The id of that instance's root */
    FEntityId Root;

    /** The id in that instance of each entity of the prefab, by its id there */
    TMap<FEntityId, FEntityId> Ids;

    /** Copies of the prefab entities that refer to others of their prefab; null before the first */
    TUniquePtr<MWorld> Copies;
};
