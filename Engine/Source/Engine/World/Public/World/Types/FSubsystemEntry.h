#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/WorldTypes.h"

// A subsystem that a world or the session runs, with its tick group or frame phase
struct FSubsystemEntry final
{
    /** An entry without a subsystem yet */
    FSubsystemEntry() = default;

    /** An entry of InSubsystem, whose type has the key InKey */
    FSubsystemEntry(TUniquePtr<SSubsystem> InSubsystem, const void* InKey)
        : Subsystem(MoveTemp(InSubsystem))
        , Key(InKey)
    {
    }

    /** When it runs in a world's step */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** For a session subsystem, the frame phase it runs in instead of the worlds' steps */
    TOptional<EFramePhase> Phase;

    /** The subsystem */
    TUniquePtr<SSubsystem> Subsystem;

    /** A key unique to its type */
    const void* Key = nullptr;

    /** Its run order within its group, lowest first; added subsystems get the largest number */
    int32 Order = INT32_MAX;

    /** True once OnStart has run in the world there is now; one with a frame phase never starts in a world */
    bool bStarted = false;
};
