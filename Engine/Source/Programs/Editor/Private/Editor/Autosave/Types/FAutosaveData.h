#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Core/Settings/Types/TSetting.h"
#include "Editor/Autosave/Types/FAutosave.h"
#include "Platform/Objects/MFileLock.h"

// The state of the safety copies
struct FAutosaveData final
{
    /** How often a copy is made, such as "2 min" */
    TSetting<FString> Interval;

    /** True in an editor that a person uses; a scripted one copies only when told */
    bool bWorks = false;

    /** Held while this editor is the one that copies the project's work */
    TUniquePtr<MFileLock> Lock;

    /** When to try for the lock again */
    uint64 NextLockTry = 0;

    /** The state of the documents in the last frame */
    uint64 Seen = 0;

    /** The state of the documents that the last copy holds */
    uint64 Copied = 0;

    /** When the documents last changed */
    uint64 ChangedAt = 0;

    /** When the first change that the copy does not hold was made; 0 without one */
    uint64 WaitingSince = 0;

    /** True while the file of this editor's copy exists */
    bool bHasFile = false;

    /** The file being written */
    FJobHandle WriteJob;

    /** The work that a crash left and that is asked about, until the person chooses */
    TOptional<FAutosave> Found;

    /** The kept file that Found was read from */
    FString FoundFile;

    /** When that work was kept, such as "22:41" */
    FString FoundAt;
};
