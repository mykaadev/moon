#pragma once

#include "CoreMinimal.h"
#include "ProblemsPanel/Data/FProblemView.h"
#include "ProblemsPanel/Data/FProblemsData.h"

// The edit world's problems as rows, with selecting and fixing one
class FProblems final
{
public: // Functions
    FProblems() = delete;

    /** The problems of the edit world, found again when it or the project's assets changed */
    [[nodiscard]] static const TArray<FSceneProblem>& Get(class MEditor& Editor);

    /** How many problems the edit world has */
    [[nodiscard]] static int32 Count(class MEditor& Editor);

    /** The problems of entities that exist, as the panel shows them */
    [[nodiscard]] static TArray<FProblemView> GetViews(class MEditor& Editor);

    /** Selects the entity of the problem at Index */
    static void Select(class MEditor& Editor, int32 Index);

    /** Runs the fix of the problem at Index; the error message when it fails */
    [[nodiscard]] static TOptional<FString> Fix(class MEditor& Editor, int32 Index);

private: // Functions
    /** The problems as found last, held by the problems tool */
    [[nodiscard]] static FProblemsData& GetData(const class MEditor& Editor);
};
