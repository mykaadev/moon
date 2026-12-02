#pragma once

#include "CoreMinimal.h"
#include "World/WorldTypes.h"

// Gameplay logic. A behaviour runs over the entities that have the components it needs, each
// step of its tick group: moving everything that has a velocity, mining the rock under the
// laser, opening the doors that a player stands near. Components hold the data; behaviours
// change it. A world runs its behaviours in their tick group, in the order they were added
class MBehaviour
{
public: // Functions
    /** Virtual, so the world can destroy any behaviour */
    virtual ~MBehaviour() = default;

    /** Runs once, before the behaviour's first step */
    virtual void OnStart([[maybe_unused]] class MWorld& World) {}

    /** Runs once for each fixed step */
    virtual void OnFixedUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float DeltaTime) {}
};
