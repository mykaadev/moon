#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Where a step of Zip Project is
enum class EShareState : uint8
{
    Waiting, // It did not start
    Running, // It runs now
    Done,    // It went well
    Failed,  // It stopped the share
};

// One step of Zip Project, as its window shows it
struct FShareStep final
{
    /** Its name, as the build tool writes it */
    FString Name;

    /** What it does, in a few words */
    FString Description;

    /** Where it is */
    EShareState State = EShareState::Waiting;

    /** How it went, or why it failed */
    FString Note;

    /** The run seconds at which it started */
    double StartedAt = 0.0;

    /** How long it took, in seconds */
    double Seconds = 0.0;
};

// What the Zip Project window shows
struct FShareGameView final
{
    /** The name that players see */
    FString Title;

    /** The version and the scenes in one line */
    FString Facts;

    /** The picture that is its icon; not valid when it has none */
    FAssetId Icon;

    /** The steps, in order */
    TArray<FShareStep> Steps;

    /** Why it stopped, one line each; empty while nothing is wrong */
    TArray<FString> Errors;

    /** The command that shows where to fix it; empty for none */
    FString Fix;

    /** The command that does the same in a terminal */
    FString CommandLine;

    /** True while any build runs */
    bool bBuilding = false;

    /** True when there is a shared game to look at */
    bool bShared = false;
};
