#pragma once

#include "CoreMinimal.h"
#include "ProblemsPanel/Data/ProblemsData.h"
#include "SceneProblems.h"

// The Problems panel's library: the edit world's problems, and what the panel does about one.
// The panel keeps no state; the problems are the editor's, found again as the world changes
//
// Owner of:   nothing
// Writes:     the editor's selection; the edit world through a problem's fix command
// Reads:      the editor's problems
// Events:     none
// Uses:       the editor, its commands
// Saved:      nothing
class FProblems final
{
public: // Functions
    FProblems() = delete;

    /** How many problems the edit world has */
    [[nodiscard]] static int32 Count(class MEditor& Editor);

    /** The problems of entities that exist, as the panel shows them */
    [[nodiscard]] static TArray<FProblemView> GetViews(class MEditor& Editor);

    /** Selects the entity of the problem at Index */
    static void Select(class MEditor& Editor, int32 Index);

    /** Runs the fix of the problem at Index; the error message when it fails */
    [[nodiscard]] static TOptional<FString> Fix(class MEditor& Editor, int32 Index);
};
