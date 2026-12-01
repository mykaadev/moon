#pragma once

#include "CoreMinimal.h"
#include "World/MBehaviour.h"
#include "World/WorldTypes.h"

// A behaviour that a world or the session runs, with its tick group
struct FBehaviourEntry final
{
    /** When it runs */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** The behaviour */
    TUniquePtr<MBehaviour> Behaviour;

    /** For a subsystem, a key unique to its type; null for any other behaviour */
    const void* SubsystemType = nullptr;

    /** True once OnStart has run */
    bool bStarted = false;
};
