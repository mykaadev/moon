#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// The behaviors an entity owns, in the order added; never shown in tools or saved
struct CBehaviorListComponent final
{
    CBehaviorListComponent() = default;

    // Moves with its entity in the world's storage; never copies, since each behavior has one owner
    CBehaviorListComponent(CBehaviorListComponent&&) = default;
    CBehaviorListComponent& operator=(CBehaviorListComponent&&) = default;
    CBehaviorListComponent(const CBehaviorListComponent&) = delete;
    CBehaviorListComponent& operator=(const CBehaviorListComponent&) = delete;

    /** The entity's behaviors */
    TArray<TUniquePtr<BBehavior>> Behaviors;
};
