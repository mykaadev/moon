#pragma once

#include "CoreMinimal.h"
#include "ProblemsPanel/Data/FProblemView.h"
#include "SceneEditing/Library/FSceneProblems.h"

// The edit world's problems as rows, and selecting or fixing one; the problems are found again
// as the world changes, so nothing is kept
class FProblems final
{
public: // Functions
    FProblems() = delete;

    /** The id of the Problems panel */
    static constexpr FStringView PanelId = "Debug.Problems";

    /** How many problems the edit world has */
    [[nodiscard]] static int32 Count(class MEditor& Editor);

    /** The problems of entities that exist, as the panel shows them */
    [[nodiscard]] static TArray<FProblemView> GetViews(class MEditor& Editor);

    /** Selects the entity of the problem at Index */
    static void Select(class MEditor& Editor, int32 Index);

    /** Runs the fix of the problem at Index; the error message when it fails */
    [[nodiscard]] static TOptional<FString> Fix(class MEditor& Editor, int32 Index);
};
