#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// A subsystem that a world or the session runs, with its tick group or frame phase
struct FSubsystemEntry final
{
    /** An entry without a subsystem yet */
    FSubsystemEntry() = default;

    /** An entry of InSubsystem, whose type has the key InKey */
    FSubsystemEntry(TUniquePtr<MSubsystem> InSubsystem, const void* InKey)
        : Subsystem(MoveTemp(InSubsystem))
        , Key(InKey)
    {
    }

    /** When it runs in a world's step */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** For a session subsystem, the frame phase it runs in instead of the worlds' steps */
    TOptional<EFramePhase> Phase;

    /** The subsystem */
    TUniquePtr<MSubsystem> Subsystem;

    /** A key unique to its type */
    const void* Key = nullptr;

    /** Its run order within its group, lowest first: its registration place, or the largest number for added ones, which run in the order they were added */
    int32 Order = INT32_MAX;

    /** True once OnStart has run; one with a frame phase never starts in a world */
    bool bStarted = false;
};
