#pragma once

#include "CoreMinimal.h"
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

    /** The edit world's problems */
    [[nodiscard]] static const TArray<FSceneProblem>& Get(class MEditor& Editor);

    /** Selects the entity of Problem */
    static void Select(class MEditor& Editor, const FSceneProblem& Problem);

    /** Runs the fix of Problem; the error message when it fails */
    [[nodiscard]] static TOptional<FString> Fix(class MEditor& Editor, const FSceneProblem& Problem);
};
