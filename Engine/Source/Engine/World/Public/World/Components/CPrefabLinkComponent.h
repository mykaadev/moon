#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Marks an entity of a prefab instance: prefab, source place and instance root
struct MSTRUCT() CPrefabLinkComponent final
{
    /** The prefab asset, or a scene placed as an instance */
    FAssetId Prefab;

    /** Where in the prefab the entity comes from: empty for the root, else ids joined by _ */
    FString Path;

    /** The id of the instance's root */
    FEntityId Root;

    [[nodiscard]] bool operator==(const CPrefabLinkComponent& Other) const = default;
};
