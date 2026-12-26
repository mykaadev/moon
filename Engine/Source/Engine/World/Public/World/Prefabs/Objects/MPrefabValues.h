#pragma once

#include "Core/CoreMinimal.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Objects/MWorld.h"

// What a prefab gives its instances, to compare them with or to reset them to
class MPrefabValues final
{
public: // Functions
    /** Constructor */
    MPrefabValues(class SPrefabLibrarySubsystem& InPrefabs, const class MComponentRegistry& InTypes)
        : Prefabs(InPrefabs), Types(InTypes)
    {
    }

    /** The entity at Link as its prefab gives it, with references to the instance's entities; it stays while this does; invalid without one */
    [[nodiscard]] FEntity Find(const CPrefabLinkComponent& Link);

private: // Variables
    /** The prefabs */
    class SPrefabLibrarySubsystem& Prefabs;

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
