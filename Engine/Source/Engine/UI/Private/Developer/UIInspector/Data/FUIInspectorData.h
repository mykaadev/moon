#pragma once

#include "CoreMinimal.h"

// The state of the UI inspector's panel: the widget picked, which rows of its tree are folded
// or unfolded by hand, the file line of the widget shown, whether a pick is going on, and the
// style tokens the user changed
struct FUIInspectorData final
{
    /** The key of the picked widget and of every container that holds it, outermost first; empty when none is picked */
    TArray<FString> PickedPath;

    /** Rows of the tree the user folded (false) or unfolded (true), by the keys of their path; the others are open when they hold the picked widget */
    TMap<FString, bool> Folds;

    /** The file Open Code opens for the widget the panel showed in its last frame: the file that lays it out, else the code that drew it */
    FString ShownFile;

    /** The line in ShownFile; 0 when the panel showed no widget */
    int32 ShownLine = 0;

    /** True while the next click on a widget picks it */
    bool bPicking = false;

    /** True until the tree scrolls to a new pick */
    bool bRevealPick = false;

    /** The text the user typed for each style token they changed, by token name, such as "Accent" and "#FF66AA"; it may write no valid value */
    TMap<FString, FString> TokenEdits;

    /** The value of each changed token before its first change, as text, which a reset puts back */
    TMap<FString, FString> TokenOriginals;
};
