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
    const void* Type = nullptr;

    /** True once OnStart has run */
    bool bStarted = false;
};
