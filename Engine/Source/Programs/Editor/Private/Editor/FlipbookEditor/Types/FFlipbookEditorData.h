#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Types/FFlipbook.h"

// The flipbook editor's state. Its library writes it; its view reads it to draw
struct FFlipbookEditorData final
{
    /** The .flipbook file that is open */
    FAssetId Asset;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The flipbook, with a change that is being made */
    FFlipbook Flipbook;

    /** True when the file does not have the last change yet */
    bool bChanged = false;

    /** The chosen frame, by its place, or IndexNone */
    int32 Selected = IndexNone;

    /** Where the timeline was pressed in the last frame; it waits a frame, so that a field that is left stores its text in the old frame */
    TOptional<FVector2> Press;

    /** True while it plays */
    bool bPlaying = true;

    /** How fast it plays here, by its place among the buttons: half, whole or twice */
    int32 Speed = 1;

    /** Seconds it has played */
    float Time = 0.0f;

    /** The editor's clock when Time last went on */
    double ClockBefore = 0.0;

    /** True while the frame before shows faintly behind */
    bool bOnion = false;

    /** True while the box and the pivot of the frame show */
    bool bBounds = false;
};
