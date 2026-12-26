#pragma once

#include "Core/CoreMinimal.h"

// How a test went in the latest run
enum class ETestState : uint8
{
    NotRun,  // Not yet
    Waiting, // It is in the run that goes on
    Good,    // It passed
    Failed,  // It failed
};

// Which tests a run takes
enum class ETestPick : uint8
{
    All,    // Every test of the list
    Picked, // The ones with a tick
    Failed, // The ones that failed the last time
};

// One test, as the build tool names it
struct FTestEntry final
{
    /** Its whole name, such as "WalkEditor.Script.Undo" */
    FString Name;

    /** The group it is listed in */
    FString Group;

    /** Its name in the group */
    FString Title;

    /** How it went */
    ETestState State = ETestState::NotRun;

    /** How long it took, in seconds */
    float Seconds = 0.0f;

    /** True when it has a tick */
    bool bPicked = false;

    /** What it wrote when it failed */
    TArray<FString> Output;
};

// The pictures of a failed picture test, as the UI draws them; 0 for one that is missing
struct FTestPictures final
{
    /** The picture it should be */
    uint64 Expected = 0;

    /** The picture it drew */
    uint64 Drawn = 0;

    /** The pixels that differ */
    uint64 Difference = 0;

    /** The size of each, in pixels */
    FVector2 Size;
};
