#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// A subsystem that a world or the session runs, with its tick group
struct FSubsystemEntry final
{
    /** When it runs */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** The subsystem */
    TUniquePtr<MSubsystem> Subsystem;

    /** A key unique to its type */
    const void* Key = nullptr;

    /** Where it runs among the subsystems of its group, lowest first: its place among the registered types; the largest number for the others, so they run after them in the order they were added */
    int32 Order = INT32_MAX;

    /** True once OnStart has run */
    bool bStarted = false;
};
