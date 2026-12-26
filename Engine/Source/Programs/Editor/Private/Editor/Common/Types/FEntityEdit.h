#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// One property that an edit of an entity changed
struct FEntityChange final
{
public: // Functions
    /** True when both change the property in the same way */
    [[nodiscard]] bool operator==(const FEntityChange& Other) const = default;

public: // Variables
    /** The component and the property, such as "Sprite.Size" */
    FString Path;

    /** True when it went back to its default */
    bool bReset = false;

    /** True when the value it went back to is the prefab's */
    bool bFromPrefab = false;
};

// A change of an entity's values in a panel: one transaction, open while a field is held; in play, the changes of one frame
struct FEntityEdit final
{
    /** The entity */
    FEntity Entity;

    /** How commands named the entity when the edit began */
    FString Reference;

    /** The other selected entities, which take the same changes */
    TArray<FEntity> Others;

    /** The properties that changed, each way once */
    TArray<FEntityChange> Changes;

    /** True for a change of the playing world, which has no transaction and ends with its frame */
    bool bPlaying = false;
};
