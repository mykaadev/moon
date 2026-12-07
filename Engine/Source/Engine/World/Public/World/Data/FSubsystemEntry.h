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

    /** Its run order within its group, lowest first: its registration place, or the largest number for added ones, which run in the order they were added */
    int32 Order = INT32_MAX;

    /** True once OnStart has run */
    bool bStarted = false;
};
