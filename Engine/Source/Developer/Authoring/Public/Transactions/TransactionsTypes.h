#pragma once

#include "CoreMinimal.h"

// Who made a change, for History
enum class EChangeSource : uint8
{
    /** A person, through the editor's panels, menus and shortcuts */
    Editor,

    /** A typed command: the console, or -Exec */
    Console,

    /** A command-line tool, such as <Project>CLI, run by a person, a script or an agent */
    Tool,
};

// One change that can be undone, as History lists it
struct FTransactionInfo final
{
    /** What it did, for people, such as "Delete Entities" */
    FString Title{};

    /** Who made it */
    EChangeSource Source = EChangeSource::Editor;

    /** When it was made, in seconds on the trace clock (FTrace::Now), which starts with the program */
    double Time = 0.0;

    /** The commands it ran, as they would be typed, in order */
    TArray<FString> Commands{};
};
