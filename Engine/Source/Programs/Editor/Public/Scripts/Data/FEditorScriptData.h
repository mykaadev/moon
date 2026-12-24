#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// The command file the editor runs, one line a frame, and what each line did
struct FEditorScriptData final
{
    /** The file's path */
    FString Path;

    /** Where the report goes once the file ran, as JSON; empty for none */
    FString ReportPath;

    /** The lines to run, without comments and blank lines */
    TArray<FString> Lines;

    /** The line that runs next */
    int32 NextLine = 0;

    /** The frames to wait before the next line */
    int32 WaitFrames = 0;

    /** Seconds the script waits before its next line */
    double WaitSeconds = 0.0;

    /** True while the next line waits for every background task to end */
    bool bWaitForTasks = false;

    /** True while the script holds a mouse button, so the lines of its drag do not wait for what the drag changes */
    bool bMouseHeld = false;

    /** Where script.mouse last put the mouse, in the window */
    FVector2 MousePlace;

    /** When the current wait began, in monotonic nanoseconds; 0 when not waiting */
    uint64 WaitStart = 0;

    /** The pictures asked for and not saved yet */
    int32 PicturesLeft = 0;

    /** The console's print count when the last line started, so its output can be read */
    uint64 ConsolePrintStart = 0;

    /** True while the last line's output is not read yet, through the waits it asked for */
    bool bLineOpen = false;

    /** True only while the last line's command runs, so pictures it asks for count as the file's */
    bool bInLine = false;

    /** The number of this run of a file, so a late picture is not credited to the next */
    int32 RunId = 0;

    /** True while the file runs */
    bool bRunning = false;

    /** True to close the editor once the file ran, with exit code 1 when a line failed */
    bool bExitWhenDone = false;

    /** What each line that ran did, in order */
    TArray<FCommandRecord> Records;

    /** The pictures saved, in order */
    TArray<FString> Pictures;
};
