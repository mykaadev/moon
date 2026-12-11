#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUISite.h"

// The state of the UI inspector's panel: the widget picked, which rows of its tree are folded
// or unfolded by hand, the code line of the widget shown, whether a pick is going on, and the
// style tokens the user changed
struct FUIInspectorData final
{
    /** The key of the picked widget and of every container that holds it, outermost first; empty when none is picked */
    TArray<FString> PickedPath;

    /** Rows of the tree the user folded (false) or unfolded (true), by the keys of their path; the others are open when they hold the picked widget */
    TMap<FString, bool> Folds;

    /** The line of code that drew the widget the panel showed in its last frame; line 0 when it showed none */
    FUISite ShownSite;

    /** True while the next click on a widget picks it */
    bool bPicking = false;

    /** True until the tree scrolls to a new pick */
    bool bRevealPick = false;

    /** The text the user typed for each style token they changed, by token name, such as "Accent" and "#FF66AA"; it may write no valid value */
    TMap<FString, FString> TokenEdits;

    /** The value of each changed token before its first change, as text, which a reset puts back */
    TMap<FString, FString> TokenOriginals;
};
