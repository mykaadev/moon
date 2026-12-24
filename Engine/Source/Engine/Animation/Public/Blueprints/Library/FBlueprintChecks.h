#pragma once

#include "Blueprints/Data/FAnimationBlueprint.h"
#include "CoreMinimal.h"

// Finds what is wrong with a whole animation blueprint, in words for a person
class FBlueprintChecks final
{
public: // Functions
    FBlueprintChecks() = delete;

    /** Adds everything that is wrong with Blueprint to Out, apart from what its nodes say about themselves */
    static void Check(const FAnimationBlueprint& Blueprint, TArray<FGraphProblem>& Out);

private: // Functions
    /** Values without a name, and with that of another one */
    static void CheckValues(const FAnimationBlueprint& Blueprint, TArray<FGraphProblem>& Out);

    /** Names of values that nodes and rules look at and nothing has */
    static void CheckNames(const FAnimationBlueprint& Blueprint, TArray<FGraphProblem>& Out);

    /** The Result at the top or in the state at Holder, IndexNone for the top */
    static void CheckResult(const struct FAnimationProgram& Program, int32 Holder, TArray<FGraphProblem>& Out);

    /** The Entry, the names and the ways of the machine at Machine */
    static void CheckMachine(const FAnimationProgram& Program, int32 Machine, TArray<FGraphProblem>& Out);

    /** Rules of arrows that are wrong or missing */
    static void CheckArrows(const FAnimationProgram& Program, TArray<FGraphProblem>& Out);

    /** True when a way without any rule leads on from the conduit at Place */
    [[nodiscard]] static bool LeadsOnFreely(const FAnimationProgram& Program, int32 Place, int32 Depth);

    /** What messages call the node at Place, such as "The state Walk" */
    [[nodiscard]] static FString GetTitle(const FAnimationProgram& Program, int32 Place);
};
