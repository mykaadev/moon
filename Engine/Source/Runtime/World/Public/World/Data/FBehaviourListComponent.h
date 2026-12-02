#pragma once

#include "CoreMinimal.h"
#include "World/MBehaviour.h"

// The behaviours on an entity, which it owns, in the order they were added: they go when the
// entity goes. Tools never show it, and it is never saved; registered behaviours save on their own
struct FBehaviourListComponent final
{
    FBehaviourListComponent() = default;

    // Moves with its entity in the world's storage; never copies, since each behaviour has one owner
    FBehaviourListComponent(FBehaviourListComponent&&) = default;
    FBehaviourListComponent& operator=(FBehaviourListComponent&&) = default;
    FBehaviourListComponent(const FBehaviourListComponent&) = delete;
    FBehaviourListComponent& operator=(const FBehaviourListComponent&) = delete;

    /** The entity's behaviours */
    TArray<TUniquePtr<MBehaviour>> Behaviours{};
};
