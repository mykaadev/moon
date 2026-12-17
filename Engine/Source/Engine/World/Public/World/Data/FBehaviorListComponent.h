#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// The behaviors an entity owns, in the order added; never shown in tools or saved
struct FBehaviorListComponent final
{
    FBehaviorListComponent() = default;

    // Moves with its entity in the world's storage; never copies, since each behavior has one owner
    FBehaviorListComponent(FBehaviorListComponent&&) = default;
    FBehaviorListComponent& operator=(FBehaviorListComponent&&) = default;
    FBehaviorListComponent(const FBehaviorListComponent&) = delete;
    FBehaviorListComponent& operator=(const FBehaviorListComponent&) = delete;

    /** The entity's behaviors */
    TArray<TUniquePtr<MBehavior>> Behaviors;
};
