#pragma once

#include "Conditions/Types/FConditionRun.h"
#include "Core/Reflection/Types/TAnyOf.h"

// Something that is true or not while the game runs. Each struct that derives from it is one more type that people can pick
struct MSTRUCT(Kind, DisplayName("Condition")) FCondition
{
    FCondition() = default;
    FCondition(const FCondition&) = default;
    FCondition& operator=(const FCondition&) = default;
    virtual ~FCondition() = default;

    /** True when it holds now. A condition that cannot be tested does not hold */
    [[nodiscard]] virtual bool IsTrue([[maybe_unused]] const FConditionRun& Run) const { return false; }

    /** The condition in a few words, such as "Speed > 5" */
    [[nodiscard]] virtual FString GetText() const { return FString(); }

    /** What it looks at as it is now, such as "2.5", for a person who asks why it does not hold; empty for nothing to say */
    [[nodiscard]] virtual FString GetNow([[maybe_unused]] const FConditionRun& Run) const { return FString(); }

    /** What is wrong with its values, in words for a person; empty when all is well */
    [[nodiscard]] virtual FString FindProblem() const { return FString(); }

    /** Adds to Out the names of the values of the graph that it looks at, so that tools can tell when the graph has none with such a name */
    virtual void AddValueNames([[maybe_unused]] TArray<FString>& Out) const {}
};
