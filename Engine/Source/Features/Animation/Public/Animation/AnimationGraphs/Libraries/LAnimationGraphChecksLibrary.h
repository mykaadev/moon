#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationGraph.h"
#include "Core/CoreMinimal.h"

// Finds what is wrong with a whole animation graph, in words for a person
class LAnimationGraphChecksLibrary final
{
public: // Functions
    LAnimationGraphChecksLibrary() = delete;

    /** Adds everything that is wrong with Graph to Out, apart from what its nodes say about themselves */
    static void Check(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out);

private: // Functions
    /** Values without a name, and with that of another one */
    static void CheckValues(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out);

    /** Names of values that nodes and rules look at and nothing has */
    static void CheckNames(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out);

    /** The Result at the top or in the state at Holder, IndexNone for the top */
    static void CheckResult(const struct FAnimationProgram& Program, int32 Holder, TArray<FGraphProblem>& Out);

    /** The Entry, the names and the ways of the machine at Machine */
    static void CheckMachine(const FAnimationProgram& Program, int32 Machine, TArray<FGraphProblem>& Out);

    /** Rules of arrows that are wrong or missing */
    static void CheckArrows(const FAnimationProgram& Program, TArray<FGraphProblem>& Out);

    /** Finds a Use Result that names nothing, or a node that needs it itself */
    static void CheckResults(const FAnimationProgram& Program, TArray<FGraphProblem>& Out);

    /** True when the node at Place needs the one at Other to run, through links or by what lies in it */
    [[nodiscard]] static bool Needs(const FAnimationProgram& Program, int32 Place, int32 Other);

    /** True when a way without any rule leads on from the conduit at Place */
    [[nodiscard]] static bool LeadsOnFreely(const FAnimationProgram& Program, int32 Place, int32 Depth);

    /** What messages call the node at Place, such as "The state Walk" */
    [[nodiscard]] static FString GetTitle(const FAnimationProgram& Program, int32 Place);
};
