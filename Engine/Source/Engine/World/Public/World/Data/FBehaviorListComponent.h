#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// The behaviors on an entity, which it owns, in the order they were added: they go when the
// entity goes. Tools never show it, and it is never saved; registered behaviors save on their own
struct FBehaviorListComponent final
{
    FBehaviorListComponent() = default;

    // Moves with its entity in the world's storage; never copies, since each behavior has one owner
    FBehaviorListComponent(FBehaviorListComponent&&) = default;
    FBehaviorListComponent& operator=(FBehaviorListComponent&&) = default;
    FBehaviorListComponent(const FBehaviorListComponent&) = delete;
    FBehaviorListComponent& operator=(const FBehaviorListComponent&) = delete;

    /** The entity's behaviors */
    TArray<TUniquePtr<MBehavior>> Behaviors{};
};
