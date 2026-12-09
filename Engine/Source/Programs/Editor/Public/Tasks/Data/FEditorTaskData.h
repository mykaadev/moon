#pragma once

#include "CoreMinimal.h"

// One background task of the editor, such as a build: what it does, how far it got, and the
// functions that advance it each frame and stop it
struct FEditorTask final
{
    /** The task's number, unique in this run of the editor; given when it starts */
    int32 Id = 0;

    /** What the task does, as a few words: "Building Sandbox (Development)" */
    FString Text{};

    /** The steps done */
    int32 Done = 0;

    /** The steps in all, or 0 while not known */
    int32 Total = 0;

    /** Why the task failed, set by Update as it ends; empty while it runs or when it ended well */
    FString Error{};

    /** Advances the task by a frame, updating its text and steps; false once it has ended. It must not start or stop
     *  other tasks */
    TFunction<bool(FEditorTask&)> Update{};

    /** Stops the task; empty when it cannot be stopped */
    TFunction<void()> Cancel{};
};

// The editor's background tasks, oldest first, written only by their library
struct FEditorTaskData final
{
    /** The running tasks */
    TArray<FEditorTask> Tasks{};

    /** The number the next task gets */
    int32 NextId = 1;
};
