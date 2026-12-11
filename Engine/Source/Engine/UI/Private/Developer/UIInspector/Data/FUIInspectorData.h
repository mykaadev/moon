#pragma once

#include "CoreMinimal.h"

// The state of the UI inspector's panel: the widget picked, which rows of its tree are folded
// or unfolded by hand, and whether a pick is going on
struct FUIInspectorData final
{
    /** The key of the picked widget and of every container that holds it, outermost first; empty when none is picked */
    TArray<FString> PickedPath;

    /** Rows of the tree the user folded (false) or unfolded (true), by the keys of their path; the others are open when they hold the picked widget */
    TMap<FString, bool> Folds;

    /** True while the next click on a widget picks it */
    bool bPicking = false;

    /** True until the tree scrolls to a new pick */
    bool bRevealPick = false;
};
