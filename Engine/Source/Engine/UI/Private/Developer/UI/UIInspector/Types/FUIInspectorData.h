#pragma once

#include "Core/CoreMinimal.h"

// State of the UI inspector panel, such as the picked widget and folds
struct FUIInspectorData final
{
    /** The key of the picked widget and of every container that holds it */
    TArray<FString> PickedPath;

    /** Tree rows the user folded (false) or unfolded (true), by path key */
    TMap<FString, bool> Folds;

    /** The file Open Code opens for the shown widget */
    FString ShownFile;

    /** The line in ShownFile; 0 when the panel showed no widget */
    int32 ShownLine = 0;

    /** True while the next click on a widget picks it */
    bool bPicking = false;

    /** True until the tree scrolls to a new pick */
    bool bRevealPick = false;

    /** The text the user typed per edited style token */
    TMap<FString, FString> TokenEdits;

    /** The value of each changed token before its first change, as text, which a reset puts back */
    TMap<FString, FString> TokenOriginals;
};
