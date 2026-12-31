#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// A change of a text file
struct FFileEdit final
{
    /** The file */
    FString Path;

    /** Its text before the change */
    FString Before;

    /** Its text after it */
    FString After;

    /** True when the text is an asset file's head, else its data; a file of another kind is whole */
    bool bHead = false;

    /** The asset whose file it is, by which undo finds the file after a move; invalid for another file */
    FAssetId Asset;
};

// A part of a change that lies outside the world, such as files that a command wrote
struct FTransactionStep final
{
    /** Takes the part back. Fails without changing anything when it cannot, and then nothing is undone */
    TFunction<TResult<void>()> Undo{};

    /** Makes the part again, or fails as Undo does */
    TFunction<TResult<void>()> Redo{};

    /** True when the part can never be taken back, or made again without bBack, as with a file that is gone. Null: it always may be */
    TFunction<bool(bool bBack)> IsLost{};
};

// One change that can be undone, as History lists it
struct FTransactionInfo final
{
    /** What it did, for people, such as "Delete" */
    FString Title;

    /** Who made it */
    EChangeSource Source = EChangeSource::Editor;

    /** When it was made, in seconds on the trace clock (LTraceLibrary::Now), which starts with the program */
    double Time = 0.0;

    /** The commands it ran, as they would be typed, in order */
    TArray<FString> Commands;

    /** An asset that it is about, for a tool to show, or invalid */
    FAssetId Asset;
};
