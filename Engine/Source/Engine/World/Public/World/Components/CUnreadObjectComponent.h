#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What an entity's object file says that the scene cannot use because its prefab is unreadable
struct CUnreadObjectComponent final
{
    /** For an instance's root, the text of its object file; else empty */
    FString Object;

    /** True when the instance's prefab could not be read, so the instance is only its root */
    bool bPrefabMissing = false;

    /** The id of the parent that the file names and the scene does not have; invalid when it has it */
    FEntityId Parent;

    [[nodiscard]] bool operator==(const CUnreadObjectComponent& Other) const = default;
};
